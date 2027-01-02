//========= Copyright (c) 1996-2008, Valve Corporation, All rights reserved. ============//
//
// Purpose: 
//
//=====================================================================================//

#ifndef __VFADEOUTTOECONUI_H__
#define __VFADEOUTTOECONUI_H__

#include "basemodui.h"

class ImagePanel;

namespace BaseModUI {

class CFadeOutToEconUI : public CBaseModFrame, public IBaseModFrameListener
{
	DECLARE_CLASS_SIMPLE( CFadeOutToEconUI, CBaseModFrame );

public:
	CFadeOutToEconUI( vgui::Panel *pParent, const char *pPanelName );
	~CFadeOutToEconUI();

protected:
	virtual void OnKeyCodePressed( vgui::KeyCode code );
	virtual void Activate();
	virtual void RunFrame();
	virtual void PaintBackground();
#if defined( NO_STEAM )
	virtual void ApplySchemeSettings( vgui::IScheme *pScheme );
	virtual void Paint();
	virtual void OnMousePressed( vgui::MouseCode code );
	virtual void OnCursorMoved( int x, int y );
#endif

private:
	void		StartEconUI();
	void		UpdateFooter();

	bool		m_bStarted;
	int			m_nFrames;
#if defined( NO_STEAM )
	int			m_nActiveTab;
	int			m_nPage;
	int			m_nHoverTile;
	int			m_nHoverTab;
	bool		m_bHoverBack;
	bool		m_bHoverPrev;
	bool		m_bHoverNext;
	vgui::HFont	m_hTitleFont;
	vgui::HFont	m_hTabFont;
	vgui::HFont	m_hItemFont;
#endif
};

};

#endif
