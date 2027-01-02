//========= Copyright (c) 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: Transition from the menu into the game, cannot be stopped
//          (Under NO_STEAM, renders the offline Robot Enrichment cosmetic selector)
//
//=====================================================================================//

#include "vfadeouttoeconui.h"
#include "vfooterpanel.h"
#include "vgui/isurface.h"
#include "vgui/ilocalize.h"
#include "transitionpanel.h"
#include "inputsystem/iinputsystem.h"
#include "filesystem.h"
#include "fmtstr.h"
#include "VGuiMatSurface/IMatSystemSurface.h"
#include "materialsystem/imaterial.h"
#include "materialsystem/imaterialsystem.h"

// memdbgon must be the last include file in a .cpp file!!!
#include "tier0/memdbgon.h"

using namespace vgui;
using namespace BaseModUI;

#if defined( NO_STEAM )
static ConVar cl_p2_cosmetic_head( "cl_p2_cosmetic_head", "0", FCVAR_ARCHIVE | FCVAR_USERINFO, "Selected co-op hat cosmetic item ID" );
static ConVar cl_p2_cosmetic_misc( "cl_p2_cosmetic_misc", "0", FCVAR_ARCHIVE | FCVAR_USERINFO, "Selected co-op misc cosmetic item ID" );
static ConVar cl_p2_cosmetic_skin( "cl_p2_cosmetic_skin", "0", FCVAR_ARCHIVE | FCVAR_USERINFO, "Selected co-op skin cosmetic item ID" );

struct EnrichmentItem_t
{
	int id;
	char name[64];
	char locToken[64];
	char iconPath[160];
	int textureId;
};

static CUtlVector<EnrichmentItem_t> s_EnrichmentItems[3]; // 0=head, 1=misc, 2=skin
static bool s_bEnrichmentLoaded = false;

static ConVar *GetEnrichmentCvar( int tab )
{
	if ( tab == 0 ) return &cl_p2_cosmetic_head;
	if ( tab == 1 ) return &cl_p2_cosmetic_misc;
	return &cl_p2_cosmetic_skin;
}

static void EnsureEnrichmentItemsLoaded()
{
	if ( s_bEnrichmentLoaded )
		return;
	s_bEnrichmentLoaded = true;

	const char *defNames[3] = { "None", "None", "Default" };
	for ( int t = 0; t < 3; ++t )
	{
		EnrichmentItem_t noneItem;
		noneItem.id = 0;
		V_strncpy( noneItem.name, defNames[t], sizeof( noneItem.name ) );
		noneItem.locToken[0] = '\0';
		noneItem.iconPath[0] = '\0';
		noneItem.textureId = -1;
		s_EnrichmentItems[t].AddToTail( noneItem );
	}

	KeyValues *kv = new KeyValues( "items_game" );
	if ( !kv->LoadFromFile( g_pFullFileSystem, "scripts/items/items_game.txt", "GAME" ) )
	{
		kv->deleteThis();
		return;
	}
	if ( KeyValues *pItems = kv->FindKey( "items" ) )
	{
		for ( KeyValues *pSub = pItems->GetFirstTrueSubKey(); pSub; pSub = pSub->GetNextTrueSubKey() )
		{
			const char *szId = pSub->GetName();
			if ( !szId || !V_stricmp( szId, "default" ) || !V_stricmp( szId, "0" ) )
				continue;
			const char *szSlot = pSub->GetString( "item_slot", "" );
			int tab = -1;
			if ( !V_stricmp( szSlot, "head" ) ) tab = 0;
			else if ( !V_stricmp( szSlot, "misc" ) ) tab = 1;
			else if ( !V_stricmp( szSlot, "skin" ) ) tab = 2;
			else continue;

			bool hasModel = pSub->GetString( "model_player", "" )[0] != 0;
			if ( !hasModel )
			{
				if ( KeyValues *pPerClass = pSub->FindKey( "model_player_per_class" ) )
					hasModel = pPerClass->GetString( "ballbot", "" )[0] != 0 || pPerClass->GetString( "eggbot", "" )[0] != 0;
			}
			if ( !hasModel )
				continue;

			EnrichmentItem_t item;
			item.id = atoi( szId );
			V_strncpy( item.name, pSub->GetString( "name", szId ), sizeof( item.name ) );
			V_strncpy( item.locToken, pSub->GetString( "item_name", "" ), sizeof( item.locToken ) );
			V_strncpy( item.iconPath, pSub->GetString( "image_inventory", "" ), sizeof( item.iconPath ) );
			item.textureId = -1;
			s_EnrichmentItems[tab].AddToTail( item );
		}
	}
	kv->deleteThis();
}

