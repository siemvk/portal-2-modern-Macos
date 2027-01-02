//========= Copyright © 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#include "vstartcoopgame.h"

#include "vgenericpanellist.h"
#include "engineinterface.h"
#include "vfooterpanel.h"
#include "vhybridbutton.h"
#include "vdropdownmenu.h"
#include "vflyoutmenu.h"
#include "uigamedata.h"
#include "vdownloadcampaign.h"
#include "gameui_util.h"

#include "vgui/isurface.h"
#include "vgui/iborder.h"
#include "vgui_controls/label.h"
#include "vgui_controls/button.h"
#include "vgui_controls/imagepanel.h"
#include "vgui/ilocalize.h"
#include "vgenericconfirmation.h"
#include "vgamesettings.h"
#include "vgetlegacydata.h"
#ifdef POSIX
#include <ifaddrs.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#endif

#include "fmtstr.h"
#include "filesystem.h"
#include "smartptr.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace BaseModUI;

char CStartCoopGame::sm_szGameMode[64] = {0};
char CStartCoopGame::sm_szChallengeMap[64] = {0};

#if defined( NO_STEAM )
static char s_szLastLanHostIP[128] = "";
static bool s_bWaitingForLanPartner = false;
static bool s_bWaitDialogShown = false;
static char s_szPendingCoopMap[64] = "mp_coop_start";
static char s_szHostWaitMsg[256] = "";

static const char *GetCoopLaunchMap( bool bDefaultCalibration )
{
	const char *szChallenge = CStartCoopGame::CoopChallengeMap();
	if ( szChallenge && szChallenge[0] && V_stricmp( szChallenge, "default" ) != 0 )
		return szChallenge;
	if ( bDefaultCalibration )
	{
		KeyValues *kvProgress = new KeyValues( "CoopProgress" );
		bool bStartDone = kvProgress->LoadFromFile( g_pFullFileSystem, "cfg/coop_progress.txt", "MOD" ) && kvProgress->GetInt( "mp_coop_start" ) != 0;
		kvProgress->deleteThis();
		return bStartDone ? "mp_coop_lobby_3" : "mp_coop_start";
	}
	return "mp_coop_lobby_3";
}

static void GetLocalHostIPString( char *outBuf, size_t outSize )
{
	V_strncpy( outBuf, "127.0.0.1", outSize );
#ifdef POSIX
	struct ifaddrs *ifaddr = NULL;
	if ( getifaddrs( &ifaddr ) == 0 && ifaddr )
	{
		char lanIP[64] = "";
		char vpnIP[64] = "";
		for ( struct ifaddrs *ifa = ifaddr; ifa != NULL; ifa = ifa->ifa_next )
		{
			if ( !ifa->ifa_addr || ifa->ifa_addr->sa_family != AF_INET )
				continue;
			struct sockaddr_in *sin = (struct sockaddr_in *)ifa->ifa_addr;
			const unsigned char *b = (const unsigned char *)&sin->sin_addr.s_addr;
			if ( b[0] == 127 )
				continue;
			char ipStr[64];
			if ( !inet_ntop( AF_INET, &sin->sin_addr, ipStr, sizeof( ipStr ) ) )
				continue;
			if ( b[0] == 100 && ( b[1] & 0xC0 ) == 64 )
			{
				if ( !vpnIP[0] ) V_strncpy( vpnIP, ipStr, sizeof( vpnIP ) );
			}
			else if ( !lanIP[0] )
			{
				V_strncpy( lanIP, ipStr, sizeof( lanIP ) );
			}
		}
		freeifaddrs( ifaddr );
		if ( lanIP[0] && vpnIP[0] )
			V_snprintf( outBuf, outSize, "%s (LAN) / %s (VPN)", lanIP, vpnIP );
		else if ( lanIP[0] )
			V_strncpy( outBuf, lanIP, outSize );
		else if ( vpnIP[0] )
			V_strncpy( outBuf, vpnIP, outSize );
	}
#endif
}

static void OnCancelLanHostWait()
{
	s_bWaitingForLanPartner = false;
	s_bWaitDialogShown = false;
	engine->ClientCmd( "disconnect\n" );
}

