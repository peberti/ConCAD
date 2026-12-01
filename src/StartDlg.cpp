/*
 * ConCAD: the start dialog - shown when ConCAD starts and by File -> New
 * License:		Lesser GNU Public License 2.1 (LGPL)
 */

#include "stdafx.h"
#include "StartDlg.h"

CDlgStart::CDlgStart(CWnd* pParent) :
	CDialog(CDlgStart::IDD, pParent),
	m_bStartup(false),
	m_choice(chNew)
{
}

void CDlgStart::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_START_RECENT, m_wndRecent);
}

BEGIN_MESSAGE_MAP(CDlgStart, CDialog)
	ON_BN_CLICKED(IDC_START_NEW, OnNew)
	ON_BN_CLICKED(IDC_START_TEMPLATE, OnTemplate)
	ON_BN_CLICKED(IDC_START_BROWSE, OnBrowse)
	ON_BN_CLICKED(IDC_START_OPEN, OnOpen)
	ON_NOTIFY(NM_DBLCLK, IDC_START_RECENT, OnDblClkRecent)
	ON_NOTIFY(LVN_ITEMCHANGED, IDC_START_RECENT, OnItemChangedRecent)
END_MESSAGE_MAP()

BOOL CDlgStart::OnInitDialog()
{
	CDialog::OnInitDialog();

	SetWindowText(m_bStartup ? _T("Welcome to ConCAD") : _T("New Design"));

	m_wndRecent.SetExtendedStyle(m_wndRecent.GetExtendedStyle() | LVS_EX_FULLROWSELECT | LVS_EX_INFOTIP);
	CRect rc;
	m_wndRecent.GetClientRect(rc);
	const int nameWidth = rc.Width() * 45 / 100;
	m_wndRecent.InsertColumn(0, _T("Name"), LVCFMT_LEFT, nameWidth);
	m_wndRecent.InsertColumn(1, _T("Folder"), LVCFMT_LEFT, rc.Width() - nameWidth - GetSystemMetrics(SM_CXVSCROLL));

	// Files that no longer exist are left out
	int row = 0;
	for (int i = 0; i < m_recent.GetSize(); ++i)
	{
		const CString& path = m_recent[i];
		if (path.IsEmpty() || GetFileAttributes(path) == INVALID_FILE_ATTRIBUTES)
		{
			continue;
		}
		const int slash = path.ReverseFind(_T('\\'));
		m_wndRecent.InsertItem(row, path.Mid(slash + 1));
		m_wndRecent.SetItemText(row, 1, slash > 0 ? path.Left(slash) : CString());
		m_wndRecent.SetItemData(row, (DWORD_PTR) i);
		++row;
	}
	if (row > 0)
	{
		m_wndRecent.SetItemState(0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
	}
	UpdateOpenButton();

	GetDlgItem(IDC_START_NEW)->SetFocus();
	return FALSE;	// focus set to New
}

void CDlgStart::Choose(EChoice choice)
{
	m_choice = choice;
	EndDialog(IDOK);
}

bool CDlgStart::ChooseSelectedRecent()
{
	const int sel = m_wndRecent.GetNextItem(-1, LVNI_SELECTED);
	if (sel < 0)
	{
		return false;
	}
	m_sFile = m_recent[(int) m_wndRecent.GetItemData(sel)];
	Choose(chRecent);
	return true;
}

void CDlgStart::UpdateOpenButton()
{
	GetDlgItem(IDC_START_OPEN)->EnableWindow(m_wndRecent.GetNextItem(-1, LVNI_SELECTED) >= 0);
}

// Enter: opens the selected recent design while the list has the focus,
// otherwise presses the default button (New)
void CDlgStart::OnOK()
{
	if (GetFocus() == &m_wndRecent && ChooseSelectedRecent())
	{
		return;
	}
	Choose(chNew);
}

void CDlgStart::OnNew()
{
	OnOK();
}

void CDlgStart::OnTemplate()
{
	Choose(chTemplate);
}

void CDlgStart::OnBrowse()
{
	Choose(chBrowse);
}

void CDlgStart::OnOpen()
{
	ChooseSelectedRecent();
}

void CDlgStart::OnDblClkRecent(NMHDR* pNMHDR, LRESULT* pResult)
{
	ChooseSelectedRecent();
	*pResult = 0;
}

void CDlgStart::OnItemChangedRecent(NMHDR* pNMHDR, LRESULT* pResult)
{
	UpdateOpenButton();
	*pResult = 0;
}