static int GetEnrichmentTexture( EnrichmentItem_t &item )
{
	if ( item.textureId != -1 || !item.iconPath[0] )
		return item.textureId;

	if ( materials )
	{
		IMaterial *pMat = materials->FindMaterial( item.iconPath, TEXTURE_GROUP_VGUI, false );
		if ( !pMat || pMat->IsErrorMaterial() )
		{
			item.iconPath[0] = '\0';
			return -1;
		}
		pMat->SetMaterialVarFlag( MATERIAL_VAR_IGNOREZ, true );
	}

	item.textureId = surface()->CreateNewTextureID();
	surface()->DrawSetTextureFile( item.textureId, item.iconPath, true, false );
	return item.textureId;
}

static void CC_OpenEconUI_NoSteam( const CCommand &args )
{
	CBaseModPanel::GetSingleton().OpenWindow( WT_FADEOUTTOECONUI, CBaseModPanel::GetSingleton().GetWindow( CBaseModPanel::GetSingleton().GetActiveWindowType() ), true );
}
static ConCommand open_econui_nosteam( "open_econui", CC_OpenEconUI_NoSteam, "Open offline Robot Enrichment UI" );

static void GetEnrichmentDisplayName( const EnrichmentItem_t &item, wchar_t *outBuf, size_t outBytes )
{
	if ( item.locToken[0] )
	{
		const wchar_t *pLoc = g_pVGuiLocalize->Find( item.locToken );
		if ( pLoc && pLoc[0] )
		{
			V_wcsncpy( outBuf, pLoc, (int)outBytes );
			return;
		}
	}
	g_pVGuiLocalize->ConvertANSIToUnicode( item.name, outBuf, (int)outBytes );
}

static void DrawCenteredText( HFont font, int cx, int y, Color col, const wchar_t *text )
{
	if ( !font || !text || !text[0] )
		return;
	int tw = 0, th = 0;
	surface()->GetTextSize( font, text, tw, th );
	surface()->DrawSetTextFont( font );
	surface()->DrawSetTextColor( col );
	surface()->DrawSetTextPos( cx - tw / 2, y );
	surface()->DrawPrintText( text, V_wcslen( text ) );
}

static const int kGridCols = 5;
static const int kGridRows = 4;
static const int kItemsPerPage = kGridCols * kGridRows;

struct EnrichmentLayout_t
{
	int panelX, panelY, panelW, panelH;
	int tabX[3], tabY, tabW, tabH;
	int gridX, gridY, tileW, tileH, gapX, gapY;
	int backX, backY, backW, backH;
	int prevX, prevY, prevW, prevH;
	int nextX, nextY, nextW, nextH;
};

static void ComputeEnrichmentLayout( int sw, int sh, EnrichmentLayout_t &L )
{
	L.panelW = (int)( sw * 0.78f );
	L.panelH = (int)( sh * 0.84f );
	L.panelX = ( sw - L.panelW ) / 2;
	L.panelY = ( sh - L.panelH ) / 2;

	int padX = MAX( 20, L.panelW / 32 );
	int headerH = MAX( 54, L.panelH / 11 );
	int footerH = MAX( 48, L.panelH / 12 );

	L.tabH = MAX( 32, L.panelH / 18 );
	L.tabY = L.panelY + headerH;
	int tabGap = 10;
	L.tabW = ( L.panelW - padX * 2 - tabGap * 2 ) / 3;
	for ( int t = 0; t < 3; ++t )
		L.tabX[t] = L.panelX + padX + t * ( L.tabW + tabGap );

	L.gridX = L.panelX + padX;
	L.gridY = L.tabY + L.tabH + 14;
	int gridW = L.panelW - padX * 2;
	int gridH = ( L.panelY + L.panelH - footerH - 12 ) - L.gridY;
	L.gapX = 10;
	L.gapY = 10;
	L.tileW = ( gridW - L.gapX * ( kGridCols - 1 ) ) / kGridCols;
	L.tileH = ( gridH - L.gapY * ( kGridRows - 1 ) ) / kGridRows;

	L.backW = 120;
	L.backH = 34;
	L.backX = L.panelX + padX;
	L.backY = L.panelY + L.panelH - footerH + ( footerH - L.backH ) / 2;

	L.prevW = 110;
	L.prevH = 34;
	L.nextW = 110;
	L.nextH = 34;
	L.nextX = L.panelX + L.panelW - padX - L.nextW;
	L.nextY = L.backY;
	L.prevX = L.nextX - L.prevW - 10;
	L.prevY = L.backY;
}

