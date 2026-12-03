// Native ARM64 macOS IBik ("VBik001") implementation backed by FFmpeg (libavformat/libavcodec/libswscale).
// Decodes Portal 2 Bink (.bik) videos (main menu backgrounds, elevator screens, monitors, cutscenes)
// into procedural BGRA8888 materialsystem textures.

#include "avi/ibik.h"
#include "tier0/platform.h"
#include "tier0/dbg.h"
#include "tier1/tier1.h"
#include "tier1/strtools.h"
#include "tier1/keyvalues.h"
#include "tier1/interface.h"
#include "tier1/convar.h"
#include "tier2/tier2.h"
#include "filesystem.h"
#include "materialsystem/imaterialsystem.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/itexture.h"
#include "vtf/vtf.h"
#include "pixelwriter.h"

#include <string>
#include <vector>
#include <unordered_map>
#include <cstring>
#include <cmath>

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libavutil/channel_layout.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
}
#include <SDL.h>

//-----------------------------------------------------------------------------
// Single playing Bink video instance
//-----------------------------------------------------------------------------
class CFFmpegBikMaterial;

class CFFmpegBikRegenerator final : public ITextureRegenerator
{
public:
	CFFmpegBikMaterial *m_pOwner = nullptr;
	void RegenerateTextureBits( ITexture *pTexture, IVTFTexture *pVTFTexture, Rect_t *pRect ) override;
	void Release() override {}
};

class CFFmpegBikMaterial
{
public:
	AVFormatContext *m_pFmtCtx = nullptr;
	AVCodecContext *m_pCodecCtx = nullptr;
	SwsContext *m_pSwsCtx = nullptr;
	AVFrame *m_pFrame = nullptr;
	AVPacket *m_pPacket = nullptr;
	int m_nVideoStream = -1;

	AVCodecContext *m_pAudioCodecCtx = nullptr;
	SwrContext *m_pSwrCtx = nullptr;
	AVFrame *m_pAudioFrame = nullptr;
	int m_nAudioStream = -1;
	SDL_AudioDeviceID m_AudioDev = 0;
	std::vector<int16_t> m_AudioBuf;
	float m_flVolume = 1.0f;

	int m_nWidth = 0;
	int m_nHeight = 0;
	double m_flFps = 30.0;
	int m_nFrameCount = 0;
	int m_nCurFrame = 0;
	int m_nFlags = 0;
	bool m_bPaused = false;
	bool m_bEOF = false;
	double m_flLastFrameTime = 0.0;

	std::vector<uint8_t> m_BGRA;
	ITexture *m_pTexture = nullptr;
	IMaterial *m_pMaterial = nullptr;
	CFFmpegBikRegenerator m_Regen;

	~CFFmpegBikMaterial()
	{
		Shutdown();
	}

	void Shutdown()
	{
		if ( m_pMaterial )
		{
			m_pMaterial->DecrementReferenceCount();
			m_pMaterial->DeleteIfUnreferenced();
			m_pMaterial = nullptr;
		}
		if ( m_pTexture )
		{
			m_pTexture->SetTextureRegenerator( nullptr );
			m_pTexture->DecrementReferenceCount();
			m_pTexture->DeleteIfUnreferenced();
			m_pTexture = nullptr;
		}
		if ( m_AudioDev ) { SDL_CloseAudioDevice( m_AudioDev ); m_AudioDev = 0; }
		if ( m_pSwrCtx ) { swr_free( &m_pSwrCtx ); }
		if ( m_pAudioFrame ) { av_frame_free( &m_pAudioFrame ); }
		if ( m_pAudioCodecCtx ) { avcodec_free_context( &m_pAudioCodecCtx ); }
		m_AudioBuf.clear();
		if ( m_pSwsCtx ) { sws_freeContext( m_pSwsCtx ); m_pSwsCtx = nullptr; }
		if ( m_pPacket ) { av_packet_free( &m_pPacket ); }
		if ( m_pFrame ) { av_frame_free( &m_pFrame ); }
		if ( m_pCodecCtx ) { avcodec_free_context( &m_pCodecCtx ); }
		if ( m_pFmtCtx ) { avformat_close_input( &m_pFmtCtx ); }
		m_BGRA.clear();
	}

