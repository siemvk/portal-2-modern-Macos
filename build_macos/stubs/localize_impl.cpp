// Working 64-bit ARM64 ILocalize (Localize_001) implementation for Portal 2 macOS.
#include "localize/ilocalize.h"
#include "tier1/tier1.h"
#include "tier2/tier2.h"
#include "tier1/interface.h"
#include "tier1/utlvector.h"
#include "tier1/utlstring.h"
#include "tier1/strtools.h"
#include "filesystem.h"
#include <wchar.h>
#include <string>
#include <vector>
#include <unordered_map>

struct LocEntry
{
	std::string name;
	std::wstring value;
	std::string utf8;
	std::string filename;
};

class CLocalize : public CTier2AppSystem<ILocalize>
{
	std::vector<LocEntry> m_Entries;
	std::unordered_map<std::string, uint32> m_Map;
	std::vector<std::string> m_Files;
	std::wstring m_EmptyW;

	static std::string NormKey( const char *k )
	{
		if ( !k ) return "";
		if ( k[0] == '#' ) ++k;
		std::string s( k );
		for ( size_t i = 0; i < s.size(); ++i )
			if ( s[i] >= 'A' && s[i] <= 'Z' ) s[i] = s[i] - 'A' + 'a';
		return s;
	}

	static std::wstring Utf8ToW( const char *s )
	{
		if ( !s ) return L"";
		int len = (int)strlen( s ) + 1;
		std::wstring out( len, 0 );
		V_UTF8ToUnicode( s, &out[0], len * sizeof( wchar_t ) );
		out.resize( wcslen( out.c_str() ) );
		return out;
	}

	static std::string WToUtf8( const wchar_t *w )
	{
		if ( !w ) return "";
		int len = (int)wcslen( w ) * 4 + 4;
		std::string out( len, 0 );
		V_UnicodeToUTF8( w, &out[0], len );
		out.resize( strlen( out.c_str() ) );
		return out;
	}

public:
	virtual bool AddFile( const char *fileName, const char *pPathID = NULL, bool bIncludeFallbackSearchPaths = false )
	{
		if ( !fileName || !g_pFullFileSystem ) return false;
		std::string resolved( fileName );
		size_t pos = resolved.find( "%language%" );
		if ( pos != std::string::npos )
		{
			resolved.replace( pos, 10, "english" );
		}
		fileName = resolved.c_str();
		m_Files.push_back( fileName );
		CUtlBuffer buf;
		if ( !g_pFullFileSystem->ReadFile( fileName, pPathID, buf ) )
		{
			for ( size_t i = 0; i < resolved.size(); ++i )
			{
				if ( resolved[i] >= 'A' && resolved[i] <= 'Z' ) resolved[i] = resolved[i] - 'A' + 'a';
				else if ( resolved[i] == '\\' ) resolved[i] = '/';
			}
			fileName = resolved.c_str();
			if ( !g_pFullFileSystem->ReadFile( fileName, pPathID, buf ) )
				return false;
		}
		const unsigned char *data = (const unsigned char *)buf.Base();
		int sz = buf.TellPut();
		std::string utf8;
		if ( sz >= 2 && data[0] == 0xFF && data[1] == 0xFE )
		{
			// UTF-16LE
			int nchars = ( sz - 2 ) / 2;
			std::wstring w( nchars + 1, 0 );
			for ( int i = 0; i < nchars; ++i )
				w[i] = (wchar_t)( data[2 + i*2] | ( data[2 + i*2 + 1] << 8 ) );
			utf8 = WToUtf8( w.c_str() );
		}
		else if ( sz >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF )
		{
			utf8.assign( (const char *)data + 3, sz - 3 );
		}
		else
		{
			utf8.assign( (const char *)data, sz );
		}

		KeyValues *kv = new KeyValues( "lang" );
		// Token files use C escapes (\n, \", \\) like Valve's own parser expects.
		kv->UsesEscapeSequences( true );
		// Keep whatever parsed even if the file is malformed: retail
		// portal2_dlc2/resource/basemodui_english.txt lacks its final '}', which
		// Valve's lenient parser accepts but KeyValues reports as an error.
		kv->LoadFromBuffer( fileName, utf8.c_str() );
		{
			KeyValues *tokens = kv->FindKey( "Tokens" );
			if ( tokens )
			{
				for ( KeyValues *sub = tokens->GetFirstSubKey(); sub; sub = sub->GetNextKey() )
				{
					std::wstring val = Utf8ToW( sub->GetString() );
					AddString( sub->GetName(), (wchar_t *)val.c_str(), fileName );
				}
			}
		}
		kv->deleteThis();
		return true;
	}

