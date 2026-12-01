/*
 * Project:		ConCAD (fork of TinyCAD)
 * License:		Lesser GNU Public License 2.1 (LGPL)
 *				http://www.opensource.org/licenses/lgpl-license.html
 *
 * Consat Telematics Design System theme: application chrome (menu bar,
 * toolbars, panes, popup menus) and the default schematic colours.
 * Selectable with View -> Consat Theme; the classic TinyCAD look is the
 * alternative.  The choice is stored in the registry (default: Consat).
 */

#pragma once

//-------------------------------------------------------------------------
// Consat design-system palette (design system v1.5.0, colors_and_type.css)
namespace ConsatColor
{
	const COLORREF White      = RGB(0xFF, 0xFF, 0xFF);
	const COLORREF Black      = RGB(0x29, 0x29, 0x29);	// text only, never fills
	const COLORREF Ocean      = RGB(0x01, 0x69, 0x84);	// brand chrome, headers
	const COLORREF Turquoise  = RGB(0x94, 0xFF, 0xF7);	// accent, highlights
	const COLORREF Blue900    = RGB(0x09, 0x3C, 0x4C);	// Morkbla (dark blue)
	const COLORREF Blue500    = RGB(0x75, 0xB2, 0xC3);	// Mellanbla (mid blue)
	const COLORREF Blue300    = RGB(0xAB, 0xD5, 0xE0);	// Ljusbla (light blue)
	const COLORREF Blue100    = RGB(0xDE, 0xF1, 0xF5);	// Himmelsbla (sky blue)
	const COLORREF Brown      = RGB(0x64, 0x30, 0x1E);
	const COLORREF Gray050    = RGB(0xF6, 0xF7, 0xF8);
	const COLORREF Gray100    = RGB(0xEE, 0xEE, 0xEE);
	const COLORREF Gray200    = RGB(0xE1, 0xE3, 0xE5);
	const COLORREF Gray300    = RGB(0xC9, 0xCC, 0xD0);
	const COLORREF Gray400    = RGB(0xA7, 0xAB, 0xB1);
	const COLORREF Gray500    = RGB(0x7D, 0x81, 0x88);
	const COLORREF StatusOk        = RGB(0x1F, 0x8A, 0x4D);
	const COLORREF StatusError     = RGB(0xC0, 0x39, 0x2B);
	const COLORREF StatusAttention = RGB(0xE0, 0x7A, 0x1F);	// selection
}

//-------------------------------------------------------------------------
class CConsatTheme
{
public:
	/** True when the Consat theme is active (read once from the registry). */
	static bool IsConsat();

	/** Switch theme, store it in the registry and repaint the application. */
	static void SetConsat(bool bConsat);

	/** Install the visual manager for the current theme. */
	static void ApplyVisualManager();
};

//-------------------------------------------------------------------------
// The main menu bar.  An MFC menu bar (rather than the Windows one) so the
// visual manager can draw it.  Its menus are always built from the
// resources: a menu bar restored from the registry would hide menu items
// added by later builds.
class CConCadMenuBar : public CMFCMenuBar
{
public:
	virtual BOOL LoadState(LPCTSTR /*lpszProfileName*/ = NULL, int /*nIndex*/ = -1, UINT /*uiID*/ = (UINT)-1) { return TRUE; }
	virtual BOOL SaveState(LPCTSTR /*lpszProfileName*/ = NULL, int /*nIndex*/ = -1, UINT /*uiID*/ = (UINT)-1) { return TRUE; }
};

//-------------------------------------------------------------------------
// Flat Consat chrome on top of the Office XP visual manager: Ocean menu bar
// with white text and Turquoise hover, light-grey toolbars and panes,
// Himmelsbla (sky blue)/Ljusbla (light blue) hover and pressed states, Ocean pane captions.
class CConsatVisualManager : public CMFCVisualManagerOfficeXP
{
	DECLARE_DYNCREATE(CConsatVisualManager)

public:
	CConsatVisualManager();
	virtual ~CConsatVisualManager();

	virtual void OnUpdateSystemColors();

	virtual void OnFillBarBackground(CDC* pDC, CBasePane* pBar, CRect rectClient, CRect rectClip, BOOL bNCArea = FALSE);
	virtual void OnDrawBarGripper(CDC* pDC, CRect rectGripper, BOOL bHorz, CBasePane* pBar);
	virtual void OnFillButtonInterior(CDC* pDC, CMFCToolBarButton* pButton, CRect rect, CMFCVisualManager::AFX_BUTTON_STATE state);
	virtual void OnDrawButtonBorder(CDC* pDC, CMFCToolBarButton* pButton, CRect rect, CMFCVisualManager::AFX_BUTTON_STATE state);
	virtual COLORREF GetToolbarButtonTextColor(CMFCToolBarButton* pButton, CMFCVisualManager::AFX_BUTTON_STATE state);
	virtual void OnDrawMenuSystemButton(CDC* pDC, CRect rect, UINT uiSystemCommand, UINT nStyle, BOOL bHighlight);
	virtual COLORREF OnDrawPaneCaption(CDC* pDC, CDockablePane* pBar, BOOL bActive, CRect rectCaption, CRect rectButtons);
	virtual COLORREF OnFillMiniFrameCaption(CDC* pDC, CRect rectCaption, CPaneFrameWnd* pFrameWnd, BOOL bActive);

private:
	static bool IsOnMenuBar(CMFCToolBarButton* pButton);
};
