/*
 * Project:		TinyCAD program for schematic capture
 *				https://www.tinycad.net
 * Copyright:	� 1994-2019 Matt Pyne
 * License:		Lesser GNU Public License 2.1 (LGPL)
 *				http://www.opensource.org/licenses/lgpl-license.html
 */

#include "stdafx.h"
#include "startup.h"
#include "Log.h"
#include "ConCad.h"
#include "ConCadDoc.h"
#include "EditToolBar.h"
#include "DlgPositionBox.h"
#include "ConCadRegistry.h"
#include "MainFrm.h"
#include "NewTypes.h"
#include "AutoSave.h"
#include "ShortcutsDlg.h"
#include "ConsatTheme.h"
#include "ConCadView.h"
#include "GridLook.h"

#include <dde.h>

CEditToolbar g_EditToolBar;
/////////////////////////////////////////////////////////////////////////////
// CMainFrame
IMPLEMENT_DYNAMIC(CMainFrame, CMDIFrameWndEx)

BEGIN_MESSAGE_MAP(CMainFrame, CMDIFrameWndEx)
	//{{AFX_MSG_MAP(CMainFrame)
	ON_WM_CREATE()
	ON_WM_SIZE()
	ON_WM_MOVE()
	ON_WM_CLOSE()
	ON_WM_INITMENUPOPUP()
	ON_WM_TIMER()
	ON_COMMAND(ID_VIEW_ANNOTATIONTOOLBAR, OnViewAnnotationtoolbar)
	ON_COMMAND(ID_VIEW_ALIGNTOOLBAR, OnViewAligntoolbar)
	ON_UPDATE_COMMAND_UI(ID_VIEW_ALIGNTOOLBAR, OnUpdateViewAligntoolbar)
	ON_COMMAND(ID_VIEW_EDITTOOLBAR, OnViewEdittoolbar)
	ON_COMMAND(ID_VIEW_FILETOOLBAR, OnViewFiletoolbar)
	ON_COMMAND(ID_VIEW_GROUPTOOLBAR, OnViewGrouptoolbar)
	ON_UPDATE_COMMAND_UI(ID_VIEW_ANNOTATIONTOOLBAR, OnUpdateViewAnnotationtoolbar)
	ON_UPDATE_COMMAND_UI(ID_VIEW_EDITTOOLBAR, OnUpdateViewEdittoolbar)
	ON_UPDATE_COMMAND_UI(ID_VIEW_FILETOOLBAR, OnUpdateViewFiletoolbar)
	ON_UPDATE_COMMAND_UI(ID_VIEW_GROUPTOOLBAR, OnUpdateViewGrouptoolbar)
	ON_COMMAND(IDM_VIEWSHOWPOS, OnViewshowpos)
	ON_UPDATE_COMMAND_UI(IDM_VIEWSHOWPOS, OnUpdateViewshowpos)
	ON_COMMAND(ID_RESIZE, OnResize)
	ON_COMMAND(ID_OPTIONS_TOOLBARS_SYMBOL, OnOptionsToolbarsSymbol)
	ON_UPDATE_COMMAND_UI(ID_OPTIONS_TOOLBARS_SYMBOL, OnUpdateOptionsToolbarsSymbol)
	ON_COMMAND(IDM_VIEW_CONSATTHEME, OnViewConsatTheme)
	ON_UPDATE_COMMAND_UI(IDM_VIEW_CONSATTHEME, OnUpdateViewConsatTheme)
//	ON_MESSAGE(WM_DDE_EXECUTE, OnDDEExecute)
	ON_REGISTERED_MESSAGE(AFX_WM_RESETTOOLBAR, OnToolbarReset)
	ON_COMMAND(IDM_GRID2_TOGGLE, OnGrid2Toggle)
	ON_COMMAND(IDM_GRID2_SMALLER, OnGrid2Smaller)
	ON_COMMAND(IDM_GRID2_LARGER, OnGrid2Larger)
	ON_UPDATE_COMMAND_UI(IDM_GRID2_TOGGLE, OnUpdateGrid2Toggle)
	ON_UPDATE_COMMAND_UI(IDM_GRID2_SMALLER, OnUpdateGrid2Smaller)
	ON_UPDATE_COMMAND_UI(IDM_GRID2_LARGER, OnUpdateGrid2Larger)
	ON_UPDATE_COMMAND_UI(POSITIONBOX_GRID2SIZE, OnUpdateGrid2Size)
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

