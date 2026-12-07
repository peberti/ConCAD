/*
 * ConCAD: search box above the library window's symbol list
 * License:		Lesser GNU Public License 2.1 (LGPL)
 */

#include "stdafx.h"
#include "concad.h"
#include "ConCadView.h"
#include "LibrarySearchFrame.h"
#include "LibraryView.h"
#include "LibraryDoc.h"

IMPLEMENT_DYNAMIC(CLibrarySearchFrame, CWnd)

BEGIN_MESSAGE_MAP(CLibrarySearchFrame, CWnd)
	ON_WM_SIZE()
	ON_EN_CHANGE(IDC_LIBSEARCH_EDIT, OnSearchChange)
END_MESSAGE_MAP()

CLibrarySearchFrame::CLibrarySearchFrame()
{
	m_bar_height = 26;
}

CLibrarySearchFrame::~CLibrarySearchFrame()
{
}

BOOL CLibrarySearchFrame::Create(CWnd *pParent, CRuntimeClass *pViewClass, CCreateContext *pContext)
{
	static LPCTSTR lpClassName = NULL;
	if (!lpClassName)
	{
		lpClassName = _T("ConCADLibrarySearchFrame");
		WNDCLASS wc;
		memset(&wc, 0, sizeof(wc));
		wc.lpfnWndProc = (WNDPROC) ::DefWindowProc; // hooked by MFC
		wc.hInstance = AfxGetInstanceHandle();
		wc.hCursor = LoadCursor(NULL, IDC_ARROW);
		wc.hbrBackground = (HBRUSH) (COLOR_BTNFACE + 1);
		wc.lpszClassName = lpClassName;
		VERIFY(AfxRegisterClass(&wc));
	}

	const DWORD style = WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN;
	CRect rc(0, 0, 0, 0);
	if (!CreateEx(0, lpClassName, NULL, style, rc, pParent, AFX_IDW_PANE_FIRST))
	{
		return FALSE;
	}

	// The UI font, and a bar tall enough for an edit box in it
	NONCLIENTMETRICS ncm;
	ncm.cbSize = sizeof(ncm);
	if (SystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
	{
		m_font.CreateFontIndirect(&ncm.lfMessageFont);
	}
	else
	{
		m_font.CreateStockObject(DEFAULT_GUI_FONT);
	}
	{
		CClientDC dc(this);
		CFont *old = dc.SelectObject(&m_font);
		TEXTMETRIC tm;
		dc.GetTextMetrics(&tm);
		dc.SelectObject(old);
		m_bar_height = tm.tmHeight + 14;
	}

	m_label.Create(_T("Search:"), WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE, rc, this, IDC_LIBSEARCH_LABEL);
	m_edit.CreateEx(WS_EX_CLIENTEDGE, _T("EDIT"), NULL, WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, rc, this, IDC_LIBSEARCH_EDIT);
	m_count.Create(_T(""), WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE | SS_ENDELLIPSIS, rc, this, IDC_LIBSEARCH_COUNT);
	m_label.SetFont(&m_font);
	m_edit.SetFont(&m_font);
	m_count.SetFont(&m_font);
	m_edit.SendMessage(EM_SETCUEBANNER, TRUE, (LPARAM) L"Name, description, reference or any field (Ctrl+F)");

	CWnd *pView = (CWnd *) pViewClass->CreateObject();
	ASSERT(pView);
	if (!pView->Create(NULL, NULL, WS_CHILD | WS_VISIBLE | WS_BORDER, rc, this, AFX_IDW_PANE_FIRST, pContext))
	{
		return FALSE;
	}

	return TRUE;
}

CLibraryView *CLibrarySearchFrame::GetView()
{
	return static_cast<CLibraryView *>(GetDlgItem(AFX_IDW_PANE_FIRST));
}

CLibraryDoc *CLibrarySearchFrame::GetDoc()
{
	CLibraryView *pView = GetView();
	return pView != NULL ? pView->GetDocument() : NULL;
}

void CLibrarySearchFrame::OnSize(UINT nType, int cx, int cy)
{
	CWnd::OnSize(nType, cx, cy);
	Layout(cx, cy);
}

void CLibrarySearchFrame::Layout(int cx, int cy)
{
	if (m_edit.GetSafeHwnd() == NULL)
	{
		return;
	}

	const int margin = 4;
	const int label_w = 50;
	const int count_w = 110;
	const int h = m_bar_height - 2 * margin;
	int edit_w = cx - label_w - count_w - 4 * margin;
	if (edit_w < 60)
	{
		edit_w = 60;
	}

	m_label.MoveWindow(margin, margin, label_w, h);
	m_edit.MoveWindow(2 * margin + label_w, margin, edit_w, h);
	m_count.MoveWindow(3 * margin + label_w + edit_w, margin, count_w, h);

	CWnd *pView = GetView();
	if (pView != NULL)
	{
		pView->MoveWindow(0, m_bar_height, cx, max(0, cy - m_bar_height));
	}
}

void CLibrarySearchFrame::OnSearchChange()
{
	CLibraryDoc *pDoc = GetDoc();
	if (pDoc == NULL)
	{
		return;
	}
	CString text;
	m_edit.GetWindowText(text);
	pDoc->SetFilter(text);

	// The list starts from the top again
	CLibraryView *pView = GetView();
	if (pView != NULL)
	{
		pView->ScrollToPosition(CPoint(0, 0));
		pView->Invalidate();
	}
	UpdateCount();
}

void CLibrarySearchFrame::UpdateCount()
{
	CLibraryDoc *pDoc = GetDoc();
	if (m_count.GetSafeHwnd() == NULL || pDoc == NULL || pDoc->m_pLibrary == NULL)
	{
		return;
	}
	const int total = pDoc->GetTotalCount();
	const bool modules = pDoc->m_pLibrary->m_modules;
	CString s;
	CString filter = pDoc->GetFilter();
	if (filter.Trim().IsEmpty())
	{
		s.Format(_T("%d %s"), total, modules ? _T("modules") : _T("symbols"));
	}
	else
	{
		s.Format(_T("%d of %d"), (int) pDoc->m_SymbolMap.size(), total);
	}
	CString old;
	m_count.GetWindowText(old);
	if (old != s)
	{
		m_count.SetWindowText(s);
	}
}

void CLibrarySearchFrame::FocusSearch()
{
	m_edit.SetFocus();
	m_edit.SetSel(0, -1);
}

// Keys typed in the search box go to it, not to the menu shortcuts of the
// main window (letters, Delete, Ctrl+C/V/X/Z...).  Esc clears the search,
// Enter / Down go to the list.
BOOL CLibrarySearchFrame::PreTranslateMessage(MSG *pMsg)
{
	if (pMsg->hwnd == m_edit.GetSafeHwnd()
		&& (pMsg->message == WM_KEYDOWN || pMsg->message == WM_KEYUP || pMsg->message == WM_CHAR))
	{
		const bool ctrl = GetKeyState(VK_CONTROL) < 0;
		const bool alt = GetKeyState(VK_MENU) < 0;
		const UINT key = (UINT) pMsg->wParam;

		if (pMsg->message == WM_KEYDOWN && !ctrl && !alt)
		{
			if (key == VK_ESCAPE)
			{
				m_edit.SetWindowText(_T("")); // EN_CHANGE shows everything again
				return TRUE;
			}
			if (key == VK_RETURN || key == VK_DOWN)
			{
				CWnd *pView = GetView();
				if (pView != NULL)
				{
					pView->SetFocus();
				}
				return TRUE;
			}
		}
		if (pMsg->message == WM_KEYDOWN && ctrl && !alt && key == 'A')
		{
			m_edit.SetSel(0, -1);
			return TRUE;
		}

		// Function keys and Alt combinations keep working as shortcuts
		const bool fkey = key >= VK_F1 && key <= VK_F24;
		if (!alt && !fkey && !(ctrl && pMsg->message != WM_CHAR && key != 'C' && key != 'V' && key != 'X' && key != 'Z'
			&& key != VK_LEFT && key != VK_RIGHT && key != VK_HOME && key != VK_END && key != VK_BACK && key != VK_DELETE
			&& key != VK_CONTROL && key != VK_SHIFT))
		{
			::TranslateMessage(pMsg);
			::DispatchMessage(pMsg);
			return TRUE;
		}
	}
	return CWnd::PreTranslateMessage(pMsg);
}
