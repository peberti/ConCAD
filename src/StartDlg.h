/*
 * ConCAD: the start dialog - shown when ConCAD starts and by File -> New
 * License:		Lesser GNU Public License 2.1 (LGPL)
 */

#pragma once

#include "resource.h"

// New blank design, new design from a template, browse for an existing
// design, or one of the recently used designs.
class CDlgStart: public CDialog
{
public:
	CDlgStart(CWnd* pParent = NULL);

	enum
	{
		IDD = IDD_START
	};

	enum EChoice
	{
		chNew, chTemplate, chBrowse, chRecent
	};

	// In: the recently used files (most recent first); true at start-up
	CStringArray m_recent;
	bool m_bStartup;

	// Out (IDOK): what was chosen, and the file for chRecent
	EChoice m_choice;
	CString m_sFile;

protected:
	CListCtrl m_wndRecent;

	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();
	virtual void OnOK();

	void Choose(EChoice choice);
	bool ChooseSelectedRecent();
	void UpdateOpenButton();

	afx_msg void OnNew();
	afx_msg void OnTemplate();
	afx_msg void OnBrowse();
	afx_msg void OnOpen();
	afx_msg void OnDblClkRecent(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnItemChangedRecent(NMHDR* pNMHDR, LRESULT* pResult);

	DECLARE_MESSAGE_MAP()
};