static UINT indicators[] =
{
	ID_SEPARATOR,           // status line indicator
	ID_INDICATOR_UPDATE,
};

/////////////////////////////////////////////////////////////////////////////
// CMainFrame construction/destruction

CMainFrame::CMainFrame()
{
	runAsConsoleApp = false;
	consoleAppRetCode = 0;
}

CMainFrame::~CMainFrame()
{
}

int CMainFrame::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if (CMDIFrameWndEx::OnCreate(lpCreateStruct) == -1) return -1;

	// The title bar shows the version with the build number:
	// "ConCAD 0.1.749 - [design.con]"
	m_strTitle = CString(_T("ConCAD ")) + CConCadApp::GetVersion();

	// Consat design-system chrome, or the classic VS2005 look (View -> Consat Theme)
	CConsatTheme::ApplyVisualManager();

	//const CRect r(10, 10, 10, 10);
	const CRect r(1, 1, 1, 1);

	const DWORD dwCtrlStyle = TBSTYLE_FLAT | TBSTYLE_TOOLTIPS | CBRS_SIZE_DYNAMIC;
	DWORD dwStyle = WS_CHILD | WS_VISIBLE | CBRS_GRIPPER | CBRS_HIDE_INPLACE | CBRS_TOOLTIPS | CBRS_FLYBY | CBRS_SIZE_DYNAMIC;

	// MFC menu bar, so the theme can draw it (Ocean bar in the Consat theme)
	CMFCMenuBar::SetRecentlyUsedMenus(FALSE);
	if (!m_wndMenuBar.Create(this))
	{
		TRACE0("Failed to create menu bar\n");
		return -1; // fail to create
	}
	m_wndMenuBar.SetPaneStyle(m_wndMenuBar.GetPaneStyle() | CBRS_SIZE_DYNAMIC | CBRS_TOOLTIPS | CBRS_FLYBY);
	CMFCPopupMenu::SetForceMenuFocus(FALSE);
	
	if (!m_wndGetFindBox.Create(_T("Find Symbol"), this, TRUE, MAKEINTRESOURCE(CDlgGetFindBox::IDD),
		WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | CBRS_LEFT | CBRS_FLOAT_MULTI, CDlgGetFindBox::IDD))
	{
		TRACE0("Failed to create symbol pane\n");
		return -1; // fail to create
	}


	CMFCToolBarInfo tbi1;
	if (!m_wndToolBar.CreateEx(this, dwCtrlStyle, dwStyle | CBRS_TOP, r, IDR_MAINFRAME) ||
		!m_wndToolBar.LoadToolBarEx(IDR_MAINFRAME, tbi1, TRUE))
	{
		TRACE0("Failed to create toolbar\n");
		return -1; // fail to create
	}
	//CSize szImage, szButton;
	//szImage = m_wndToolBar.GetImageSize();
	//szButton.cx = szImage.cx + 6;
	//szButton.cy = szImage.cy + 6;
	//m_wndToolBar.SetMenuSizes(szButton, szImage);  // button size must be at least 6 bigger than image size

	//m_wndToolBar.AttachToolbarImages(16, IDR_MAINFRAME, 0, 0);

	CMFCToolBarInfo tbi2;
	if (!m_wndToolBarDraw.CreateEx(this, dwCtrlStyle, dwStyle | CBRS_TOP, r, IDR_DRAWING) ||
		!m_wndToolBarDraw.LoadToolBarEx(IDR_DRAWING, tbi2, TRUE))
	{
		TRACE0("Failed to create toolbar for drawing\n");
		return -1; // fail to create
	}
	//szImage = m_wndToolBarDraw.GetImageSize();
	//szButton.cx = szImage.cx + 6;
	//szButton.cy = szImage.cy + 6;
	//m_wndToolBarDraw.SetMenuSizes(szButton, szImage);  // button size must be at least 6 bigger than image size

	CMFCToolBarInfo tbi4;
	if (!m_wndToolBarDrawGroup.CreateEx(this, dwCtrlStyle, dwStyle | CBRS_TOP, r, IDR_DRAWGROUP) ||
		!m_wndToolBarDrawGroup.LoadToolBarEx(IDR_DRAWGROUP, tbi4, TRUE))
	{
		TRACE0("Failed to create toolbar for group operations\n");
		return -1; // fail to create
	}

	CMFCToolBarInfo tbi5;

	if (!m_wndToolBarAnnotate.CreateEx(this, dwCtrlStyle, dwStyle | CBRS_TOP, r, IDR_ANNOTATE) ||
		!m_wndToolBarAnnotate.LoadToolBarEx(IDR_ANNOTATE, tbi5, TRUE))
	{
		TRACE0("Failed to create toolbar for annotations\n");
		return -1; // fail to create
	}

	CMFCToolBarInfo tbi7;
	if (!m_wndToolBarAlign.CreateEx(this, dwCtrlStyle, dwStyle | CBRS_TOP, r, IDR_ALIGN) ||
		!m_wndToolBarAlign.LoadToolBarEx(IDR_ALIGN, tbi7, TRUE))
	{
		TRACE0("Failed to create toolbar for align\n");
		return -1; // fail to create
	}
	m_wndToolBarAlign.SetWindowText(_T("Align"));

	CMFCToolBarInfo tbi6;
	if (!m_wndPositionBox.CreateEx(this, dwCtrlStyle, dwStyle | CBRS_TOP, r, IDR_POSITION) ||
		!m_wndPositionBox.LoadToolBarEx(IDR_POSITION, tbi6, TRUE))
	{
		TRACE0("Failed to create toolbar for position\n");
		return -1; // fail to create
	}

	if (!m_wndStatusBar.Create(this) ||
		!m_wndStatusBar.SetIndicators(indicators, sizeof (indicators) / sizeof(UINT)))
	{
		TRACE0("Failed to create status bar\n");
		return -1; // fail to create
	}

	EnableDocking(CBRS_ALIGN_ANY);
	EnableAutoHidePanes(CBRS_ALIGN_ANY);

	m_wndMenuBar.EnableDocking(CBRS_ALIGN_ANY);
	m_wndToolBar.EnableDocking(CBRS_ALIGN_ANY);
	m_wndToolBarDraw.EnableDocking(CBRS_ALIGN_ANY);
	m_wndToolBarAnnotate.EnableDocking(CBRS_ALIGN_ANY);
	m_wndToolBarDrawGroup.EnableDocking(CBRS_ALIGN_ANY);
	m_wndToolBarAlign.EnableDocking(CBRS_ALIGN_ANY);
	m_wndPositionBox.EnableDocking(CBRS_ALIGN_ANY);
	//m_wndPositionBox.EnableDocking(CBRS_ALIGN_TOP | CBRS_ALIGN_BOTTOM);
	m_wndGetFindBox.EnableDocking(CBRS_ALIGN_LEFT | CBRS_ALIGN_RIGHT);
	
	// This will show the toolbars in the proper order
	DockPane(&m_wndMenuBar);
	DockPane(&m_wndPositionBox);
	DockPaneLeftOf(&m_wndToolBarAlign, &m_wndPositionBox);
	DockPaneLeftOf(&m_wndToolBarDrawGroup, &m_wndToolBarAlign);
	DockPaneLeftOf(&m_wndToolBarAnnotate, &m_wndToolBarDrawGroup);
	DockPaneLeftOf(&m_wndToolBarDraw, &m_wndToolBarAnnotate);
	DockPaneLeftOf(&m_wndToolBar, &m_wndToolBarDraw);

	DockPane(&m_wndGetFindBox);