	void RefreshVolume()
	{
		if ( g_pCVar )
		{
			if ( ConVar *pVol = g_pCVar->FindVar( "volume" ) )
			{
				float v = pVol->GetFloat();
				m_flVolume = ( v < 0.0f ) ? 0.0f : ( ( v > 1.0f ) ? 1.0f : v );
			}
		}
	}

	void DecodeAudioPacket( AVPacket *pkt )
	{
		if ( !m_pAudioCodecCtx || !m_pSwrCtx || !m_AudioDev )
			return;
		if ( avcodec_send_packet( m_pAudioCodecCtx, pkt ) < 0 )
			return;
		while ( avcodec_receive_frame( m_pAudioCodecCtx, m_pAudioFrame ) == 0 )
		{
			int maxOut = swr_get_out_samples( m_pSwrCtx, m_pAudioFrame->nb_samples );
			if ( maxOut > 0 )
			{
				m_AudioBuf.resize( (size_t)maxOut * 2 );
				uint8_t *outPlanes[1] = { reinterpret_cast<uint8_t *>( m_AudioBuf.data() ) };
				int outSamples = swr_convert( m_pSwrCtx, outPlanes, maxOut,
					const_cast<const uint8_t **>( m_pAudioFrame->extended_data ),
					m_pAudioFrame->nb_samples );
				if ( outSamples > 0 )
				{
					int totalSamples = outSamples * 2;
					if ( m_flVolume < 0.999f )
					{
						for ( int i = 0; i < totalSamples; ++i )
							m_AudioBuf[i] = (int16_t)( m_AudioBuf[i] * m_flVolume );
					}
					SDL_QueueAudio( m_AudioDev, m_AudioBuf.data(), (Uint32)( totalSamples * sizeof( int16_t ) ) );
				}
			}
			av_frame_unref( m_pAudioFrame );
		}
	}

	bool DecodeNextFrame()
	{
		if ( !m_pFmtCtx || !m_pCodecCtx )
			return false;

		while ( true )
		{
			int ret = avcodec_receive_frame( m_pCodecCtx, m_pFrame );
			if ( ret == 0 )
			{
				uint8_t *dstData[1] = { m_BGRA.data() };
				int dstLinesize[1] = { m_nWidth * 4 };
				sws_scale( m_pSwsCtx,
					m_pFrame->data, m_pFrame->linesize, 0, m_nHeight,
					dstData, dstLinesize );
				av_frame_unref( m_pFrame );
				m_nCurFrame++;
				return true;
			}
			if ( ret != AVERROR( EAGAIN ) && ret != AVERROR_EOF )
				return false;

			int readRet = av_read_frame( m_pFmtCtx, m_pPacket );
			if ( readRet < 0 )
			{
				if ( m_nFlags & BIK_LOOP )
				{
					av_seek_frame( m_pFmtCtx, -1, 0, AVSEEK_FLAG_BACKWARD );
					avcodec_flush_buffers( m_pCodecCtx );
					if ( m_pAudioCodecCtx ) avcodec_flush_buffers( m_pAudioCodecCtx );
					if ( m_AudioDev ) SDL_ClearQueuedAudio( m_AudioDev );
					m_nCurFrame = 0;
					if ( av_read_frame( m_pFmtCtx, m_pPacket ) < 0 )
					{
						m_bEOF = true;
						return false;
					}
				}
				else
				{
					m_bEOF = true;
					return false;
				}
			}

			if ( m_pPacket->stream_index == m_nVideoStream )
			{
				avcodec_send_packet( m_pCodecCtx, m_pPacket );
			}
			else if ( m_pPacket->stream_index == m_nAudioStream )
			{
				DecodeAudioPacket( m_pPacket );
			}
			av_packet_unref( m_pPacket );
		}
	}