static bool PtInRect( int x, int y, int rx, int ry, int rw, int rh )
{
	return x >= rx && x < rx + rw && y >= ry && y < ry + rh;
}
#endif // NO_STEAM

CFadeOutToEconUI::CFadeOutToEconUI( vgui::Panel *pParent, const char *pPanelName ) : 
	BaseClass( pParent, pPanelName, false, false )
{
	SetProportional( true );
	SetDeleteSelfOnClose( true );
	SetFooterEnabled( false );
	SetPaintBackgroundEnabled( true );

	AddFrameListener( this );

	m_bStarted = false;
	m_nFrames = 0;
#if defined( NO_STEAM )
	m_nActiveTab = 0;
	m_nPage = 0;
	m_nHoverTile = -1;
	m_nHoverTab = -1;
	m_bHoverBack = false;
	m_bHoverPrev = false;
	m_bHoverNext = false;
	m_hTitleFont = INVALID_FONT;
	m_hTabFont = INVALID_FONT;
	m_hItemFont = INVALID_FONT;
	SetMouseInputEnabled( true );
	SetKeyBoardInputEnabled( true );
	EnsureEnrichmentItemsLoaded();
#endif

	int screenWide, screenTall;
	surface()->GetScreenSize( screenWide, screenTall );

	SetPos( 0, 0 );
	SetSize( screenWide, screenTall );

#if !defined( NO_STEAM )
	// marking this very early, solves some odd timing problems getting to this screen where the effect is not as stable as desired
	CBaseModPanel::GetSingleton().GetTransitionEffectPanel()->MarkTilesInRect( 0, 0, screenWide, screenTall, WT_FADEOUTTOECONUI );
#endif

	UpdateFooter();
}

CFadeOutToEconUI::~CFadeOutToEconUI()
{
	RemoveFrameListener( this );
}

void CFadeOutToEconUI::Activate()
{
	BaseClass::Activate();
	UpdateFooter();
}

void CFadeOutToEconUI::OnKeyCodePressed( KeyCode code )
{
#if defined( NO_STEAM )
	ButtonCode_t baseCode = GetBaseButtonCode( code );
	if ( baseCode == KEY_ESCAPE || baseCode == KEY_XBUTTON_B )
	{
		surface()->PlaySound( "UI/buttonclickrelease.wav" );
		NavigateBack();
		return;
	}
#endif
	// absorb other key presses
}

void CFadeOutToEconUI::RunFrame()
{
#if defined( NO_STEAM )
	return;
#else
	// the transition effect may be disabled, ensure the game starts
	// otherwise, hold off until the transition effect has completed
	if ( !CBaseModPanel::GetSingleton().GetTransitionEffectPanel()->IsEffectEnabled() )
	{
		StartEconUI();
	}
	else if ( m_nFrames > 1 && !CBaseModPanel::GetSingleton().GetTransitionEffectPanel()->IsEffectActive() )
	{
		StartEconUI();
	}
#endif
}

void CFadeOutToEconUI::UpdateFooter()
{
	CBaseModFooterPanel *pFooter = BaseModUI::CBaseModPanel::GetSingleton().GetFooterPanel();
	if ( pFooter )
	{
		// ensure the footer stays off
		pFooter->SetButtons( 0 );
	}
}

