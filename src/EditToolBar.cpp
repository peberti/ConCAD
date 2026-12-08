/*
 TinyCAD program for schematic capture
 Copyright 1994/1995/2002,2003 Matt Pyne.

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

// EditToolbar.cpp : implementation file
//

#include "stdafx.h"
#include "concad.h"

#include "ConCadDoc.h"
#include "ConCadView.h"

#include "EditToolbar.h"
#include "MainFrm.h"

/////////////////////////////////////////////////////////////////////////////
// CEditToolbar

CEditToolbar::CEditToolbar()
{
	m_pCurrentTool = NULL;
}

CEditToolbar::~CEditToolbar()
{
}

BEGIN_MESSAGE_MAP(CEditToolbar, CWnd)
	//{{AFX_MSG_MAP(CEditToolbar)
	ON_WM_SETFOCUS()
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CEditToolbar message handlers

void CEditToolbar::Create(CWnd *pParent)
{
	CString s = AfxRegisterWndClass(CS_NOCLOSE, NULL, NULL, NULL);
	CRect rect;
	pParent->GetWindowRect(rect);
	rect.top += 80;
	rect.left = rect.right - 240;
	CWnd::CreateEx(WS_EX_TOOLWINDOW, s, _T("Tool"), WS_POPUP | WS_BORDER | WS_CAPTION, rect, pParent, NULL);

	//Every tool editor dialog must be created here.
	m_NoTool.Create();
	m_TextEdit.Create();
	m_LabelEdit.Create();
	m_PowerEdit.Create();
	m_PinEdit.Create();
	m_DrawLineEdit.Create();
	m_DrawPolyEdit.Create();
	m_MethodEdit.Create();
	m_RotateBox.Create();
	m_LineEdit.Create();
	m_PolygonEdit.Create();
	m_HierarchicalEdit.Create();
	m_NoteTextEdit.Create();
	m_ModuleEdit.Create();
	m_ImageEdit.Create();

	setDlg(&m_NoTool);

	if (static_cast<CMainFrame*>(pParent->GetParentOwner())->runAsConsoleApp)	//Note:  It is too soon to be able to use AfxGetApp() so use pParent instead (same thing, but less obvious)
	{	//TinyCAD is running a shell command line option - don't show the toolbar
		ShowWindow(SW_HIDE);
	}
	else
	{	//TinyCAD is running as an interactive app - process ShowWindow normally
		ShowWindow(SW_SHOW);
	}
}

// The kind of object in the window's title: "Component options",
// "Module options", "Wire options", ...
CString CEditToolbar::ObjectTitle(CDrawingObject *pObject)
{
	switch (pObject->GetType())
	{
		case xMethod:
		case xMethodEx:
		case xMethodEx2:
		case xMethodEx3:
			return _T("Component");
		case xHierarchicalSymbol:
			return _T("Hierarchical symbol");
		case xModuleInfo:
			return _T("Module");
		case xWire:
			return _T("Wire");
		case xBus:
			return _T("Bus");
		case xCable:
			return _T("Cable");
		case xJunction:
			return _T("Junction");
		case xNoConnect:
			return _T("No connect");
		case xBusSlash:
			return _T("Bus entry");
		case xLabel:
		case xLabelEx:
		case xLabelEx2:
			return _T("Label");
		case xBusName:
		case xBusNameEx:
			return _T("Bus name");
		case xPower:
			return _T("Power");
		case xPin:
		case xPinEx:
			return _T("Pin");
		case xText:
		case xTextEx:
		case xTextEx2:
			return _T("Text");
		case xNoteText:
			return _T("Note");
		case xLine:
		case xLineEx:
		case xLineEx2:
			return _T("Line");
		case xPolygon:
			return _T("Polygon");
		case xSquare:
		case xSquareEx:
		case xSquareEx2:
		case xSquareEx3:
			return _T("Rectangle");
		case xCircle:
		case xCircleEx:
		case xCircleEx2:
		case xCircleEx3:
			return _T("Ellipse");
		case xImage:
		case xMetaFile:
			return _T("Image");
		case xRuler:
			return _T("Ruler");
		case xOrigin:
			return _T("Origin");
		case xRevisionHistory:
			return _T("Revision history");
		default:
			return pObject->GetName();
	}
}

void CEditToolbar::setDlg(CEditDlg *pWnd)
{
	if (!pWnd->GetSafeHwnd())
	{
		// When shutting down
		return;
	}

	// This will fix the 'scrambled toolbox' bug!
	if (m_pCurrentTool && pWnd != &m_NoTool)
	{
		m_pCurrentTool->ShowWindow(SW_HIDE);
	}

	CRect rect(0, 0, 0, 0);

	if (pWnd)
	{
		pWnd->GetWindowRect(rect);
	}
	else
	{
		m_NoTool.GetWindowRect(rect);
	}

	// Move ourselves
	CalcWindowRect(rect, 0);
	SetWindowPos(NULL, 0, 0, rect.Width(), rect.Height(), SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOZORDER);

	// Now make sure the dlg is shown and in the correct position
	if (pWnd)
	{
		CString title = pWnd->getObject() ? ObjectTitle(pWnd->getObject()) + _T(" options") : CString(_T("Tool options"));
		if (pWnd->getObject() && pWnd->IsReadOnly())
		{
			title += _T(" (read-only)");
		}
		CString old;
		GetWindowText(old);
		if (old != title)
		{
			SetWindowText(title);
		}
		pWnd->ShowWindow(SW_SHOWNA);
		pWnd->SetWindowPos(&wndTop, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOSIZE);
	}

	if (pWnd != &m_NoTool && m_NoTool.m_hWnd != NULL)
	{
		m_NoTool.ShowWindow(SW_HIDE);
	}

	m_pCurrentTool = pWnd;
}

void CEditToolbar::unsetDlg()
{
	setDlg(&m_NoTool);
	m_NoTool.GetParentFrame()->SetFocus();
}

void CEditToolbar::OnSetFocus(CWnd* pOldWnd)
{

	CWnd::OnSetFocus(pOldWnd);
}

void CEditToolbar::changeSelected(CDrawingObject *previous, CDrawingObject *pObject)
{
	if (m_pCurrentTool)
	{
		m_pCurrentTool->changeSelected(previous, pObject);
	}
}