	bool Init( const char *pMaterialName, const char *pFullPath, int flags )
	{
		m_nFlags = flags;
		if ( avformat_open_input( &m_pFmtCtx, pFullPath, nullptr, nullptr ) < 0 )
		{
			Warning( "[bik_ffmpeg] Failed to open: %s\n", pFullPath );
			return false;
		}
		if ( avformat_find_stream_info( m_pFmtCtx, nullptr ) < 0 )
			return false;

		const AVCodec *pCodec = nullptr;
		m_nVideoStream = av_find_best_stream( m_pFmtCtx, AVMEDIA_TYPE_VIDEO, -1, -1, &pCodec, 0 );
		if ( m_nVideoStream < 0 || !pCodec )
			return false;

		AVStream *pStream = m_pFmtCtx->streams[m_nVideoStream];
		m_pCodecCtx = avcodec_alloc_context3( pCodec );
		if ( !m_pCodecCtx )
			return false;
		if ( avcodec_parameters_to_context( m_pCodecCtx, pStream->codecpar ) < 0 )
			return false;
		m_pCodecCtx->thread_count = 2;
		if ( avcodec_open2( m_pCodecCtx, pCodec, nullptr ) < 0 )
			return false;

		m_nWidth = m_pCodecCtx->width;
		m_nHeight = m_pCodecCtx->height;
		if ( m_nWidth <= 0 || m_nHeight <= 0 )
			return false;

		AVRational fr = pStream->avg_frame_rate.num > 0 ? pStream->avg_frame_rate : pStream->r_frame_rate;
		m_flFps = ( fr.num > 0 && fr.den > 0 ) ? av_q2d( fr ) : 30.0;
		if ( m_flFps < 1.0 || m_flFps > 240.0 )
			m_flFps = 30.0;

		if ( pStream->nb_frames > 0 )
			m_nFrameCount = (int)pStream->nb_frames;
		else if ( m_pFmtCtx->duration > 0 )
			m_nFrameCount = (int)( (double)m_pFmtCtx->duration / (double)AV_TIME_BASE * m_flFps );
		else
			m_nFrameCount = 1;

		m_pSwsCtx = sws_getContext(
			m_nWidth, m_nHeight, m_pCodecCtx->pix_fmt,
			m_nWidth, m_nHeight, AV_PIX_FMT_BGRA,
			SWS_BILINEAR, nullptr, nullptr, nullptr );
		if ( !m_pSwsCtx )
			return false;

		m_pFrame = av_frame_alloc();
		m_pPacket = av_packet_alloc();
		m_BGRA.assign( (size_t)m_nWidth * (size_t)m_nHeight * 4, 0 );
		// Force alpha=255 for initial black frame
		for ( size_t i = 3; i < m_BGRA.size(); i += 4 )
			m_BGRA[i] = 255;

		// Optional audio stream (skipped when BIK_NO_AUDIO is set or file has no audio)
		if ( !( flags & BIK_NO_AUDIO ) )
		{
			const AVCodec *pAudioCodec = nullptr;
			int aIdx = av_find_best_stream( m_pFmtCtx, AVMEDIA_TYPE_AUDIO, -1, -1, &pAudioCodec, 0 );
			if ( aIdx >= 0 && pAudioCodec )
			{
				AVStream *pAStream = m_pFmtCtx->streams[aIdx];
				AVCodecContext *pACtx = avcodec_alloc_context3( pAudioCodec );
				if ( pACtx && avcodec_parameters_to_context( pACtx, pAStream->codecpar ) >= 0 &&
				     avcodec_open2( pACtx, pAudioCodec, nullptr ) >= 0 )
				{
					AVChannelLayout outLayout = AV_CHANNEL_LAYOUT_STEREO;
					SwrContext *pSwr = nullptr;
					if ( swr_alloc_set_opts2( &pSwr,
						&outLayout, AV_SAMPLE_FMT_S16, pACtx->sample_rate,
						&pACtx->ch_layout, pACtx->sample_fmt, pACtx->sample_rate,
						0, nullptr ) == 0 && swr_init( pSwr ) == 0 )
					{
						if ( !( SDL_WasInit( SDL_INIT_AUDIO ) & SDL_INIT_AUDIO ) )
							SDL_InitSubSystem( SDL_INIT_AUDIO );
						SDL_AudioSpec want = {};
						want.freq = pACtx->sample_rate;
						want.format = AUDIO_S16SYS;
						want.channels = 2;
						want.samples = 1024;
						SDL_AudioDeviceID dev = SDL_OpenAudioDevice( nullptr, 0, &want, nullptr, 0 );
						if ( dev != 0 )
						{
							m_nAudioStream = aIdx;
							m_pAudioCodecCtx = pACtx;
							m_pSwrCtx = pSwr;
							m_pAudioFrame = av_frame_alloc();
							m_AudioDev = dev;
							RefreshVolume();
							SDL_PauseAudioDevice( m_AudioDev, 0 );
						}
						else
						{
							swr_free( &pSwr );
							avcodec_free_context( &pACtx );
						}
					}
					else
					{
						if ( pSwr ) swr_free( &pSwr );
						avcodec_free_context( &pACtx );
					}
				}
				else if ( pACtx )
				{
					avcodec_free_context( &pACtx );
				}
			}
		}

		DecodeNextFrame();
		m_flLastFrameTime = Plat_FloatTime();

		if ( !materials )
			return false;

		static uint64_t s_nUniqueId = 0;
		uint64_t uid = ++s_nUniqueId;
		std::string uniqueMatName = std::string( pMaterialName ) + "_" + std::to_string( uid );
		std::string texName = uniqueMatName + "_tex";
		m_Regen.m_pOwner = this;
		m_pTexture = materials->CreateProceduralTexture(
			texName.c_str(),
			TEXTURE_GROUP_VGUI,
			m_nWidth,
			m_nHeight,
			IMAGE_FORMAT_BGRA8888,
			TEXTUREFLAGS_CLAMPS | TEXTUREFLAGS_CLAMPT | TEXTUREFLAGS_NOMIP |
			TEXTUREFLAGS_PROCEDURAL | TEXTUREFLAGS_SINGLECOPY | TEXTUREFLAGS_NOLOD );
		if ( !m_pTexture )
			return false;
		m_pTexture->SetTextureRegenerator( &m_Regen );
		m_pTexture->Download();

		KeyValues *pVMT = new KeyValues( "UnlitGeneric" );
		pVMT->SetString( "$basetexture", texName.c_str() );
		pVMT->SetInt( "$nofog", 1 );
		pVMT->SetInt( "$nolod", 1 );
		pVMT->SetInt( "$nomip", 1 );
		m_pMaterial = materials->CreateMaterial( uniqueMatName.c_str(), pVMT );
		if ( !m_pMaterial )
			return false;
		m_pMaterial->Refresh();
		return true;
	}
};