//	EnableToolTips(TRUE);


	//LoadBarState(_T("Settings"));

	g_EditToolBar.Create(this);
	GetWindowRect(m_oldRect);

	//RecalcLayout();

	//UpdateWindow();

	new CDlgStartUpWindow(this);
	return 0;
}

BOOL CMainFrame::OnCommand(WPARAM wParam, LPARAM lParam)
{
	// 0 = menu or toolbar, 1 = shortcut; other codes are control notifications
	if (HIWORD(wParam) <= 1)
	{
		CLog::Command(LOWORD(wParam));
	}
	return CMDIFrameWndEx::OnCommand(wParam, lParam);
}

void CMainFrame::ResetAllSymbols()
{
	m_wndGetFindBox.ResetAllSymbols();
}

/////////////////////////////////////////////////////////////////////////////
// CMainFrame diagnostics

#ifdef _DEBUG
void CMainFrame::AssertValid() const
{
	CMDIFrameWndEx::AssertValid();
}

void CMainFrame::Dump(CDumpContext& dc) const
{
	CMDIFrameWndEx::Dump(dc);
}

#endif //_DEBUG
/////////////////////////////////////////////////////////////////////////////
// CMainFrame message handlers


void CMainFrame::OnSize(UINT nType, int cx, int cy)
{
	CMDIFrameWndEx::OnSize(nType, cx, cy);

	if (nType != SIZE_MINIMIZED)
	{
		CRect newRect;
		GetWindowRect(newRect);

		if (g_EditToolBar)
		{
			CRect currentRect;
			g_EditToolBar.GetWindowRect(currentRect);
			currentRect -= CPoint(m_oldRect.right - newRect.right, m_oldRect.top - newRect.top);
			g_EditToolBar.MoveWindow(currentRect);
		}

		m_oldRect = newRect;

		CConCadRegistry::SetMaximize(IsZoomed() != 0);

		RecalcLayout();
	}
}