#if defined( NO_STEAM )
void CFadeOutToEconUI::ApplySchemeSettings( vgui::IScheme *pScheme )
{
	BaseClass::ApplySchemeSettings( pScheme );
	m_hTitleFont = pScheme->GetFont( "MainBold", true );
	if ( !m_hTitleFont ) m_hTitleFont = pScheme->GetFont( "DefaultLarge", true );
	m_hTabFont = pScheme->GetFont( "FriendsListStatusLine", true );
	if ( !m_hTabFont ) m_hTabFont = pScheme->GetFont( "Default", true );
	m_hItemFont = pScheme->GetFont( "DefaultSmall", false );
	if ( !m_hItemFont ) m_hItemFont = pScheme->GetFont( "Default", false );
}

void CFadeOutToEconUI::OnCursorMoved( int x, int y )
{
	EnrichmentLayout_t L;
	ComputeEnrichmentLayout( GetWide(), GetTall(), L );

	m_nHoverTab = -1;
	for ( int t = 0; t < 3; ++t )
	{
		if ( PtInRect( x, y, L.tabX[t], L.tabY, L.tabW, L.tabH ) )
		{
			m_nHoverTab = t;
			break;
		}
	}

	m_nHoverTile = -1;
	int total = s_EnrichmentItems[m_nActiveTab].Count();
	int startIdx = m_nPage * kItemsPerPage;
	for ( int slot = 0; slot < kItemsPerPage && startIdx + slot < total; ++slot )
	{
		int col = slot % kGridCols;
		int row = slot / kGridCols;
		int tx = L.gridX + col * ( L.tileW + L.gapX );
		int ty = L.gridY + row * ( L.tileH + L.gapY );
		if ( PtInRect( x, y, tx, ty, L.tileW, L.tileH ) )
		{
			m_nHoverTile = startIdx + slot;
			break;
		}
	}

	m_bHoverBack = PtInRect( x, y, L.backX, L.backY, L.backW, L.backH );
	m_bHoverPrev = PtInRect( x, y, L.prevX, L.prevY, L.prevW, L.prevH );
	m_bHoverNext = PtInRect( x, y, L.nextX, L.nextY, L.nextW, L.nextH );
}

void CFadeOutToEconUI::OnMousePressed( vgui::MouseCode code )
{
	if ( code != MOUSE_LEFT )
		return;

	int mx, my;
	surface()->SurfaceGetCursorPos( mx, my );
	ScreenToLocal( mx, my );
	OnCursorMoved( mx, my );

	if ( m_bHoverBack )
	{
		surface()->PlaySound( "UI/buttonclickrelease.wav" );
		NavigateBack();
		return;
	}

	if ( m_nHoverTab >= 0 && m_nHoverTab < 3 )
	{
		surface()->PlaySound( "UI/buttonclick.wav" );
		m_nActiveTab = m_nHoverTab;
		m_nPage = 0;
		return;
	}

	int total = s_EnrichmentItems[m_nActiveTab].Count();
	int numPages = ( total + kItemsPerPage - 1 ) / kItemsPerPage;
	if ( m_bHoverPrev && m_nPage > 0 )
	{
		surface()->PlaySound( "UI/buttonclick.wav" );
		m_nPage--;
		return;
	}
	if ( m_bHoverNext && m_nPage + 1 < numPages )
	{
		surface()->PlaySound( "UI/buttonclick.wav" );
		m_nPage++;
		return;
	}

	if ( m_nHoverTile >= 0 && m_nHoverTile < total )
	{
		surface()->PlaySound( "UI/buttonclick.wav" );
		GetEnrichmentCvar( m_nActiveTab )->SetValue( s_EnrichmentItems[m_nActiveTab][m_nHoverTile].id );
		if ( engine->IsInGame() )
		{
			engine->ClientCmd( "p2_cosmetic_apply\n" );
		}
		return;
	}
}