void CFFmpegBikRegenerator::RegenerateTextureBits( ITexture *pTexture, IVTFTexture *pVTFTexture, Rect_t *pRect )
{
	if ( !m_pOwner || !pVTFTexture || m_pOwner->m_BGRA.empty() )
		return;
	unsigned char *pDst = pVTFTexture->ImageData( 0, 0, 0 );
	if ( !pDst )
		return;
	const int w = pVTFTexture->Width();
	const int h = pVTFTexture->Height();
	const int srcW = m_pOwner->m_nWidth;
	const int srcH = m_pOwner->m_nHeight;
	const int copyW = ( w < srcW ) ? w : srcW;
	const int copyH = ( h < srcH ) ? h : srcH;
	for ( int y = 0; y < copyH; ++y )
	{
		memcpy( pDst + (size_t)y * w * 4, m_pOwner->m_BGRA.data() + (size_t)y * srcW * 4, (size_t)copyW * 4 );
	}
}

//-----------------------------------------------------------------------------
// IBik AppSystem implementation
//-----------------------------------------------------------------------------
class CFFmpegBik final : public CTier2AppSystem<IBik>
{
	typedef CTier2AppSystem<IBik> BaseClass;

	std::unordered_map<BIKMaterial_t, CFFmpegBikMaterial *> m_Materials;
	BIKMaterial_t m_NextHandle = 1;
	int m_nGlobalAlloc = 0;

