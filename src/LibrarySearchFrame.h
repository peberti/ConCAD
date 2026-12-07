/*
 * ConCAD: search box above the library window's symbol list
 * License:		Lesser GNU Public License 2.1 (LGPL)
 */

#pragma once

class CLibraryView;
class CLibraryDoc;

// Hosts the library window's search bar ("Search:" box and a count) above
// the CLibraryView.  Like CFolderFrame it carries the AFX_IDW_PANE_FIRST id
// itself, so MFC still finds the view (same id) as the frame's view.
class CLibrarySearchFrame: public CWnd
{
	DECLARE_DYNAMIC(CLibrarySearchFrame)

public:
	CLibrarySearchFrame();
	virtual ~CLibrarySearchFrame();

	BOOL Create(CWnd *pParent, CRuntimeClass *pViewClass, CCreateContext *pContext);

	// Show "12 of 340" (call after the list changed)
	void UpdateCount();

	// Ctrl+F in the list: put the caret in the search box
	void FocusSearch();

	virtual BOOL PreTranslateMessage(MSG *pMsg);

protected:
	enum
	{
		IDC_LIBSEARCH_LABEL = 1001, IDC_LIBSEARCH_EDIT, IDC_LIBSEARCH_COUNT
	};

	CStatic m_label;
	CEdit m_edit;
	CStatic m_count;
	CFont m_font;
	int m_bar_height;

	CLibraryView *GetView();
	CLibraryDoc *GetDoc();
	void Layout(int cx, int cy);

	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnSearchChange();
	DECLARE_MESSAGE_MAP()
};