void CMainFrame::OnMove(int x, int y)
{
	CMDIFrameWndEx::OnMove(x, y);

	CRect newRect;
	GetWindowRect(newRect);

	CPoint deltaright(m_oldRect.right - newRect.right, m_oldRect.top - newRect.top);

	// Move tool window.  WM_MOVE can arrive while the frame is still being
	// created (the MFC menu bar removes the Windows menu), before the tool
	// window exists.
	CRect currentRect;
	if (g_EditToolBar.GetSafeHwnd() != NULL)
	{
		g_EditToolBar.GetWindowRect(currentRect);
		currentRect -= deltaright;
		g_EditToolBar.MoveWindow(currentRect);
	}

	// Make sure we are not minimizing or restoring
	CPoint deltaleft(m_oldRect.left - newRect.left, m_oldRect.top - newRect.top);
	if (abs(deltaleft.x) + abs(deltaleft.y) < 50000)
	{
		// Move floating symbols window too
		if (m_wndGetFindBox.GetSafeHwnd() != NULL && m_wndGetFindBox.IsVisible() && m_wndGetFindBox.IsFloating())
		{
			m_wndGetFindBox.GetParent()->GetWindowRect(currentRect);
			currentRect -= deltaleft;
			m_wndGetFindBox.GetParent()->MoveWindow(currentRect);
		}
	}
	m_oldRect = newRect;

}

void CMainFrame::OnClose()
{
	SaveBarState(_T("Settings"));

	CMDIFrameWndEx::OnClose();
}

void CMainFrame::OnViewAnnotationtoolbar()
{
	ShowPane(&m_wndToolBarAnnotate, !(m_wndToolBarAnnotate.IsVisible()), FALSE, TRUE);
	RecalcLayout();
}

void CMainFrame::OnViewAligntoolbar()
{
	ShowPane(&m_wndToolBarAlign, !(m_wndToolBarAlign.IsVisible()), FALSE, TRUE);
	RecalcLayout();
}

void CMainFrame::OnUpdateViewAligntoolbar(CCmdUI* pCmdUI)
{
	pCmdUI->SetCheck(m_wndToolBarAlign.IsWindowVisible());
}

void CMainFrame::OnUpdateViewAnnotationtoolbar(CCmdUI* pCmdUI)
{
	pCmdUI->SetCheck(m_wndToolBarAnnotate.IsWindowVisible());
}

void CMainFrame::OnViewEdittoolbar()
{
	ShowPane(&m_wndToolBarDraw, !(m_wndToolBarDraw.IsVisible()), FALSE, TRUE);
	RecalcLayout();
}