	static bool ResolveBikPath( const char *pFileName, const char *pPathID, char *pOut, int nOutSize )
	{
		if ( !pFileName || !pFileName[0] || !g_pFullFileSystem )
			return false;

		std::vector<std::string> baseCandidates;
		baseCandidates.push_back( pFileName );
		if ( Q_strnicmp( pFileName, "media/", 6 ) != 0 && Q_strnicmp( pFileName, "media\\", 6 ) != 0 )
			baseCandidates.push_back( std::string( "media/" ) + pFileName );

		std::vector<std::string> candidates;
		for ( const std::string &b : baseCandidates )
		{
			candidates.push_back( b );
			if ( b.size() < 4 || Q_stricmp( b.c_str() + b.size() - 4, ".bik" ) != 0 )
				candidates.push_back( b + ".bik" );
		}

		for ( const std::string &c : candidates )
		{
			std::string norm = c;
			for ( char &ch : norm ) if ( ch == '\\' ) ch = '/';
			if ( g_pFullFileSystem->RelativePathToFullPath( norm.c_str(), pPathID, pOut, nOutSize ) )
				return true;
			// Lowercase fallback for case-sensitive volumes
			for ( char &ch : norm ) if ( ch >= 'A' && ch <= 'Z' ) ch = ch - 'A' + 'a';
			if ( g_pFullFileSystem->RelativePathToFullPath( norm.c_str(), pPathID, pOut, nOutSize ) )
				return true;
		}
		return false;
	}

	CFFmpegBikMaterial *FindMat( BIKMaterial_t h )
	{
		auto it = m_Materials.find( h );
		return ( it != m_Materials.end() ) ? it->second : nullptr;
	}

public:
	void *QueryInterface( const char *pInterfaceName ) override
	{
		if ( !Q_strncmp( pInterfaceName, BIK_INTERFACE_VERSION, Q_strlen( BIK_INTERFACE_VERSION ) + 1 ) )
			return static_cast<IBik *>( this );
		return nullptr;
	}

	void Shutdown() override
	{
		for ( auto &kv : m_Materials )
			delete kv.second;
		m_Materials.clear();
		BaseClass::Shutdown();
	}

	BIKMaterial_t CreateMaterial( const char *pMaterialName, const char *pFileName, const char *pPathID, int flags = 0 ) override
	{
		char fullPath[MAX_PATH] = {};
		if ( !ResolveBikPath( pFileName, pPathID, fullPath, sizeof( fullPath ) ) )
		{
			Warning( "[bik_ffmpeg] Could not resolve movie path: %s\n", pFileName ? pFileName : "(null)" );
			return BIKMATERIAL_INVALID;
		}

		CFFmpegBikMaterial *pMat = new CFFmpegBikMaterial();
		if ( !pMat->Init( pMaterialName, fullPath, flags ) )
		{
			delete pMat;
			return BIKMATERIAL_INVALID;
		}

		BIKMaterial_t h = m_NextHandle++;
		if ( h == BIKMATERIAL_INVALID )
			h = m_NextHandle++;
		m_Materials[h] = pMat;
		return h;
	}

	void DestroyMaterial( BIKMaterial_t hMaterial ) override
	{
		auto it = m_Materials.find( hMaterial );
		if ( it != m_Materials.end() )
		{
			delete it->second;
			m_Materials.erase( it );
		}
	}

	bool Update( BIKMaterial_t hMaterial ) override
	{
		CFFmpegBikMaterial *pMat = FindMat( hMaterial );
		if ( !pMat )
			return false;
		if ( pMat->m_bPaused )
			return true;
		double now = Plat_FloatTime();
		if ( ( now - pMat->m_flLastFrameTime ) < ( 1.0 / pMat->m_flFps ) )
			return !pMat->m_bEOF;
		if ( !pMat->DecodeNextFrame() )
			return false;
		if ( pMat->m_pTexture )
			pMat->m_pTexture->Download();
		pMat->m_flLastFrameTime = now;
		return true;
	}

	bool ReadyForSwap( BIKMaterial_t hMaterial ) override
	{
		CFFmpegBikMaterial *pMat = FindMat( hMaterial );
		if ( !pMat || pMat->m_bPaused || pMat->m_bEOF )
			return false;
		double now = Plat_FloatTime();
		return ( now - pMat->m_flLastFrameTime ) >= ( 1.0 / pMat->m_flFps );
	}

	IMaterial *GetMaterial( BIKMaterial_t hMaterial ) override
	{
		CFFmpegBikMaterial *pMat = FindMat( hMaterial );
		return pMat ? pMat->m_pMaterial : nullptr;
	}

