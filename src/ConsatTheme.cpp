/*
 * Project:		ConCAD (fork of TinyCAD)
 * License:		Lesser GNU Public License 2.1 (LGPL)
 *				http://www.opensource.org/licenses/lgpl-license.html
 */

#include "stdafx.h"
#include "ConsatTheme.h"
#include "ConCadRegistry.h"
#include "colour.h"
#include "Log.h"

using namespace ConsatColor;

//=========================================================================
//== Theme selection                                                     ==
//=========================================================================

static int s_nConsat = -1;	// -1 = not read from the registry yet

bool CConsatTheme::IsConsat()
{
	if (s_nConsat < 0)
	{
		s_nConsat = CConCadRegistry::GetConsatTheme() ? 1 : 0;
	}
	return s_nConsat != 0;
}

void CConsatTheme::ApplyVisualManager()
{
	if (IsConsat())
	{
		CMFCVisualManager::SetDefaultManager(RUNTIME_CLASS(CConsatVisualManager));
	}
	else
	{
		CMFCVisualManager::SetDefaultManager(RUNTIME_CLASS(CMFCVisualManagerVS2005));
	}
}

void CConsatTheme::SetConsat(bool bConsat)
{
	if (bConsat == IsConsat())
	{
		return;
	}
	s_nConsat = bConsat ? 1 : 0;
	CConCadRegistry::SetConsatTheme(bConsat);
	CLog::Write(bConsat ? _T("Theme: Consat") : _T("Theme: Classic"));

	ApplyVisualManager();

	CWnd* pMain = AfxGetMainWnd();
	if (pMain != NULL && pMain->GetSafeHwnd() != NULL)
	{
		pMain->RedrawWindow(NULL, NULL,
			RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN | RDW_UPDATENOW);
	}
}

//=========================================================================
//== Runtime canvas colours that are not stored in designs (colour.h)    ==
//=========================================================================

COLORREF ThemeSelectColour()
{
	return CConsatTheme::IsConsat() ? StatusAttention : RGB(255, 127, 127);
}

COLORREF ThemeNetHighlightColour()
{
	return CConsatTheme::IsConsat() ? Turquoise : RGB(255, 214, 90);
}

COLORREF ThemeOffPageColour()
{
	return CConsatTheme::IsConsat() ? Gray300 : RGB(192, 192, 192);
}

//=========================================================================
//== CConsatVisualManager                                                ==
//=========================================================================

IMPLEMENT_DYNCREATE(CConsatVisualManager, CMFCVisualManagerOfficeXP)

CConsatVisualManager::CConsatVisualManager()
{
}

CConsatVisualManager::~CConsatVisualManager()
{
}

static void ResetBrush(CBrush& br, COLORREF clr)
{
	br.DeleteObject();
	br.CreateSolidBrush(clr);
}

void CConsatVisualManager::OnUpdateSystemColors()
{
	CMFCVisualManagerOfficeXP::OnUpdateSystemColors();

	// Keep the system colours in high-contrast mode (accessibility).
	if (GetGlobalData()->IsHighContrastMode() || GetGlobalData()->m_nBitsPerPixel <= 8)
	{
		return;
	}

	m_clrBarBkgnd = Gray050;
	m_clrMenuLight = White;
	m_clrMenuRarelyUsed = Gray100;
	m_clrInactiveTabText = Gray500;
	m_clrHighlight = Blue100;
	m_clrHighlightDn = Blue300;
	m_clrHighlightChecked = Blue100;
	m_clrPressedButtonBorder = Ocean;
	m_clrGripper = Gray400;
	m_clrSeparator = Gray300;
	m_clrPaneBorder = Gray300;
	m_clrMenuBorder = Gray300;
	m_clrMenuItemBorder = Blue500;

	ResetBrush(m_brBarBkgnd, m_clrBarBkgnd);
	ResetBrush(m_brMenuLight, m_clrMenuLight);
	ResetBrush(m_brMenuRarelyUsed, m_clrMenuRarelyUsed);
	ResetBrush(m_brHighlight, m_clrHighlight);
	ResetBrush(m_brHighlightDn, m_clrHighlightDn);
	ResetBrush(m_brHighlightChecked, m_clrHighlightChecked);
	ResetBrush(m_brTabBack, Gray100);
	ResetBrush(m_brFloatToolBarBorder, Gray400);

	m_penSeparator.DeleteObject();
	m_penSeparator.CreatePen(PS_SOLID, 1, m_clrSeparator);
	m_penMenuItemBorder.DeleteObject();
	m_penMenuItemBorder.CreatePen(PS_SOLID, 1, m_clrMenuItemBorder);
}

bool CConsatVisualManager::IsOnMenuBar(CMFCToolBarButton* pButton)
{
	if (pButton == NULL)
	{
		return false;
	}
	CWnd* pParent = pButton->GetParentWnd();
	return pParent != NULL && pParent->IsKindOf(RUNTIME_CLASS(CMFCMenuBar));
}

void CConsatVisualManager::OnFillBarBackground(CDC* pDC, CBasePane* pBar, CRect rectClient, CRect rectClip, BOOL bNCArea)
{
	if (!GetGlobalData()->IsHighContrastMode() && pBar != NULL && pBar->IsKindOf(RUNTIME_CLASS(CMFCMenuBar)))
	{
		pDC->FillSolidRect(rectClip.IsRectEmpty() ? rectClient : rectClip, Ocean);
		return;
	}
	CMFCVisualManagerOfficeXP::OnFillBarBackground(pDC, pBar, rectClient, rectClip, bNCArea);
}