	virtual void RemoveAll() { m_Entries.clear(); m_Map.clear(); m_Files.clear(); }

	virtual wchar_t *Find( const char *tokenName )
	{
		if ( !tokenName ) return NULL;
		auto it = m_Map.find( NormKey( tokenName ) );
		if ( it == m_Map.end() ) return NULL;
		return (wchar_t *)m_Entries[it->second].value.c_str();
	}

	virtual const wchar_t *FindSafe( const char *tokenName )
	{
		wchar_t *w = Find( tokenName );
		if ( w ) return w;
		static std::wstring s_fallback;
		s_fallback = Utf8ToW( tokenName ? tokenName : "" );
		return s_fallback.c_str();
	}

	virtual int ConvertANSIToUnicode( const char *ansi, wchar_t *unicode, int unicodeBufferSizeInBytes )
	{
		if ( !unicode || unicodeBufferSizeInBytes <= 0 ) return 0;
		return V_UTF8ToUnicode( ansi ? ansi : "", unicode, unicodeBufferSizeInBytes ) / (int)sizeof( wchar_t );
	}

	virtual int ConvertUnicodeToANSI( const wchar_t *unicode, char *ansi, int ansiBufferSize )
	{
		if ( !ansi || ansiBufferSize <= 0 ) return 0;
		return V_UnicodeToUTF8( unicode ? unicode : L"", ansi, ansiBufferSize );
	}

	virtual LocalizeStringIndex_t FindIndex( const char *tokenName )
	{
		if ( !tokenName ) return LOCALIZE_INVALID_STRING_INDEX;
		auto it = m_Map.find( NormKey( tokenName ) );
		return it == m_Map.end() ? LOCALIZE_INVALID_STRING_INDEX : it->second;
	}

	virtual const char *GetNameByIndex( LocalizeStringIndex_t index )
	{
		return index < m_Entries.size() ? m_Entries[index].name.c_str() : NULL;
	}

	virtual wchar_t *GetValueByIndex( LocalizeStringIndex_t index )
	{
		return index < m_Entries.size() ? (wchar_t *)m_Entries[index].value.c_str() : NULL;
	}

	virtual LocalizeStringIndex_t GetFirstStringIndex() { return m_Entries.empty() ? LOCALIZE_INVALID_STRING_INDEX : 0; }
	virtual LocalizeStringIndex_t GetNextStringIndex( LocalizeStringIndex_t index )
	{
		return ( index + 1 < m_Entries.size() ) ? ( index + 1 ) : LOCALIZE_INVALID_STRING_INDEX;
	}

	virtual void AddString( const char *tokenName, wchar_t *unicodeString, const char *fileName )
	{
		if ( !tokenName ) return;
		std::string key = NormKey( tokenName );
		auto it = m_Map.find( key );
		if ( it != m_Map.end() )
		{
			m_Entries[it->second].value = unicodeString ? unicodeString : L"";
			m_Entries[it->second].utf8 = WToUtf8( m_Entries[it->second].value.c_str() );
			return;
		}
		LocEntry e;
		e.name = tokenName;
		e.value = unicodeString ? unicodeString : L"";
		e.utf8 = WToUtf8( e.value.c_str() );
		e.filename = fileName ? fileName : "";
		uint32 idx = (uint32)m_Entries.size();
		m_Entries.push_back( e );
		m_Map[key] = idx;
	}