namespace BaseModUI { void UpdateLanCoopHostWait(); }
void BaseModUI::UpdateLanCoopHostWait()
{
	if ( !s_bWaitingForLanPartner )
		return;

	if ( !engine->IsInGame() )
	{
		if ( s_bWaitDialogShown )
		{
			s_bWaitingForLanPartner = false;
			s_bWaitDialogShown = false;
		}
		return;
	}

	if ( !s_bWaitDialogShown )
	{
		s_bWaitDialogShown = true;
		engine->ClientCmd( "stop_transition_videos_fadeout 0.1\n" );
		char szIP[128];
		GetLocalHostIPString( szIP, sizeof( szIP ) );
		V_snprintf( s_szHostWaitMsg, sizeof( s_szHostWaitMsg ), "Waiting for partner to connect...\nYour IP: %s (port 27015)", szIP );
		GenericConfirmation *pDlg = static_cast<GenericConfirmation*>( CBaseModPanel::GetSingleton().OpenWindow( WT_GENERICCONFIRMATION, NULL, false ) );
		if ( pDlg )
		{
			GenericConfirmation::Data_t data;
			data.pWindowTitle = "HOSTING LAN CO-OP";
			data.pMessageText = s_szHostWaitMsg;
			data.bCancelButtonEnabled = true;
			data.pCancelButtonText = "CANCEL";
			data.pfnCancelCallback = OnCancelLanHostWait;
			pDlg->SetUsageData( data );
		}
		return;
	}

	// Check if Player 2 has connected
	player_info_t pi;
	if ( engine->GetPlayerInfo( 2, &pi ) && !pi.fakeplayer )
	{
		s_bWaitingForLanPartner = false;
		s_bWaitDialogShown = false;
		CBaseModPanel::GetSingleton().CloseAllWindows( CBaseModPanel::CLOSE_POLICY_EVEN_MSGS );
		if ( V_stricmp( s_szPendingCoopMap, "mp_coop_lobby_3" ) != 0 )
		{
			engine->ClientCmd( CFmtStr( "changelevel %s\n", s_szPendingCoopMap ) );
		}
		else
		{
			engine->ClientCmd( "gameui_hide\n" );
		}
	}
}

static void ConnectToLanIP( const char *szRawAddr )
{
	char szAddr[128] = {0};
	V_strncpy( szAddr, szRawAddr ? szRawAddr : "", sizeof( szAddr ) );
	char *pStart = szAddr;
	while ( *pStart == ' ' || *pStart == '\t' ) ++pStart;
	char *pEnd = pStart + Q_strlen( pStart );
	while ( pEnd > pStart && ( pEnd[-1] == ' ' || pEnd[-1] == '\t' || pEnd[-1] == '\r' || pEnd[-1] == '\n' ) ) *--pEnd = '\0';
	if ( !pStart[0] )
		return;

	V_strncpy( s_szLastLanHostIP, pStart, sizeof( s_szLastLanHostIP ) );
	CBaseModPanel::GetSingleton().CloseAllWindows();
	engine->ClientCmd( CFmtStr( "connect %s\n", pStart ) );
}
#endif

CStartCoopGame::CStartCoopGame( vgui::Panel *parent, const char *panelName ) : BaseClass( parent, panelName, false, true ), m_pJoinIPInput( NULL )
{
	SetProportional( true );
	SetDeleteSelfOnClose( true );

	SetDialogTitle( "#Portal2UI_PlayCoop_Header" );
	SetFooterEnabled( true );
	
	memset( sm_szGameMode, 0, sizeof( sm_szGameMode ) ); // make sm_szGameMode static
}

void CStartCoopGame::ApplySettings( KeyValues *pInResourceData )
{
#if defined( NO_STEAM )
	if ( pInResourceData )
		pInResourceData->SetInt( "tall", 4 );
#endif
	BaseClass::ApplySettings( pInResourceData );
}

void CStartCoopGame::OnKeyCodePressed(vgui::KeyCode code)
{
	BaseClass::OnKeyCodePressed( code );

	if ( IsX360() && ( GetBaseButtonCode( code ) == KEY_XBUTTON_Y ) )
	{
		OnCommand( "BtnPlayLan" );
	}
}

void CStartCoopGame::OnKeyCodeTyped( vgui::KeyCode code )
{
#if defined( NO_STEAM )
	if ( ( code == KEY_ENTER || code == KEY_PAD_ENTER ) && m_pJoinIPInput && m_pJoinIPInput->HasFocus() )
	{
		OnCommand( "BtnPlayLan" );
		return;
	}
#endif
	BaseClass::OnKeyCodeTyped( code );
}

