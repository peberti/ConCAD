/*
 TinyCAD program for schematic capture
 Copyright 1994/1995/2002 Matt Pyne.

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU Lesser General Public
 License as published by the Free Software Foundation; either
 version 2.1 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 Lesser General Public License for more details.

 You should have received a copy of the GNU Lesser General Public
 License along with this library; if not, write to the Free Software
 Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 */

#if !defined(AFX_MAINFRM_H__1892E75F_763C_4067_80A1_B007DD788EA9__INCLUDED_)
#define AFX_MAINFRM_H__1892E75F_763C_4067_80A1_B007DD788EA9__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000
#include "ConCadDoc.h"
#include "object.h"
#include "diag.h"
#include "DlgPositionBox.h"
#include "DlgGetFindBox.h"
#include "ConsatTheme.h"
#include "FolderFrame.h"


class CMainFrame: public CMDIFrameWndEx
{
	DECLARE_DYNAMIC( CMainFrame)
public:
	CMainFrame();

	// Attributes
public:

	// Operations
public:

	// Overrides
	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CMainFrame)
protected:
	//}}AFX_VIRTUAL
	// Menu, toolbar and shortcut commands: written to the log
	virtual BOOL OnCommand(WPARAM wParam, LPARAM lParam);
	virtual BOOL PreTranslateMessage(MSG* pMsg);

	// Implementation
public:
	virtual ~CMainFrame();
#ifdef _DEBUG
	virtual void AssertValid() const;
	virtual void Dump(CDumpContext& dc) const;
#endif

protected:
	// control bar embedded members
	CMFCStatusBar m_wndStatusBar;
	CConCadMenuBar m_wndMenuBar;
	CMFCToolBar m_wndToolBar;
	CMFCToolBar m_wndToolBarDraw;
	CMFCToolBar m_wndToolBarDrawGroup;
	CMFCToolBar m_wndToolBarAnnotate;
	CMFCToolBar m_wndToolBarAlign;
	CDlgPositionBox m_wndPositionBox;
	CDlgGetFindBox m_wndGetFindBox;

	CRect m_oldRect;

public:
	void setPositionText(const CString sPos);
	void setGridSize(double grid, int units);
	// Tool Options: shown only while a drawing (or nothing) is active, not
	// in a library window or a text view (called at idle)
	void UpdateToolWindow();
	CLibraryStoreSymbol* GetSelectSymbol();
	void ResetAllSymbols();
//	virtual LRESULT OnDDEExecute(WPARAM wParam, LPARAM lParam);
	BOOL runAsConsoleApp;	//True if running without visible windows in order to process a command line argument from a build script or command prompt
	int consoleAppRetCode;	//Only used if running as a console app

	// Generated message map functions
protected:
	//{{AFX_MSG(CMainFrame)
	afx_msg int OnCreate(LPCREATESTRUCT lpCreateStruct);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnMove(int x, int y);
	afx_msg void OnClose();
	afx_msg void OnInitMenuPopup(CMenu* pPopupMenu, UINT nIndex, BOOL bSysMenu);
	afx_msg void OnViewAnnotationtoolbar();
	afx_msg void OnViewAligntoolbar();
	afx_msg void OnUpdateViewAligntoolbar(CCmdUI* pCmdUI);
	afx_msg void OnViewEdittoolbar();
	afx_msg void OnViewFiletoolbar();
	afx_msg void OnViewGrouptoolbar();
	afx_msg void OnUpdateViewAnnotationtoolbar(CCmdUI* pCmdUI);
	afx_msg void OnUpdateViewEdittoolbar(CCmdUI* pCmdUI);
	afx_msg void OnUpdateViewFiletoolbar(CCmdUI* pCmdUI);
	afx_msg void OnUpdateViewGrouptoolbar(CCmdUI* pCmdUI);
	afx_msg void OnViewshowpos();
	afx_msg void OnUpdateViewshowpos(CCmdUI* pCmdUI);
	afx_msg void OnResize();
	afx_msg void OnOptionsToolbarsSymbol();
	afx_msg void OnUpdateOptionsToolbarsSymbol(CCmdUI* pCmdUI);
	afx_msg void OnViewConsatTheme();
	afx_msg void OnUpdateViewConsatTheme(CCmdUI* pCmdUI);
	afx_msg void OnTimer(UINT);
	afx_msg LRESULT OnToolbarReset(WPARAM, LPARAM);
	// The second grid on the position toolbar (CGridLook, all designs)
	afx_msg void OnGrid2Toggle();
	afx_msg void OnGrid2Smaller();
	afx_msg void OnGrid2Larger();
	afx_msg void OnUpdateGrid2Toggle(CCmdUI* pCmdUI);
	afx_msg void OnUpdateGrid2Smaller(CCmdUI* pCmdUI);
	afx_msg void OnUpdateGrid2Larger(CCmdUI* pCmdUI);
	afx_msg void OnUpdateGrid2Size(CCmdUI* pCmdUI);
	static double NextGrid2Step(bool larger);
	void Grid2Changed();
	//}}AFX_MSG
	DECLARE_MESSAGE_MAP()
};

/////////////////////////////////////////////////////////////////////////////

//{{AFX_INSERT_LOCATION}}
// Microsoft Visual C++ will insert additional declarations immediately before the previous line.

#endif // !defined(AFX_MAINFRM_H__1892E75F_763C_4067_80A1_B007DD788EA9__INCLUDED_)