	void GetTexCoordRange( BIKMaterial_t hMaterial, float *pMaxU, float *pMaxV ) override
	{
		if ( pMaxU ) *pMaxU = 1.0f;
		if ( pMaxV ) *pMaxV = 1.0f;
	}

	void GetFrameSize( BIKMaterial_t hMaterial, int *pWidth, int *pHeight ) override
	{
		CFFmpegBikMaterial *pMat = FindMat( hMaterial );
		if ( pWidth ) *pWidth = pMat ? pMat->m_nWidth : 0;
		if ( pHeight ) *pHeight = pMat ? pMat->m_nHeight : 0;
	}

	int GetFrameRate( BIKMaterial_t hMaterial ) override
	{
		CFFmpegBikMaterial *pMat = FindMat( hMaterial );
		return pMat ? (int)( pMat->m_flFps + 0.5 ) : 30;
	}

	int GetFrameCount( BIKMaterial_t hMaterial ) override
	{
		CFFmpegBikMaterial *pMat = FindMat( hMaterial );
		return pMat ? pMat->m_nFrameCount : 0;
	}

	int GetFrame( BIKMaterial_t hMaterial ) override
	{
		CFFmpegBikMaterial *pMat = FindMat( hMaterial );
		return pMat ? pMat->m_nCurFrame : 0;
	}

	void SetFrame( BIKMaterial_t hMaterial, float flFrame ) override
	{
		CFFmpegBikMaterial *pMat = FindMat( hMaterial );
		if ( !pMat || !pMat->m_pFmtCtx || pMat->m_nVideoStream < 0 )
			return;
		AVStream *pStream = pMat->m_pFmtCtx->streams[pMat->m_nVideoStream];
		double secs = ( flFrame > 0.0f ) ? ( flFrame / pMat->m_flFps ) : 0.0;
		int64_t ts = (int64_t)( secs / av_q2d( pStream->time_base ) );
		av_seek_frame( pMat->m_pFmtCtx, pMat->m_nVideoStream, ts, AVSEEK_FLAG_BACKWARD );
		avcodec_flush_buffers( pMat->m_pCodecCtx );
		if ( pMat->m_pAudioCodecCtx ) avcodec_flush_buffers( pMat->m_pAudioCodecCtx );
		if ( pMat->m_AudioDev ) SDL_ClearQueuedAudio( pMat->m_AudioDev );
		pMat->m_nCurFrame = (int)flFrame;
		pMat->m_bEOF = false;
		if ( pMat->DecodeNextFrame() && pMat->m_pTexture )
			pMat->m_pTexture->Download();
		pMat->m_flLastFrameTime = Plat_FloatTime();
	}

	void Pause( BIKMaterial_t hMaterial ) override
	{
		if ( CFFmpegBikMaterial *pMat = FindMat( hMaterial ) )
		{
			pMat->m_bPaused = true;
			if ( pMat->m_AudioDev ) SDL_PauseAudioDevice( pMat->m_AudioDev, 1 );
		}
	}

	void Unpause( BIKMaterial_t hMaterial ) override
	{
		if ( CFFmpegBikMaterial *pMat = FindMat( hMaterial ) )
		{
			pMat->m_bPaused = false;
			pMat->m_flLastFrameTime = Plat_FloatTime();
			if ( pMat->m_AudioDev ) SDL_PauseAudioDevice( pMat->m_AudioDev, 0 );
		}
	}

	int GetGlobalMaterialAllocationNumber( void ) override { return m_nGlobalAlloc++; }
	bool PrecacheMovie( const char *pFileName, const char *pPathID = NULL ) override { return true; }
	void *GetPrecachedMovie( const char *pFileName ) override { return nullptr; }
	void EvictPrecachedMovie( const char *pFileName ) override {}
	void EvictAllPrecachedMovies() override {}
	void UpdateVolume( BIKMaterial_t hMaterial ) override
	{
		if ( CFFmpegBikMaterial *pMat = FindMat( hMaterial ) )
			pMat->RefreshVolume();
	}
	bool IsMovieResidentInMemory( BIKMaterial_t hMaterial ) override { return FindMat( hMaterial ) != nullptr; }
};

static CFFmpegBik g_FFmpegBik;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CFFmpegBik, IBik, BIK_INTERFACE_VERSION, g_FFmpegBik );