void CStartCoopGame::OnThink()
{
	BaseClass::OnThink();
#if defined( NO_STEAM )
	if ( m_pJoinIPInput )
	{
		bool bFocus = m_pJoinIPInput->HasFocus();
		m_pJoinIPInput->SetFgColor( bFocus ? m_TextEntryFocusFg : m_TextEntryNonFocusFg );
		m_pJoinIPInput->SetBgColor( bFocus ? m_TextEntryFocusBg : m_TextEntryNonFocusBg );
		m_pJoinIPInput->SetCursorColor( bFocus ? m_TextEntryFocusFg : m_TextEntryNonFocusFg );
	}
#endif
}

void CStartCoopGame::SetDataSettings( KeyValues *pSettings )
{
	V_strncpy( sm_szGameMode, pSettings->GetString( "mode", "coop" ), sizeof( sm_szGameMode ) );
	V_strncpy( sm_szChallengeMap, pSettings->GetString( "challenge_map", "default" ), sizeof( sm_szChallengeMap ) );
}

void CStartCoopGame::OnCommand( char const *szCommand )
{
	if ( !Q_strcmp( szCommand, "BtnPlayOnline" ) )
	{
#if defined( NO_STEAM )
		V_strncpy( s_szPendingCoopMap, GetCoopLaunchMap( true ), sizeof( s_szPendingCoopMap ) );
		s_bWaitingForLanPartner = true;
		s_bWaitDialogShown = false;
		CBaseModPanel::GetSingleton().CloseAllWindows();
		engine->ClientCmd( "map mp_coop_lobby_3\n" );
#else
		CUIGameData::Get()->InitiateOnlineCoopPlay( this, "playonline", sm_szGameMode, sm_szChallengeMap );
#endif
		return;
	}
	else if ( !Q_strcmp( szCommand, "BtnPlayLan" ) )
	{
#if defined( NO_STEAM )
		if ( m_pJoinIPInput )
		{
			char szBuf[128] = {0};
			m_pJoinIPInput->GetText( szBuf, sizeof( szBuf ) );
			ConnectToLanIP( szBuf );
		}
#else
		CUIGameData::Get()->InitiateOnlineCoopPlay( this, "playlan", sm_szGameMode, sm_szChallengeMap );
#endif
		return;
	}
	else if ( !Q_strcmp( szCommand, "BtnPlaySplitscreen" ) )
	{
#if defined( NO_STEAM )
		CBaseModPanel::GetSingleton().CloseAllWindows();
		engine->ClientCmd( CFmtStr( "ss_map %s\n", GetCoopLaunchMap( false ) ) );
#else
		CUIGameData::Get()->InitiateSplitscreenPartnerDetection( sm_szGameMode, sm_szChallengeMap );
#endif
		return;
	}
	else if( !Q_strcmp( szCommand, "Back" ) )
	{
		// Act as though 360 back button was pressed
		OnKeyCodePressed( ButtonCodeToJoystickButtonCode( KEY_XBUTTON_B, CBaseModPanel::GetSingleton().GetLastActiveUserId() ) );
		return;
	}

	BaseClass::OnCommand( szCommand );
}

void CStartCoopGame::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );

#if defined( NO_STEAM )
	BaseModHybridButton *pHostBtn = dynamic_cast<BaseModHybridButton*>( FindChildByName( "BtnPlayOnline" ) );
	BaseModHybridButton *pSplitBtn = dynamic_cast<BaseModHybridButton*>( FindChildByName( "BtnPlaySplitscreen" ) );
	BaseModHybridButton *pJoinBtn = dynamic_cast<BaseModHybridButton*>( FindChildByName( "BtnPlayLan" ) );
	if ( pHostBtn )
	{
		pHostBtn->SetText( "HOST LAN / DIRECT IP" );
	}
	if ( pSplitBtn )
	{
		pSplitBtn->SetText( "PLAY SPLITSCREEN" );
	}
	if ( !pJoinBtn && pHostBtn && pSplitBtn )
	{
		pJoinBtn = new BaseModHybridButton( this, "BtnPlayLan", "JOIN LAN / DIRECT IP", this, "BtnPlayLan" );
		pJoinBtn->SetScheme( GetScheme() );
		pJoinBtn->SetProportional( IsProportional() );
		KeyValues *kv = new KeyValues( "BtnPlayLan" );
		kv->SetString( "Style", "DefaultButton" );
		kv->SetString( "ActivationType", "1" );
		kv->SetString( "textAlignment", "west" );
		kv->SetInt( "paintbackground", 0 );
		kv->SetInt( "paintborder", 0 );
		pJoinBtn->ApplySettings( kv );
		kv->deleteThis();
		pJoinBtn->SetPaintBackgroundEnabled( false );
		pJoinBtn->SetPaintBorderEnabled( false );
		pJoinBtn->InvalidateLayout( false, true );
	}
	m_TextEntryFocusFg = GetSchemeColor( "HybridButton.FocusColorAlt", pScheme );
	m_TextEntryFocusBg = GetSchemeColor( "HybridButton.MouseOverCursorColorAlt", pScheme );
	m_TextEntryNonFocusFg = GetSchemeColor( "HybridButton.TextColorAlt", pScheme );
	m_TextEntryNonFocusBg = Color( 0, 0, 0, 64 );
	if ( !m_pJoinIPInput )
	{
		m_pJoinIPInput = new vgui::TextEntry( this, "TxtJoinIP" );
	}
	m_pJoinIPInput->SetFont( pScheme->GetFont( "FriendsListStatusLine", IsProportional() ) );
	m_pJoinIPInput->SetMultiline( false );
	m_pJoinIPInput->SetEditable( true );
	m_pJoinIPInput->SetEnabled( true );
	m_pJoinIPInput->SetVisible( true );
	m_pJoinIPInput->SetMaximumCharCount( 64 );
	m_pJoinIPInput->SelectAllOnFirstFocus( true );
	m_pJoinIPInput->SetSelectionTextColor( m_TextEntryNonFocusFg );
	m_pJoinIPInput->SetFgColor( m_TextEntryNonFocusFg );
	m_pJoinIPInput->SetBgColor( m_TextEntryNonFocusBg );
	m_pJoinIPInput->SetCursorColor( m_TextEntryNonFocusFg );
	m_pJoinIPInput->SetText( s_szLastLanHostIP[0] ? s_szLastLanHostIP : "127.0.0.1" );

	if ( pHostBtn && pSplitBtn && pJoinBtn )
	{
		int hx, hy, hw, hh, sx, sy, sw, sh;
		pHostBtn->GetBounds( hx, hy, hw, hh );
		pSplitBtn->GetBounds( sx, sy, sw, sh );
		int stepY = ( sy > hy ) ? ( sy - hy ) : sh;
		int padX = vgui::scheme()->GetProportionalScaledValueEx( GetScheme(), 8 );
		int ipW = MAX( sw - padX * 2, vgui::scheme()->GetProportionalScaledValueEx( GetScheme(), 180 ) );
		m_pJoinIPInput->SetBounds( sx + padX, sy + stepY, ipW, sh );
		pJoinBtn->SetBounds( sx, sy + stepY * 2, sw, sh );
		pJoinBtn->SetVisible( true );
		pJoinBtn->SetEnabled( true );
		pHostBtn->SetNavUp( pJoinBtn );
		pHostBtn->SetNavDown( pSplitBtn );
		pSplitBtn->SetNavUp( pHostBtn );
		pSplitBtn->SetNavDown( pJoinBtn );
		pJoinBtn->SetNavUp( pSplitBtn );
		pJoinBtn->SetNavDown( pHostBtn );
	}
#endif

	if ( vgui::Panel *panel = FindChildByName( "BtnPlayOnline" ) )
	{
		if ( m_ActiveControl )
		{
			m_ActiveControl->NavigateFrom();
		}
		panel->NavigateTo();
	}

	UpdateFooter();
}

void CStartCoopGame::Activate()
{
	BaseClass::Activate();
	UpdateFooter();
}

void CStartCoopGame::UpdateFooter()
{
	CBaseModFooterPanel *pFooter = BaseModUI::CBaseModPanel::GetSingleton().GetFooterPanel();
	if ( pFooter )
	{
		pFooter->SetButtons( FB_ABUTTON | FB_BBUTTON | ( IsX360() ? FB_YBUTTON : FB_NONE ) );
		pFooter->SetButtonText( FB_ABUTTON, "#L4D360UI_Select" );
		pFooter->SetButtonText( FB_BBUTTON, "#L4D360UI_Back" );
		if ( IsX360() )
		{
			pFooter->SetButtonText( FB_YBUTTON, "#Portal2UI_PlayLan_Footer" );
		}
	}
}