void CMainFrame::OnUpdateViewEdittoolbar(CCmdUI* pCmdUI)
{
	pCmdUI->SetCheck(m_wndToolBarDraw.IsWindowVisible());
}

void CMainFrame::OnViewFiletoolbar()
{
	ShowPane(&m_wndToolBar, !(m_wndToolBar.IsVisible()), FALSE, TRUE);
	RecalcLayout();
}

void CMainFrame::OnUpdateViewFiletoolbar(CCmdUI* pCmdUI)
{
	pCmdUI->SetCheck(m_wndToolBar.IsWindowVisible());
}

void CMainFrame::OnViewGrouptoolbar()
{
	ShowPane(&m_wndToolBarDrawGroup, !(m_wndToolBarDrawGroup.IsVisible()), FALSE, TRUE);
	RecalcLayout();
}

void CMainFrame::OnUpdateViewGrouptoolbar(CCmdUI* pCmdUI)
{
	pCmdUI->SetCheck(m_wndToolBarDrawGroup.IsWindowVisible());
}

void CMainFrame::OnViewshowpos()
{
	ShowPane(&m_wndPositionBox, !(m_wndPositionBox.IsVisible()), FALSE, TRUE);
	RecalcLayout();
}

void CMainFrame::OnUpdateViewshowpos(CCmdUI* pCmdUI)
{
	pCmdUI->SetCheck(m_wndPositionBox.IsWindowVisible());
}

void CMainFrame::OnResize()
{
	RecalcLayout();
}

void CMainFrame::OnOptionsToolbarsSymbol()
{
	ShowPane(&m_wndGetFindBox, !(m_wndGetFindBox.IsVisible()), FALSE, TRUE);
	RecalcLayout();
}

void CMainFrame::OnUpdateOptionsToolbarsSymbol(CCmdUI* pCmdUI)
{
	pCmdUI->SetCheck(m_wndGetFindBox.IsWindowVisible());
}

//-------------------------------------------------------------------------
//-- View -> Consat Theme: toggle the Consat design-system look
void CMainFrame::OnViewConsatTheme()
{
	CConsatTheme::SetConsat(!CConsatTheme::IsConsat());
}

void CMainFrame::OnUpdateViewConsatTheme(CCmdUI* pCmdUI)
{
	pCmdUI->SetCheck(CConsatTheme::IsConsat());
}


//-------------------------------------------------------------------------
//--
void CMainFrame::OnTimer(UINT t)
{
	// Stop the timer during the save
	CAutoSave::Stop();

	// Perform the save
	CConCadApp::SaveAll();

	// Restart the timer...
	CAutoSave::Start();
}
//-------------------------------------------------------------------------
void CMainFrame::setPositionText(const CString sPos)
{
	m_wndPositionBox.SetPosition(sPos);
}
//-------------------------------------------------------------------------
void CMainFrame::setGridSize(double grid, int units)
{
	m_wndPositionBox.SetGridSize(grid, units);
}

// While a modal dialog is open (this window is disabled) its keys must not
// go through our accelerators: MFC offers them to the main window, and
// TranslateAccelerator swallows Ctrl+C / Ctrl+X / Ctrl+V etc. for a
// disabled window without sending the command - the dialog's text boxes
// would never get them.
BOOL CMainFrame::PreTranslateMessage(MSG* pMsg)
{
	if (pMsg->message >= WM_KEYFIRST && pMsg->message <= WM_KEYLAST && !IsWindowEnabled()
		&& pMsg->hwnd != m_hWnd && !::IsChild(m_hWnd, pMsg->hwnd))
	{
		return FALSE;
	}
	return CMDIFrameWndEx::PreTranslateMessage(pMsg);
}

// The second grid's sizes (mm) for the - / + buttons
double CMainFrame::NextGrid2Step(bool larger)
{
	static const double steps[] = { 0.01, 0.05, 0.1, 0.5, 1, 2, 3, 4, 5, 6, 7, 8 }; // as the snap grid's
	const int count = sizeof(steps) / sizeof(steps[0]);
	const double spacing = CGridLook::Get().spacing2;
	const double eps = 1e-6;
	if (larger)
	{
		for (int i = 0; i < count; i++)
		{
			if (steps[i] > spacing + eps)
			{
				return steps[i];
			}
		}
	}
	else
	{
		for (int i = count - 1; i >= 0; i--)
		{
			if (steps[i] < spacing - eps)
			{
				return steps[i];
			}
		}
	}
	return 0;
}