void CConsatVisualManager::OnDrawBarGripper(CDC* pDC, CRect rectGripper, BOOL bHorz, CBasePane* pBar)
{
	// The dotted gripper does not read on the Ocean menu bar; the area still drags.
	if (!GetGlobalData()->IsHighContrastMode() && pBar != NULL && pBar->IsKindOf(RUNTIME_CLASS(CMFCMenuBar)))
	{
		return;
	}
	CMFCVisualManagerOfficeXP::OnDrawBarGripper(pDC, rectGripper, bHorz, pBar);
}

void CConsatVisualManager::OnFillButtonInterior(CDC* pDC, CMFCToolBarButton* pButton, CRect rect, CMFCVisualManager::AFX_BUTTON_STATE state)
{
	if (!GetGlobalData()->IsHighContrastMode() && IsOnMenuBar(pButton))
	{
		CMFCToolBarMenuButton* pMenuButton = DYNAMIC_DOWNCAST(CMFCToolBarMenuButton, pButton);
		const bool bDropped = pMenuButton != NULL && pMenuButton->IsDroppedDown();
		if (bDropped)
		{
			pDC->FillSolidRect(rect, Blue900);
		}
		else if (state == ButtonsIsHighlighted || state == ButtonsIsPressed)
		{
			pDC->FillSolidRect(rect, Turquoise);
		}
		return;
	}
	CMFCVisualManagerOfficeXP::OnFillButtonInterior(pDC, pButton, rect, state);
}

void CConsatVisualManager::OnDrawButtonBorder(CDC* pDC, CMFCToolBarButton* pButton, CRect rect, CMFCVisualManager::AFX_BUTTON_STATE state)
{
	if (!GetGlobalData()->IsHighContrastMode() && IsOnMenuBar(pButton))
	{
		return;	// flat menu bar: fill only, no border
	}
	CMFCVisualManagerOfficeXP::OnDrawButtonBorder(pDC, pButton, rect, state);
}

COLORREF CConsatVisualManager::GetToolbarButtonTextColor(CMFCToolBarButton* pButton, CMFCVisualManager::AFX_BUTTON_STATE state)
{
	if (!GetGlobalData()->IsHighContrastMode() && IsOnMenuBar(pButton))
	{
		CMFCToolBarMenuButton* pMenuButton = DYNAMIC_DOWNCAST(CMFCToolBarMenuButton, pButton);
		const bool bDropped = pMenuButton != NULL && pMenuButton->IsDroppedDown();
		if (pButton->m_nStyle & TBBS_DISABLED)
		{
			return Blue300;
		}
		if (!bDropped && (state == ButtonsIsHighlighted || state == ButtonsIsPressed))
		{
			return Blue900;
		}
		return White;
	}
	return CMFCVisualManagerOfficeXP::GetToolbarButtonTextColor(pButton, state);
}

void CConsatVisualManager::OnDrawMenuSystemButton(CDC* pDC, CRect rect, UINT uiSystemCommand, UINT nStyle, BOOL bHighlight)
{
	// Minimize / restore / close of a maximized MDI child sit on the Ocean menu bar.
	CMenuImages::IMAGES_IDS id;
	switch (uiSystemCommand)
	{
		case SC_CLOSE:    id = CMenuImages::IdClose;    break;
		case SC_MINIMIZE: id = CMenuImages::IdMinimize; break;
		case SC_RESTORE:  id = CMenuImages::IdRestore;  break;
		default:
			CMFCVisualManagerOfficeXP::OnDrawMenuSystemButton(pDC, rect, uiSystemCommand, nStyle, bHighlight);
			return;
	}
	if (GetGlobalData()->IsHighContrastMode())
	{
		CMFCVisualManagerOfficeXP::OnDrawMenuSystemButton(pDC, rect, uiSystemCommand, nStyle, bHighlight);
		return;
	}

	const BOOL bDisabled = (nStyle & TBBS_DISABLED) != 0;
	const BOOL bPressed = (nStyle & TBBS_PRESSED) != 0;
	const BOOL bHot = !bDisabled && (bHighlight || bPressed);
	if (bHot)
	{
		pDC->FillSolidRect(rect, bPressed ? Blue300 : Turquoise);
	}
	CMenuImages::Draw(pDC, id, rect,
		bDisabled ? CMenuImages::ImageGray : (bHot ? CMenuImages::ImageBlack : CMenuImages::ImageWhite));
}

COLORREF CConsatVisualManager::OnDrawPaneCaption(CDC* pDC, CDockablePane* pBar, BOOL bActive, CRect rectCaption, CRect rectButtons)
{
	if (GetGlobalData()->IsHighContrastMode())
	{
		return CMFCVisualManagerOfficeXP::OnDrawPaneCaption(pDC, pBar, bActive, rectCaption, rectButtons);
	}
	pDC->FillSolidRect(rectCaption, bActive ? Blue100 : Gray100);
	return Blue900;
}

COLORREF CConsatVisualManager::OnFillMiniFrameCaption(CDC* pDC, CRect rectCaption, CPaneFrameWnd* pFrameWnd, BOOL bActive)
{
	if (GetGlobalData()->IsHighContrastMode())
	{
		return CMFCVisualManagerOfficeXP::OnFillMiniFrameCaption(pDC, rectCaption, pFrameWnd, bActive);
	}
	pDC->FillSolidRect(rectCaption, Blue100);
	return Blue900;
}