void CFadeOutToEconUI::Paint()
{
	BaseClass::Paint();
	EnsureEnrichmentItemsLoaded();

	int sw = GetWide(), sh = GetTall();
	EnrichmentLayout_t L;
	ComputeEnrichmentLayout( sw, sh, L );

	// Dimmed full-screen backdrop
	surface()->DrawSetColor( Color( 8, 12, 16, 200 ) );
	surface()->DrawFilledRect( 0, 0, sw, sh );

	// Main Portal 2 dialog box
	surface()->DrawSetColor( Color( 20, 25, 30, 242 ) );
	surface()->DrawFilledRect( L.panelX, L.panelY, L.panelX + L.panelW, L.panelY + L.panelH );
	surface()->DrawSetColor( Color( 70, 95, 115, 220 ) );
	surface()->DrawOutlinedRect( L.panelX, L.panelY, L.panelX + L.panelW, L.panelY + L.panelH );

	// Title
	DrawCenteredText( m_hTitleFont, L.panelX + L.panelW / 2, L.panelY + 14, Color( 235, 245, 255, 255 ), L"ROBOT ENRICHMENT" );

	// Category tabs
	const wchar_t *tabLabels[3] = { L"HATS", L"MISC & FLAGS", L"SKINS" };
	for ( int t = 0; t < 3; ++t )
	{
		bool active = ( t == m_nActiveTab );
		bool hover = ( t == m_nHoverTab );
		Color bg = active ? Color( 42, 130, 195, 245 ) : ( hover ? Color( 48, 60, 72, 235 ) : Color( 32, 39, 46, 230 ) );
		surface()->DrawSetColor( bg );
		surface()->DrawFilledRect( L.tabX[t], L.tabY, L.tabX[t] + L.tabW, L.tabY + L.tabH );
		surface()->DrawSetColor( active ? Color( 130, 210, 255, 255 ) : Color( 65, 80, 95, 200 ) );
		surface()->DrawOutlinedRect( L.tabX[t], L.tabY, L.tabX[t] + L.tabW, L.tabY + L.tabH );
		int tw = 0, th = 0;
		surface()->GetTextSize( m_hTabFont, tabLabels[t], tw, th );
		DrawCenteredText( m_hTabFont, L.tabX[t] + L.tabW / 2, L.tabY + ( L.tabH - th ) / 2, Color( 245, 250, 255, 255 ), tabLabels[t] );
	}

	// Item grid
	int curEquippedId = GetEnrichmentCvar( m_nActiveTab )->GetInt();
	int total = s_EnrichmentItems[m_nActiveTab].Count();
	int startIdx = m_nPage * kItemsPerPage;
	for ( int slot = 0; slot < kItemsPerPage && startIdx + slot < total; ++slot )
	{
		int idx = startIdx + slot;
		EnrichmentItem_t &item = s_EnrichmentItems[m_nActiveTab][idx];
		int col = slot % kGridCols;
		int row = slot / kGridCols;
		int tx = L.gridX + col * ( L.tileW + L.gapX );
		int ty = L.gridY + row * ( L.tileH + L.gapY );

		bool equipped = ( item.id == curEquippedId );
		bool hover = ( idx == m_nHoverTile );

		Color cardBg = equipped ? Color( 36, 62, 84, 240 ) : ( hover ? Color( 44, 54, 64, 235 ) : Color( 28, 34, 40, 225 ) );
		surface()->DrawSetColor( cardBg );
		surface()->DrawFilledRect( tx, ty, tx + L.tileW, ty + L.tileH );

		Color border = equipped ? Color( 255, 160, 40, 255 ) : ( hover ? Color( 110, 195, 255, 255 ) : Color( 60, 72, 84, 180 ) );
		surface()->DrawSetColor( border );
		surface()->DrawOutlinedRect( tx, ty, tx + L.tileW, ty + L.tileH );
		if ( equipped )
		{
			surface()->DrawOutlinedRect( tx + 1, ty + 1, tx + L.tileW - 1, ty + L.tileH - 1 );
		}

		// Item icon
		int tex = GetEnrichmentTexture( item );
		int iconAreaH = L.tileH - 26;
		if ( tex != -1 && iconAreaH > 16 )
		{
			int iw = MIN( L.tileW - 14, (int)( iconAreaH * 1.45f ) );
			int ih = (int)( iw * ( 82.0f / 128.0f ) );
			if ( ih > iconAreaH - 6 )
			{
				ih = iconAreaH - 6;
				iw = (int)( ih * ( 128.0f / 82.0f ) );
			}
			int ix = tx + ( L.tileW - iw ) / 2;
			int iy = ty + ( iconAreaH - ih ) / 2 + 2;
			surface()->DrawSetColor( Color( 255, 255, 255, 255 ) );
			surface()->DrawSetTexture( tex );
			surface()->DrawTexturedRect( ix, iy, ix + iw, iy + ih );
		}

		if ( equipped )
		{
			DrawCenteredText( m_hItemFont, tx + L.tileW / 2, ty + 4, Color( 255, 185, 70, 255 ), L"EQUIPPED" );
		}

		wchar_t wName[96];
		GetEnrichmentDisplayName( item, wName, sizeof( wName ) );
		DrawCenteredText( m_hItemFont, tx + L.tileW / 2, ty + L.tileH - 20, Color( 230, 238, 245, 255 ), wName );
	}

	// Footer: Back button
	surface()->DrawSetColor( m_bHoverBack ? Color( 55, 70, 85, 240 ) : Color( 34, 42, 50, 235 ) );
	surface()->DrawFilledRect( L.backX, L.backY, L.backX + L.backW, L.backY + L.backH );
	surface()->DrawSetColor( Color( 90, 115, 135, 220 ) );
	surface()->DrawOutlinedRect( L.backX, L.backY, L.backX + L.backW, L.backY + L.backH );
	int bw = 0, bh = 0;
	surface()->GetTextSize( m_hTabFont, L"BACK", bw, bh );
	DrawCenteredText( m_hTabFont, L.backX + L.backW / 2, L.backY + ( L.backH - bh ) / 2, Color( 240, 245, 250, 255 ), L"BACK" );

	// Footer: Pagination (if > 1 page)
	int numPages = ( total + kItemsPerPage - 1 ) / kItemsPerPage;
	if ( numPages > 1 )
	{
		Color pBg = ( m_bHoverPrev && m_nPage > 0 ) ? Color( 55, 70, 85, 240 ) : Color( 34, 42, 50, m_nPage > 0 ? 235 : 110 );
		surface()->DrawSetColor( pBg );
		surface()->DrawFilledRect( L.prevX, L.prevY, L.prevX + L.prevW, L.prevY + L.prevH );
		surface()->DrawSetColor( Color( 90, 115, 135, 200 ) );
		surface()->DrawOutlinedRect( L.prevX, L.prevY, L.prevX + L.prevW, L.prevY + L.prevH );
		DrawCenteredText( m_hItemFont, L.prevX + L.prevW / 2, L.prevY + 9, Color( 235, 240, 245, m_nPage > 0 ? 255 : 120 ), L"< PREV" );

		Color nBg = ( m_bHoverNext && m_nPage + 1 < numPages ) ? Color( 55, 70, 85, 240 ) : Color( 34, 42, 50, ( m_nPage + 1 < numPages ) ? 235 : 110 );
		surface()->DrawSetColor( nBg );
		surface()->DrawFilledRect( L.nextX, L.nextY, L.nextX + L.nextW, L.nextY + L.nextH );
		surface()->DrawSetColor( Color( 90, 115, 135, 200 ) );
		surface()->DrawOutlinedRect( L.nextX, L.nextY, L.nextX + L.nextW, L.nextY + L.nextH );
		DrawCenteredText( m_hItemFont, L.nextX + L.nextW / 2, L.nextY + 9, Color( 235, 240, 245, ( m_nPage + 1 < numPages ) ? 255 : 120 ), L"NEXT >" );
	}
}
#endif // NO_STEAM

void CFadeOutToEconUI::PaintBackground()
{
#if defined( NO_STEAM )
	return;
#else
	// count the frames to ensure painting has occurred
	m_nFrames++;

	int x, y, wide, tall;
	GetBounds( x, y, wide, tall );
	CBaseModPanel::GetSingleton().GetTransitionEffectPanel()->MarkTilesInRect( x, y, wide, tall, WT_FADEOUTSTARTGAME );

	// black out the entire screen
	surface()->DrawSetColor( Color( 0, 0, 0, 255 ) );
	surface()->DrawFilledRect( x, y, wide, tall );
#endif
}

void CFadeOutToEconUI::StartEconUI()
{
	if ( !m_bStarted )
	{
		// fires only once
		m_bStarted = true;
		engine->ExecuteClientCmd( "open_econui" );
		g_pInputSystem->ActivateSteamControllerActionSetForSlot( STEAM_CONTROLLER_HANDLE_ALL_CONTROLLERS, GAME_ACTION_SET_PUZZLEMAKER );
	}
}