void CMainFrame::Grid2Changed()
{
	CGridLook::Get().Save();
	RedrawWindow(NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN); // every open drawing
}

void CMainFrame::OnGrid2Toggle()
{
	CGridLook::Get().show2 = !CGridLook::Get().show2;
	Grid2Changed();
}

void CMainFrame::OnGrid2Smaller()
{
	const double step = NextGrid2Step(false);
	if (step > 0)
	{
		CGridLook::Get().spacing2 = step;
		CGridLook::Get().show2 = true; // changing its size shows it
		Grid2Changed();
	}
}

void CMainFrame::OnGrid2Larger()
{
	const double step = NextGrid2Step(true);
	if (step > 0)
	{
		CGridLook::Get().spacing2 = step;
		CGridLook::Get().show2 = true;
		Grid2Changed();
	}
}

void CMainFrame::OnUpdateGrid2Toggle(CCmdUI* pCmdUI)
{
	pCmdUI->SetCheck(CGridLook::Get().show2 ? 1 : 0);
}

void CMainFrame::OnUpdateGrid2Smaller(CCmdUI* pCmdUI)
{
	pCmdUI->Enable(NextGrid2Step(false) > 0);
}

void CMainFrame::OnUpdateGrid2Larger(CCmdUI* pCmdUI)
{
	pCmdUI->Enable(NextGrid2Step(true) > 0);
}

void CMainFrame::OnUpdateGrid2Size(CCmdUI* pCmdUI)
{
	m_wndPositionBox.SetGrid2Size(CGridLook::Get().spacing2);
	pCmdUI->Enable(FALSE);
}

void CMainFrame::UpdateToolWindow()
{
	if (runAsConsoleApp || g_EditToolBar.GetSafeHwnd() == NULL)
	{
		return;
	}
	CMDIChildWnd* pChild = MDIGetActive();
	CView* pView = pChild != NULL ? pChild->GetActiveView() : NULL;
	const bool show = pChild == NULL || (pView != NULL && pView->IsKindOf(RUNTIME_CLASS(CConCadView)));
	if (show != (g_EditToolBar.IsWindowVisible() != FALSE))
	{
		g_EditToolBar.ShowWindow(show ? SW_SHOWNA : SW_HIDE);
	}
}
//-------------------------------------------------------------------------
CLibraryStoreSymbol* CMainFrame::GetSelectSymbol()
{
	m_wndGetFindBox.AddToMRU();

	return m_wndGetFindBox.GetSelectSymbol();
}
//-------------------------------------------------------------------------

// COPIED OUT OF WINFRM.CPP DUE TO BUG IN MFC 7.1!
// always ACK the execute command - even if we do nothing
//LRESULT CMainFrame::OnDDEExecute(WPARAM wParam, LPARAM lParam)
//{
//	// unpack the DDE message
//	UINT_PTR unused;
//	HGLOBAL hData;
//	//IA64: Assume DDE LPARAMs are still 32-bit
//	VERIFY(UnpackDDElParam(WM_DDE_EXECUTE, lParam, &unused, (UINT_PTR*)&hData));
//
//	// get the command string
//	TCHAR szCommand[_MAX_PATH * 2];
//	LPCTSTR lpsz = (LPCTSTR) GlobalLock(hData);
//	int commandLength = lstrlen(lpsz);
//	lstrcpyn(szCommand, lpsz, sizeof (szCommand) / sizeof(TCHAR));
//	if (commandLength >= sizeof (szCommand))
//	{
//		// The command would be truncated. This could be a security problem
//		TRACE0("Warning: Command was ignored because it was too long.\n");
//		return 0;
//	}
//	GlobalUnlock(hData);
//
//	// acknowledge now - before attempting to execute
//	::PostMessage((HWND) wParam, WM_DDE_ACK, (WPARAM) m_hWnd,
//	//IA64: Assume DDE LPARAMs are still 32-bit
//	ReuseDDElParam(lParam, WM_DDE_EXECUTE, WM_DDE_ACK, (UINT) 0x8000, (UINT_PTR) hData));
//
//	// don't execute the command when the window is disabled
//	if (!IsWindowEnabled())
//	{
//		TRACE(traceAppMsg, 0, _T("Warning: DDE command '%s' ignored because window is disabled.\n"), szCommand);
//		return 0;
//	}
//
//	// execute the command
//	if (!AfxGetApp()->OnDDECommand(szCommand)) TRACE(traceAppMsg, 0, _T("Error: failed to execute DDE command '%s'.\n"), szCommand);
//
//	return 0L;
//}