	virtual void SetValueByIndex( LocalizeStringIndex_t index, wchar_t *newValue )
	{
		if ( index < m_Entries.size() )
		{
			m_Entries[index].value = newValue ? newValue : L"";
			m_Entries[index].utf8 = WToUtf8( m_Entries[index].value.c_str() );
		}
	}

	virtual bool SaveToFile( const char * ) { return false; }
	virtual int GetLocalizationFileCount() { return (int)m_Files.size(); }
	virtual const char *GetLocalizationFileName( int index ) { return ( index >= 0 && index < (int)m_Files.size() ) ? m_Files[index].c_str() : ""; }
	virtual const char *GetFileNameByIndex( LocalizeStringIndex_t index ) { return index < m_Entries.size() ? m_Entries[index].filename.c_str() : ""; }
	virtual void ReloadLocalizationFiles() {}

	virtual void ConstructString( wchar_t *out, int outBytes, const char *tokenName, KeyValues *kv )
	{
		const wchar_t *fmt = FindSafe( tokenName );
		ConstructStringKeyValuesInternal( out, outBytes, fmt, kv );
	}

	virtual void ConstructString( wchar_t *out, int outBytes, LocalizeStringIndex_t idx, KeyValues *kv )
	{
		const wchar_t *fmt = GetValueByIndex( idx );
		ConstructStringKeyValuesInternal( out, outBytes, fmt ? fmt : L"", kv );
	}

	virtual void SetTextQuery( ILocalizeTextQuery * ) {}
	virtual void InstallChangeCallback( ILocalizationChangeCallback * ) {}
	virtual void RemoveChangeCallback( ILocalizationChangeCallback * ) {}
	virtual wchar_t *GetAsianFrequencySequence( const char * ) { return (wchar_t *)L""; }

	virtual const char *FindAsUTF8( const char *pchTokenName )
	{
		if ( !pchTokenName ) return "";
		auto it = m_Map.find( NormKey( pchTokenName ) );
		if ( it == m_Map.end() ) return pchTokenName;
		return m_Entries[it->second].utf8.c_str();
	}

protected:
	virtual void ConstructStringVArgsInternal( char *out, int outBytes, const char *fmt, int, va_list )
	{
		if ( out && outBytes > 0 ) V_strncpy( out, fmt ? fmt : "", outBytes );
	}
	virtual void ConstructStringVArgsInternal( wchar_t *out, int outBytes, const wchar_t *fmt, int, va_list )
	{
		if ( out && outBytes >= (int)sizeof(wchar_t) )
		{
			wcsncpy( out, fmt ? fmt : L"", outBytes / sizeof(wchar_t) - 1 );
			out[outBytes / sizeof(wchar_t) - 1] = 0;
		}
	}
	virtual void ConstructStringKeyValuesInternal( char *out, int outBytes, const char *fmt, KeyValues * )
	{
		if ( out && outBytes > 0 ) V_strncpy( out, fmt ? fmt : "", outBytes );
	}
	virtual void ConstructStringKeyValuesInternal( wchar_t *out, int outBytes, const wchar_t *fmt, KeyValues * )
	{
		if ( out && outBytes >= (int)sizeof(wchar_t) )
		{
			wcsncpy( out, fmt ? fmt : L"", outBytes / sizeof(wchar_t) - 1 );
			out[outBytes / sizeof(wchar_t) - 1] = 0;
		}
	}
};

static CLocalize g_Localize;
EXPOSE_SINGLE_INTERFACE_GLOBALVAR( CLocalize, ILocalize, LOCALIZE_INTERFACE_VERSION, g_Localize );
