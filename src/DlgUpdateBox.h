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

#ifndef __DLGUPDATEBOX_H__
#define __DLGUPDATEBOX_H__

#include "Symbol.h"

// The Update dialog box
class CDlgUpdateBox: public CDialog
{
	CLibraryStoreNameSet* m_NewSymbol;
	bool m_bModule;

	void AddSymbolField(CSymbolField &f, const CString& choices = CString(), bool linked = false);
	// Module mode: the Link tick boxes (linked choice lists, see CDrawModuleInfo)
	bool IsRowLinked(int row) const;
	void SetRowLinked(int row, bool linked);
	bool m_inSetFocus; // OnClickUpdateList called for NM_SETFOCUS
	bool m_destroying; // the in-place control is being destroyed
	void DestroyInplace();

	CEdit m_edit_control;
	CComboBox m_list_control;
	CComboBox m_combo_control; // module mode: Parameter and Value, typed or picked
	CWnd* m_pInplace; // the control open over the cell being edited
	BOOL m_capture;
	int m_index;
	int m_column;

	recordCollection m_records;
	unsigned int m_current_record;

	// Module mode: the module libraries in the Library list; the user may
	// pick one only when a new module is stored (SetChooseLibrary)
	bool m_bChooseLibrary;
	std::vector<class CLibraryStore*> m_moduleLibs;
	CComboBox m_moduleLibrary;
	void FillModuleLibraries();

	// Module mode: every parameter name / value stored in the attached
	// module libraries, offered in the Parameter and Value drop-downs
	std::vector<std::pair<CString, CString> > m_suggestions;
	void FillSuggestions(int index, int column);

	CLibraryStoreSymbol& getCurrentRecord();

	// Rows of the parameter list that cannot be renamed or deleted:
	// Reference, Name for a symbol; Name, Partnumber, Type for a module
	int FixedRows() const
	{
		return m_bModule ? 3 : 2;
	}
	// Module mode: the rows of Name and Type (the library name)
	enum
	{
		ModuleNameRow = 0, ModuleTypeRow = 2
	};
	CString GetModuleRowValue(int row) const;
	// A module's list has no Display Method column: Parameter, Value,
	// Choices (the values the placed module's drop-down offers), Link
	int ColumnCount() const
	{
		return m_bModule ? 4 : 3;
	}
	int LinkColumn() const
	{
		return m_bModule ? 3 : -1;
	}
	int ChoicesColumn() const
	{
		return m_bModule ? 2 : -1;
	}
	int ValueColumn() const
	{
		return m_bModule ? 1 : 2;
	}
	void UpdateModuleLibraryName();

	// In-place editing of a cell; Tab / Shift+Tab move to the next /
	// previous editable cell (module mode)
	void SelectRow(int index);
	void BeginEdit(int index, int column);
	void CancelEdit();
	bool IsEditableCell(int index, int column) const;
	void MoveToCell(int index, int column, bool back);

public:

	CDlgUpdateBox(CWnd* pParentWnd = NULL);
	~CDlgUpdateBox();

	// Dialog Data
	//{{AFX_DATA(CDlgUpdateBox)
	enum
	{
		IDD = IDD_UPDATE
	};
	CStatic m_Static1;
	CEdit m_Description;
	CButton m_Add;
	CButton m_Delete_Name;
	CListBox m_List_Names;
	CComboBox m_Orientation;
	CButton m_Delete;
	CListCtrl m_list;
	//}}AFX_DATA

	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CDlgUpdateBox)
protected:
	virtual void DoDataExchange(CDataExchange* pDX); // DDX/DDV support
	virtual BOOL PreTranslateMessage(MSG* pMsg);
	//}}AFX_VIRTUAL

public:
	void UpdateToRecord();
	void InitFromRecord();
	CSymbolField GetSymbolField(int index);
	CLibraryStoreNameSet *GetSymbol()
	{
		return m_NewSymbol;
	}

	void SetSymbol(CLibraryStoreNameSet *s)
	{
		m_NewSymbol = s;
	}

	// Store a module (Object -> Create Module) rather than a symbol: uses
	// the IDD_STORE_MODULE layout (Name, parameters, no orientation, names
	// list)
	void SetModuleMode()
	{
		m_bModule = true;
		m_lpszTemplateName = MAKEINTRESOURCE(IDD_STORE_MODULE);
	}

	// Module mode, new module: the user chooses the module library (the
	// symbol's lib preselected, else the one chosen last); OK sets the
	// symbol's lib.  Without this the module stays in its library.
	void SetChooseLibrary()
	{
		m_bChooseLibrary = true;
	}

	// The module library Create Module preselects: the one chosen last, else
	// the first attached; NULL when no module library is attached
	static CLibraryStore* GetDefaultModuleLibrary();

	// A module's record: library name = Type, description = Name, so the
	// library panel shows "<Type> - <Name>" (without a Type: name = Name,
	// no description).  Name, Partnumber and Type are also fields.  Modules
	// stored before had no such fields: their name is taken as the Type and
	// their description as the Name.
	static CString ModuleLibraryName(const CString& type, const CString& name); // "<Type> - <Name>"
	static void SetModuleRecordName(CSymbolRecord& r, const CString& type, const CString& name);
	static CString GetModuleField(const CSymbolRecord& r, const CString& field);
	static CString GetModuleName(const CSymbolRecord& r);
	static CString GetModuleType(const CSymbolRecord& r);
	static void PrefixModuleName(CSymbolRecord& r, const CString& prefix);
	// Fields of older modules that are not shown and dropped on Store:
	// "$$..." (SPICE) and the automatic "Package" placeholder
	static bool IsObsoleteModuleField(const CSymbolField& f);

	// Implementation
protected:
	void EndEdit();
	//{{AFX_MSG(CDlgUpdateBox)
	virtual void OnOK();
	virtual BOOL OnInitDialog();
	afx_msg void OnAdd();
	afx_msg void OnDelete();
	afx_msg void OnClickUpdateList(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnSetfocusUpdateList(NMHDR* pNMHDR, LRESULT* pResult);
	afx_msg void OnDrawItem(int nIDCtl, LPDRAWITEMSTRUCT lpDrawItemStruct);
	afx_msg void OnAddName();
	afx_msg void OnDeleteName();
	afx_msg void OnSelchangeListNames();
	afx_msg void OnKillfocusEdit();
	afx_msg void OnKillfocusList();
	afx_msg void OnKillfocusCombo();
	afx_msg void OnChangeName();
	//}}AFX_MSG
	DECLARE_MESSAGE_MAP()
};

#endif // __DLGUPDATEBOX_H__