LRESULT CMainFrame::OnToolbarReset(WPARAM wp, LPARAM)
{
	UINT uiToolBarId = (UINT)wp;

	switch (uiToolBarId)
	{
		case IDR_POSITION:
		{
			// Create label on toolbar
			CToolbarLabel position(POSITIONBOX_POS, 120);
			position.m_strText = "";
			m_wndPositionBox.ReplaceButton(POSITIONBOX_POS, position);

			// grid POSITIONBOX_GRIDSIZE
			CMFCToolBarEditBoxButton gridSize(POSITIONBOX_GRIDSIZE, GetCmdMgr()->GetCmdImage(POSITIONBOX_GRIDSIZE, FALSE), 128UL, 40);
			gridSize.m_strText = "";
			m_wndPositionBox.ReplaceButton(POSITIONBOX_GRIDSIZE, gridSize);

			// units POSITIONBOX_GRIDUNITS
			CToolbarLabel units(POSITIONBOX_GRIDUNITS, 30);
			units.m_strText = "";
			m_wndPositionBox.ReplaceButton(POSITIONBOX_GRIDUNITS, units);

			// the second grid's spacing and unit
			CMFCToolBarEditBoxButton grid2Size(POSITIONBOX_GRID2SIZE, GetCmdMgr()->GetCmdImage(POSITIONBOX_GRID2SIZE, FALSE), 128UL, 40);
			grid2Size.m_strText = "";
			m_wndPositionBox.ReplaceButton(POSITIONBOX_GRID2SIZE, grid2Size);
			CToolbarLabel units2(POSITIONBOX_GRID2UNITS, 30);
			units2.m_strText = "mm";
			m_wndPositionBox.ReplaceButton(POSITIONBOX_GRID2UNITS, units2);

			break;
		}
	}

	return 0;
}
// Show the current keyboard shortcuts (Options > Keyboard Shortcuts) in the
// menus instead of the ones written in the menu resources
void CMainFrame::OnInitMenuPopup(CMenu* pPopupMenu, UINT nIndex, BOOL bSysMenu)
{
	CMDIFrameWndEx::OnInitMenuPopup(pPopupMenu, nIndex, bSysMenu);
	if (bSysMenu || pPopupMenu == NULL)
	{
		return;
	}

	for (int i = 0; i < (int)pPopupMenu->GetMenuItemCount(); i++)
	{
		const UINT id = pPopupMenu->GetMenuItemID(i);
		if (id == 0 || id == (UINT)-1 || id >= 0xF000)
		{
			continue;
		}

		CString text;
		pPopupMenu->GetMenuString(i, text, MF_BYPOSITION);
		const int tab = text.Find(_T('\t'));
		CString label = tab >= 0 ? text.Left(tab) : text;
		CString keys = CShortcutsDlg::GetShortcutText(m_hAccelTable, id);
		if (keys.IsEmpty() && (id == IDM_MODULE_EDIT || id == IDM_MODULE_FINISHEDIT) && tab >= 0)
		{
			keys = text.Mid(tab + 1); // "Double-click" / "Esc" hints, not shortcuts
		}
		CString wanted = keys.IsEmpty() ? label : label + _T("\t") + keys;
		if (wanted != text)
		{
			MENUITEMINFO mii = { sizeof(MENUITEMINFO) };
			mii.fMask = MIIM_STRING;
			mii.dwTypeData = (LPTSTR)(LPCTSTR)wanted;
			::SetMenuItemInfo(pPopupMenu->GetSafeHmenu(), i, TRUE, &mii);
		}
	}
}
