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

#include "stdafx.h"
#include "resource.h"
#include "DlgUpdateBox.h"
#include <ctype.h>
#include "ConCadView.h"
#include "registry.h"
#include "colour.h"
#include "ConCad.h"
#include "ConCadRegistry.h"
#include "LibraryCollection.h"
#include "DrawModuleInfo.h"
#include <algorithm>

#include "Net.h"

////// The Update Dialog Box //////

CDlgUpdateBox::CDlgUpdateBox(CWnd* pParentWnd) :
	CDialog(IDD_UPDATE, pParentWnd)
{
	//{{AFX_DATA_INIT(CDlgUpdateBox)
	//}}AFX_DATA_INIT
	m_capture = FALSE;
	m_current_record = 0;
	m_bModule = false;
	m_bChooseLibrary = false;
	m_pInplace = NULL;
	m_inSetFocus = false;
	m_destroying = false;
}

// Closes the in-place control.  Destroying it can move the focus to the
// list, whose NM_SETFOCUS would open a new editor while the old window is
// still being destroyed: m_destroying stops that.
void CDlgUpdateBox::DestroyInplace()
{
	if (m_pInplace != NULL)
	{
		CWnd* pWnd = m_pInplace;
		m_pInplace = NULL;
		m_destroying = true;
		if (pWnd->GetSafeHwnd() != NULL)
		{
			pWnd->DestroyWindow();
		}
		m_destroying = false;
	}
}

#define IDC_UPDATE_INPLACE_COMBO 103

void CDlgUpdateBox::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
	//{{AFX_DATA_MAP(CDlgUpdateBox)
	DDX_Control(pDX, IDC_ADD, m_Add);
	DDX_Control(pDX, IDC_DELETE, m_Delete);
	DDX_Control(pDX, IDC_UPDATE_LIST, m_list);
	//}}AFX_DATA_MAP
	if (!m_bModule) // not in the IDD_STORE_MODULE layout
	{
		DDX_Control(pDX, IDC_STATIC1, m_Static1);
		DDX_Control(pDX, UPDATE_DESCRIPTION, m_Description);
		DDX_Control(pDX, IDC_DELETE_NAME, m_Delete_Name);
		DDX_Control(pDX, IDC_LIST_NAMES, m_List_Names);
		DDX_Control(pDX, IDC_ORIENTATION, m_Orientation);
	}
	else
	{
		DDX_Control(pDX, IDC_MODULE_LIBRARY, m_moduleLibrary);
	}
}

CDlgUpdateBox::~CDlgUpdateBox()
{
}

BEGIN_MESSAGE_MAP( CDlgUpdateBox, CDialog )
	//{{AFX_MSG_MAP(CDlgUpdateBox)
	ON_BN_CLICKED(IDC_ADD, OnAdd)
	ON_BN_CLICKED(IDC_DELETE, OnDelete)
	ON_NOTIFY(NM_CLICK, IDC_UPDATE_LIST, OnClickUpdateList)
	ON_NOTIFY(NM_SETFOCUS, IDC_UPDATE_LIST, OnSetfocusUpdateList)
	ON_WM_DRAWITEM()
	ON_BN_CLICKED(IDC_ADD_NAME, OnAddName)
	ON_BN_CLICKED(IDC_DELETE_NAME, OnDeleteName)
	ON_LBN_SELCHANGE(IDC_LIST_NAMES, OnSelchangeListNames)
	ON_EN_KILLFOCUS(101, OnKillfocusEdit)
	ON_CBN_KILLFOCUS(102, OnKillfocusList)
	ON_CBN_KILLFOCUS(IDC_UPDATE_INPLACE_COMBO, OnKillfocusCombo)
	ON_EN_CHANGE(UPDATE_DESCRIPTION, OnChangeName)
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

BOOL CDlgUpdateBox::OnInitDialog()
{
	CDialog::OnInitDialog();

	m_index = -1;
	m_Delete.EnableWindow(FALSE);

	if (m_bModule)
	{
		FillModuleLibraries();

		// The parameters and values already used in the module libraries
		CLibraryStore* pLib;
		for (int i = 0; (pLib = CLibraryCollection::GetLibraryByIndex(i)) != NULL; ++i)
		{
			if (pLib->m_modules)
			{
				pLib->GetAttributeValues(m_suggestions);
			}
		}
	}
	else
	{
		SetDlgItemText(UPDATE_LIBFILE, NameLength( (m_NewSymbol->GetLibName()), 30));
		SetDlgItemInt(UPDATE_PPP, m_NewSymbol->ppp);

		m_Orientation.ResetContent();
		m_Orientation.AddString(_T("Up"));
		m_Orientation.AddString(_T("Down"));
		m_Orientation.AddString(_T("Left"));
		m_Orientation.AddString(_T("Right"));
		m_Orientation.SetCurSel(m_NewSymbol->orientation);
	}

	m_current_record = 0;

	// Create some data
	int i;
	for (i = 0; i < m_NewSymbol->GetNumRecords(); i++)
	{
		m_records.push_back(m_NewSymbol->GetRecord(i));
	}

	// Create the treeview control
	if (m_bModule)
	{
		CRect client;
		m_list.GetClientRect(client);
		const int name = 110;
		const int value = 170;
		const int link = 36;
		m_list.InsertColumn(0, _T("Parameter"), LVCFMT_LEFT, name);
		m_list.InsertColumn(1, _T("Value"), LVCFMT_LEFT, value);
		m_list.InsertColumn(2, _T("Choices (a; b; c)"), LVCFMT_LEFT,
			max(100, client.Width() - name - value - link - GetSystemMetrics(SM_CXVSCROLL)));
		m_list.InsertColumn(3, _T("Link"), LVCFMT_CENTER, link);
	}
	else
	{
		m_list.InsertColumn(0, _T("Parameter"), LVCFMT_LEFT, 100);
		m_list.InsertColumn(1, _T("Display Method"), LVCFMT_LEFT, 170);
		m_list.InsertColumn(2, _T("Default Value"), LVCFMT_LEFT, 150);
	}

	if (!m_bModule)
	{
		// Update the names list box
		m_List_Names.ResetContent();

		for (unsigned int i = 0; i < m_records.size(); i++)
		{
			CSymbolRecord &r = m_records[i];
			m_List_Names.AddString(r.name);
		}
		m_List_Names.SetCurSel(m_current_record);

		// Update the delete name button
		m_Delete_Name.EnableWindow(m_records.size() > 1);
	}

	InitFromRecord();

	if (m_bModule)
	{
		// Start with the Name
		BeginEdit(ModuleNameRow, ValueColumn());
		return FALSE;
	}
	return TRUE;
}

// The Library list of the module dialog: the module libraries to choose
// from, or only the module's own library
void CDlgUpdateBox::FillModuleLibraries()
{
	m_moduleLibs.clear();
	m_moduleLibrary.ResetContent();
	if (m_bChooseLibrary)
	{
		CLibraryStore* pLib;
		for (int i = 0; (pLib = CLibraryCollection::GetLibraryByIndex(i)) != NULL; ++i)
		{
			if (pLib->m_modules)
			{
				m_moduleLibs.push_back(pLib);
			}
		}
	}
	else if (m_NewSymbol->lib != NULL)
	{
		m_moduleLibs.push_back(m_NewSymbol->lib);
	}

	int sel = m_moduleLibs.empty() ? -1 : 0;
	for (size_t i = 0; i < m_moduleLibs.size(); i++)
	{
		const CString& name = m_moduleLibs[i]->m_name;
		m_moduleLibrary.AddString(name.Mid(name.ReverseFind(_T('\\')) + 1));
		if (m_moduleLibs[i] == m_NewSymbol->lib)
		{
			sel = (int)i;
		}
	}
	m_moduleLibrary.SetCurSel(sel);
	m_moduleLibrary.EnableWindow(m_bChooseLibrary && m_moduleLibs.size() > 1);
}

CLibraryStore* CDlgUpdateBox::GetDefaultModuleLibrary()
{
	const CString last = CConCadRegistry::GetModuleLibrary();
	CLibraryStore* pFirst = NULL;
	CLibraryStore* pLib;
	for (int i = 0; (pLib = CLibraryCollection::GetLibraryByIndex(i)) != NULL; ++i)
	{
		if (!pLib->m_modules)
		{
			continue;
		}
		if (pLib->m_name.CompareNoCase(last) == 0)
		{
			return pLib;
		}
		if (pFirst == NULL)
		{
			pFirst = pLib;
		}
	}
	return pFirst;
}

CString CDlgUpdateBox::ModuleLibraryName(const CString& type, const CString& name)
{
	CString t = type;
	t.Trim();
	CString n = name;
	n.Trim();
	return t.IsEmpty() ? n : t + _T(" - ") + n;
}

CString CDlgUpdateBox::GetModuleField(const CSymbolRecord& r, const CString& field)
{
	for (size_t i = 0; i < r.fields.size(); i++)
	{
		if (r.fields[i].field_name.CompareNoCase(field) == 0)
		{
			return r.fields[i].field_default;
		}
	}
	return CString();
}

static bool HasModuleField(const CSymbolRecord& r, const TCHAR* field)
{
	for (size_t i = 0; i < r.fields.size(); i++)
	{
		if (r.fields[i].field_name.CompareNoCase(field) == 0)
		{
			return true;
		}
	}
	return false;
}

CString CDlgUpdateBox::GetModuleName(const CSymbolRecord& r)
{
	if (HasModuleField(r, _T("Name")))
	{
		return GetModuleField(r, _T("Name"));
	}
	// Modules stored before the Name field: "<name> - <description>"
	return r.description.IsEmpty() ? r.name : r.description;
}

CString CDlgUpdateBox::GetModuleType(const CSymbolRecord& r)
{
	if (HasModuleField(r, _T("Type")))
	{
		return GetModuleField(r, _T("Type"));
	}
	return HasModuleField(r, _T("Name")) || r.description.IsEmpty() ? CString() : r.name;
}

void CDlgUpdateBox::SetModuleRecordName(CSymbolRecord& r, const CString& type, const CString& name)
{
	CString t = type;
	t.Trim();
	CString n = name;
	n.Trim();
	r.name = t.IsEmpty() ? n : t;
	r.description = t.IsEmpty() ? CString() : n;
}

bool CDlgUpdateBox::IsObsoleteModuleField(const CSymbolField& f)
{
	return (f.field_name.Left(2) == _T("$$") && !CDrawModuleInfo::IsChoicesAttribute(f.field_name))
		|| (f.field_name.CompareNoCase(_T("Package")) == 0 && f.field_default == _T("package name for PCB layout"));
}

// Duplicate in the library window: "Copy of <Name>"
void CDlgUpdateBox::PrefixModuleName(CSymbolRecord& r, const CString& prefix)
{
	const CString type = GetModuleType(r);
	const CString name = prefix + GetModuleName(r);
	for (size_t i = 0; i < r.fields.size(); i++)
	{
		if (r.fields[i].field_name.CompareNoCase(_T("Name")) == 0)
		{
			r.fields[i].field_default = name;
		}
	}
	SetModuleRecordName(r, type, name);
}

// The line at the top of the module dialog: the name the module gets in
// the library, "<Type> - <Name>"
void CDlgUpdateBox::UpdateModuleLibraryName()
{
	if (!m_bModule || m_list.GetSafeHwnd() == NULL)
	{
		return;
	}
	SetDlgItemText(IDC_MODULE_LIBNAME, ModuleLibraryName(GetModuleRowValue(ModuleTypeRow), GetModuleRowValue(ModuleNameRow)));
}

CString CDlgUpdateBox::GetModuleRowValue(int row) const
{
	CString v;
	if (m_list.GetSafeHwnd() != NULL && row < m_list.GetItemCount())
	{
		v = m_list.GetItemText(row, ValueColumn());
		v.Trim();
	}
	return v;
}

void CDlgUpdateBox::OnChangeName()
{
	UpdateModuleLibraryName();
}

// A module record's choice list for a parameter ("$$CHOICES:<field>")
static CString GetModuleChoices(const CSymbolRecord& r, const CString& field)
{
	const CString attr = CDrawModuleInfo::ChoicesAttributeName(field);
	for (size_t i = 0; i < r.fields.size(); i++)
	{
		if (r.fields[i].field_name.CompareNoCase(attr) == 0)
		{
			return CDrawModuleInfo::NormalizeChoices(r.fields[i].field_default);
		}
	}
	return CString();
}

void CDlgUpdateBox::InitFromRecord()
{
	CSymbolRecord &r = getCurrentRecord();

	if (m_bModule)
	{
		// The fixed rows Name, Partnumber, Type, then the module's own
		// fields (modules have no Reference)
		m_list.DeleteAllItems();
		CSymbolField f;
		// Which parameters are linked: "$$LINKED", else Name and Partnumber
		const bool hasLinks = HasModuleField(r, CDrawModuleInfo::LinksAttributeName());
		const CString links = GetModuleField(r, CDrawModuleInfo::LinksAttributeName());
		const TCHAR* const standard[] = { _T("Name"), _T("Partnumber"), _T("Type") };
		for (int s = 0; s < 3; s++)
		{
			f.field_name = standard[s];
			f.field_type = always_hidden;
			f.field_default = s == ModuleNameRow ? GetModuleName(r) : s == ModuleTypeRow ? GetModuleType(r) : CString();
			for (size_t i = 0; i < r.fields.size(); i++)
			{
				if (r.fields[i].field_name.CompareNoCase(standard[s]) == 0)
				{
					f = r.fields[i];
					f.field_name = standard[s];
				}
			}
			AddSymbolField(f, GetModuleChoices(r, standard[s]),
				hasLinks ? CDrawModuleInfo::IsInLinkList(links, standard[s]) : CDrawModuleInfo::IsLinkedByDefault(standard[s]));
		}

		for (size_t i = 0; i < r.fields.size(); i++)
		{
			const CString& field = r.fields[i].field_name;
			if (field.CompareNoCase(_T("Name")) != 0 && field.CompareNoCase(_T("Partnumber")) != 0 && field.CompareNoCase(_T("Type")) != 0
				&& !IsObsoleteModuleField(r.fields[i]) && !CDrawModuleInfo::IsChoicesAttribute(field))
			{
				AddSymbolField(r.fields[i], GetModuleChoices(r, field),
					hasLinks ? CDrawModuleInfo::IsInLinkList(links, field) : CDrawModuleInfo::IsLinkedByDefault(field));
			}
		}

		UpdateModuleLibraryName();
		return;
	}

	SetDlgItemText(UPDATE_DESCRIPTION, r.description);
	CheckDlgButton(IDC_IS_CONNECTOR, r.is_connector ? BST_CHECKED : BST_UNCHECKED);

	m_list.DeleteAllItems();

	// Now add the name & reference so that they can be
	// switched off
	CSymbolField f;
	f.field_name = _T("Reference");
	f.field_type = r.ref_type;
	f.field_default = r.reference;
	AddSymbolField(f);

	f.field_name = _T("Name");
	f.field_type = r.name_type;
	f.field_default = r.name;
	AddSymbolField(f);

	for (unsigned int i = 0; i < r.fields.size(); i++)
	{
		CString field = r.fields[i].field_name;
		if (field.Left(9).CompareNoCase(_T("$$SPICE_P")) == 0 || field.Left(9).CompareNoCase(_T("$$SPICE_E")) == 0
			|| field.CompareNoCase(AttrSpice) == 0)
		{
			// SPICE data of older symbols: not shown (SPICE was removed);
			// UpdateToRecord keeps it unchanged
		}
		else
		{
			AddSymbolField(r.fields[i]);
		}
	}
}

void CDlgUpdateBox::UpdateToRecord()
{
	CSymbolField f;
	CSymbolRecord &r = getCurrentRecord();

	if (m_bModule)
	{
		r.reference = _T("");

		r.fields.clear();
		for (int i = 0; i < m_list.GetItemCount(); i++)
		{
			CSymbolField f = GetSymbolField(i);
			r.fields.push_back(f);
			const CString choices = CDrawModuleInfo::NormalizeChoices(m_list.GetItemText(i, ChoicesColumn()));
			if (!choices.IsEmpty())
			{
				f.field_name = CDrawModuleInfo::ChoicesAttributeName(f.field_name);
				f.field_default = choices;
				r.fields.push_back(f);
			}
		}

		// The parameters ticked under Link: "Name;Partnumber;Size" (";" = none)
		CString links;
		for (int i = 0; i < m_list.GetItemCount(); i++)
		{
			if (IsRowLinked(i))
			{
				links += (links.IsEmpty() ? _T("") : _T(";")) + m_list.GetItemText(i, 0);
			}
		}
		f.field_name = CDrawModuleInfo::LinksAttributeName();
		f.field_default = links.IsEmpty() ? CString(_T(";")) : links;
		f.field_type = always_hidden;
		r.fields.push_back(f);

		SetModuleRecordName(r, GetModuleRowValue(ModuleTypeRow), GetModuleRowValue(ModuleNameRow));
		return;
	}

	// Get the reference
	f = GetSymbolField(0);
	r.reference = f.field_default;
	r.ref_type = f.field_type;

	// Get the name
	f = GetSymbolField(1);
	r.name = f.field_default;
	r.name_type = f.field_type;

	r.is_connector = (IsDlgButtonChecked(IDC_IS_CONNECTOR) == BST_CHECKED);

	// Get the orientation
	m_NewSymbol->orientation = m_Orientation.GetCurSel();

	// Clear out all of the other fields, except the SPICE data of older
	// symbols, which is kept as it was
	std::vector<CSymbolField> kept;
	for (size_t i = 0; i < r.fields.size(); i++)
	{
		const CString& field = r.fields[i].field_name;
		if (field.CompareNoCase(AttrSpice) == 0 || field.CompareNoCase(AttrSpiceProlog) == 0 || field.CompareNoCase(AttrSpiceEpilog) == 0)
		{
			kept.push_back(r.fields[i]);
		}
	}
	r.fields = kept;

	// Now write back the rest of the fields
	for (int i = 2; i < m_list.GetItemCount(); i++)
	{
		f = GetSymbolField(i);
		r.fields.push_back(f);
	}

	GetDlgItemText(UPDATE_DESCRIPTION, r.description);
}

void CDlgUpdateBox::OnOK()
{
	if (m_capture)
	{
		EndEdit();
		return;
	}

	if (m_bModule)
	{
		if (GetModuleRowValue(ModuleNameRow).IsEmpty())
		{
			AfxMessageBox(_T("Enter a name for the module."), MB_ICONEXCLAMATION);
			BeginEdit(ModuleNameRow, ValueColumn());
			return;
		}
		if (m_bChooseLibrary)
		{
			const int sel = m_moduleLibrary.GetCurSel();
			if (sel < 0 || sel >= (int)m_moduleLibs.size())
			{
				AfxMessageBox(_T("Choose the module library to store the module in."), MB_ICONEXCLAMATION);
				m_moduleLibrary.SetFocus();
				return;
			}
			m_NewSymbol->lib = m_moduleLibs[sel];
			CConCadRegistry::SetModuleLibrary(m_NewSymbol->lib->m_name);
		}
		UpdateToRecord();
		m_NewSymbol->SetRecords(m_records);
		EndDialog(IDOK);
		return;
	}

	UpdateToRecord();

	m_NewSymbol->ppp = (BYTE) GetDlgItemInt(UPDATE_PPP);
	m_NewSymbol->SetRecords(m_records);

	EndDialog(IDOK);

}

CLibraryStoreSymbol& CDlgUpdateBox::getCurrentRecord()
{
	if (m_current_record >= m_records.size())
	{ //is the current record out of range?  This can happen during certain editing operations.
		return m_records[m_records.size() - 1]; //return the last record
	}
	return m_records[m_current_record];
}

static const TCHAR *field_types[] = { //Note:  These values MUST be kept in sync with enum SymbolFieldType defined in Symbol.h
        _T("Show Value Only"), //SymbolFieldType = 0
                _T("Hide Value"), //SymbolFieldType = 1
                _T("Never Show"), //SymbolFieldType = 2
                _T("Show Value (Extra Only)"), //SymbolFieldType = 3 (extra_parameter)
                _T("Show Name=Value when present"), //SymbolFieldType = 4
                _T("Show Name=Value"), //SymbolFieldType = 5
                _T("Show Value when present") //SymbolFieldType = 6
        };

void CDlgUpdateBox::AddSymbolField(CSymbolField &f, const CString& choices, bool linked)
{
	int index = m_list.GetItemCount();
	LVITEM item;
	item.mask = LVIF_TEXT | LVIF_PARAM;
	item.iItem = index;
	item.iSubItem = 0;
	item.state = 0;
	item.stateMask = 0;
	item.iImage = 0;
	item.iIndent = 0;
	item.lParam = index;
	item.pszText = f.field_name.GetBuffer(256);
	m_list.InsertItem(&item);
	f.field_name.ReleaseBuffer();

	if (!m_bModule && f.field_type >= 0 && f.field_type <= last_symbol_field_type)
	{
		item.mask = LVIF_TEXT;
		item.iSubItem = 1;
		item.pszText = (TCHAR *) field_types[f.field_type];
		m_list.SetItem(&item);
	}

	item.mask = LVIF_TEXT;
	item.iSubItem = ValueColumn();
	item.pszText = f.field_default.GetBuffer(256);
	m_list.SetItem(&item);
	f.field_default.ReleaseBuffer();

	if (m_bModule)
	{
		m_list.SetItemText(index, ChoicesColumn(), choices);
		SetRowLinked(index, linked);
	}
}

// Module mode: the Link tick box of a row (its text in the Link column)
bool CDlgUpdateBox::IsRowLinked(int row) const
{
	return m_bModule && row >= 0 && row < m_list.GetItemCount() && m_list.GetItemText(row, LinkColumn()) == _T("1");
}

void CDlgUpdateBox::SetRowLinked(int row, bool linked)
{
	if (m_bModule)
	{
		m_list.SetItemText(row, LinkColumn(), linked ? _T("1") : _T(""));
	}
}

void CDlgUpdateBox::OnAdd()
{
	// Add a new parameter to the end of the list
	// control
	if (m_capture)
	{
		EndEdit();
	}
	CSymbolField f;
	f.field_default = m_bModule ? _T("") : _T("..");
	f.field_name = "Other";
	f.field_type = always_hidden; // new fields: Never Show
	AddSymbolField(f);
	if (m_bModule)
	{
		// Type the new parameter's name at once
		BeginEdit(m_list.GetItemCount() - 1, 0);
	}
}

void CDlgUpdateBox::OnDelete()
{
	if (m_index >= FixedRows())
	{
		m_list.DeleteItem(m_index);
		m_index = -1;
		m_Delete.EnableWindow(FALSE);
	}
}

void CDlgUpdateBox::OnClickUpdateList(NMHDR* pNMHDR, LRESULT* pResult)
{
	*pResult = 0;
	if (m_destroying)
	{
		return; // the editor is closing (see DestroyInplace)
	}

	// Find out where we clicked...
	const MSG *pMsg = GetCurrentMessage();
	CPoint clk = CPoint(pMsg->pt.x, pMsg->pt.y);

	// If we are already capturing then send this to the
	// capture item...
	if (m_capture)
	{
		// The control BeginEdit opened
		CWnd *pwnd = m_pInplace != NULL ? m_pInplace : &m_edit_control;
		CRect q;
		if (::IsWindow(pwnd->GetSafeHwnd()))
		{
			pwnd->GetWindowRect(q);
		}
		if (::IsWindow(pwnd->GetSafeHwnd()) && q.PtInRect(clk))
		{
			pwnd->PostMessage(WM_LBUTTONDOWN, 0, MAKELPARAM(clk.x,clk.y));
			pwnd->PostMessage(WM_LBUTTONUP, 0, MAKELPARAM(clk.x,clk.y));
			return;
		}
		else
		{
			EndEdit();
		}
	}

	m_list.ScreenToClient(&clk);
	int index = m_list.HitTest(CPoint(5, clk.y));

	// Did we find this item?
	if (index == -1) return;

	// Release any old edit dlg
	if (m_capture)
	{
		EndEdit();
	}

	// Which column did the user click in?
	CRect rect;
	m_list.GetItemRect(index, &rect, LVIR_BOUNDS);
	int x = rect.left;
	int column;
	for (column = 0; column < ColumnCount() - 1; column++)
	{
		x += m_list.GetColumnWidth(column);
		if (clk.x < x)
		{
			break;
		}
	}

	if (column == LinkColumn())
	{
		// The Link tick box: a click toggles it (not the click that only
		// gives the list the focus: NM_CLICK follows that one)
		SelectRow(index);
		if (!m_inSetFocus)
		{
			SetRowLinked(index, !IsRowLinked(index));
		}
		*pResult = 0;
		return;
	}

	BeginEdit(index, column);

	*pResult = 0;
}

void CDlgUpdateBox::SelectRow(int index)
{
	LVITEM item;
	item.mask = LVIF_STATE;
	item.iItem = index;
	item.iSubItem = 0;
	item.state = LVIS_SELECTED | LVIS_FOCUSED;
	item.stateMask = LVIS_SELECTED | LVIS_FOCUSED;
	m_list.SetItem(&item);
	m_index = index;

	// Only the rows after the fixed ones can be deleted...
	m_Delete.EnableWindow(m_index >= FixedRows());
}

// Selects the row and, for an editable cell, opens the edit box (or the
// Display Method list) over it
void CDlgUpdateBox::BeginEdit(int index, int column)
{
	if (m_destroying || m_capture)
	{
		return; // an editor is open or still closing
	}
	SelectRow(index);
	m_column = column;
	if (!IsEditableCell(index, column))
	{
		return;
	}

	// The cell, in dialog coordinates
	m_list.EnsureVisible(index, FALSE);
	CRect r;
	m_list.GetItemRect(index, &r, LVIR_BOUNDS);
	for (int c = 0; c < column; c++)
	{
		r.left += m_list.GetColumnWidth(c);
	}
	r.right = r.left + m_list.GetColumnWidth(column);
	m_list.ClientToScreen(&r);
	ScreenToClient(&r);

	// Get this column's current value
	CString v = m_list.GetItemText(index, column);

	if (column == 1 && !m_bModule)
	{
		// parameter display control (whether to show parameter or not)
		int sel = -1;
		m_capture = TRUE;
		r.bottom = r.bottom + 250;
		m_list_control.Create(WS_CHILD | WS_VISIBLE | WS_BORDER | CBS_DROPDOWNLIST, r, this, 102);
		m_list_control.SetFont(GetFont());

		for (int i = 0; i < last_symbol_field_type; i++)
		{
			m_list_control.AddString(field_types[i]);
			if (v == field_types[i])
			{
				sel = i;
			}
		}
		m_list_control.SetCurSel(sel);
		m_pInplace = &m_list_control;
		m_list_control.SetFocus();
		return;
	}

	if (m_bModule && column != ChoicesColumn())
	{
		// A module's parameter name or value: typed, or picked from the
		// row's choices and what the module libraries already use
		const int row = r.Height();
		r.bottom = r.top + 200;
		m_capture = TRUE;
		m_combo_control.Create(WS_CHILD | WS_VISIBLE | WS_VSCROLL | WS_TABSTOP | CBS_DROPDOWN | CBS_AUTOHSCROLL, r, this,
			IDC_UPDATE_INPLACE_COMBO);
		m_combo_control.SetFont(GetFont());
		m_combo_control.SetItemHeight(-1, max(row - 6, 8)); // about the row's height
		FillSuggestions(index, column);
		m_combo_control.LimitText(255);
		m_combo_control.SetWindowText(v);
		m_combo_control.SetEditSel(0, -1);
		m_pInplace = &m_combo_control;
		m_combo_control.SetFocus();
		return;
	}

	// parameter name, value or choices: the edit control
	DWORD style = WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL;

	m_capture = TRUE;
	m_edit_control.Create(style, r, this, 101);
	m_edit_control.SetLimitText(255);
	m_edit_control.SetFont(GetFont());
	m_edit_control.SetWindowText(v);
	m_edit_control.SetSel(0, v.GetLength());
	m_pInplace = &m_edit_control;
	m_edit_control.SetFocus();
}

static bool ContainsString(const std::vector<CString>& list, const CString& s)
{
	for (size_t i = 0; i < list.size(); i++)
	{
		if (list[i] == s)
		{
			return true;
		}
	}
	return false;
}

static bool LessNoCase(const CString& a, const CString& b)
{
	return a.CompareNoCase(b) < 0;
}

// The drop-down of a module's Parameter (column 0) or Value (column 1)
// cell.  Parameter: the names the module libraries use that this module
// does not have yet.  Value: the row's own choices first, then the values
// the module libraries hold for a parameter of that name.
void CDlgUpdateBox::FillSuggestions(int index, int column)
{
	std::vector<CString> first;
	std::vector<CString> rest;
	if (column == 0)
	{
		for (size_t i = 0; i < m_suggestions.size(); i++)
		{
			const CString& name = m_suggestions[i].first;
			if (name.IsEmpty() || name.Left(2) == _T("$$") || CDrawModuleInfo::IsStandardField(name) || ContainsString(rest, name))
			{
				continue;
			}
			bool used = false;
			for (int row = 0; row < m_list.GetItemCount() && !used; row++)
			{
				used = row != index && m_list.GetItemText(row, 0).CompareNoCase(name) == 0;
			}
			if (!used)
			{
				rest.push_back(name);
			}
		}
	}
	else
	{
		const CString field = m_list.GetItemText(index, 0);
		CDrawModuleInfo::SplitChoices(m_list.GetItemText(index, ChoicesColumn()), first);

		CString owner;
		for (size_t i = 0; i < m_suggestions.size(); i++)
		{
			const CString& name = m_suggestions[i].first;
			std::vector<CString> values;
			if (name.CompareNoCase(field) == 0)
			{
				CString v = m_suggestions[i].second;
				v.Trim();
				values.push_back(v);
			}
			else if (CDrawModuleInfo::IsChoicesAttribute(name, &owner) && owner.CompareNoCase(field) == 0)
			{
				CDrawModuleInfo::SplitChoices(m_suggestions[i].second, values);
			}
			for (size_t v = 0; v < values.size(); v++)
			{
				if (!values[v].IsEmpty() && !ContainsString(first, values[v]) && !ContainsString(rest, values[v]))
				{
					rest.push_back(values[v]);
				}
			}
		}
	}
	std::sort(rest.begin(), rest.end(), LessNoCase);

	m_combo_control.ResetContent();
	for (size_t i = 0; i < first.size(); i++)
	{
		m_combo_control.AddString(first[i]);
	}
	for (size_t i = 0; i < rest.size(); i++)
	{
		m_combo_control.AddString(rest[i]);
	}
}

// Closes the edit box without keeping what was typed
void CDlgUpdateBox::CancelEdit()
{
	if (m_capture)
	{
		m_capture = FALSE;
		DestroyInplace();
	}
}

// The names of the fixed rows cannot be changed
bool CDlgUpdateBox::IsEditableCell(int index, int column) const
{
	return index >= 0 && index < m_list.GetItemCount() && column >= 0 && column < ColumnCount()
		&& column != LinkColumn() // a tick box: clicked, not edited
		&& (column > 0 || index >= FixedRows());
}

// Tab / Shift+Tab: edit the next / previous editable cell, row by row; past
// the last (first) cell the focus leaves the list like any other control
void CDlgUpdateBox::MoveToCell(int index, int column, bool back)
{
	const int columns = ColumnCount();
	const int cells = m_list.GetItemCount() * columns;
	for (int p = index * columns + column + (back ? -1 : 1); p >= 0 && p < cells; p += back ? -1 : 1)
	{
		if (IsEditableCell(p / columns, p % columns))
		{
			BeginEdit(p / columns, p % columns);
			return;
		}
	}
	CWnd* pNext = GetNextDlgTabItem(&m_list, back);
	if (pNext != NULL)
	{
		GotoDlgCtrl(pNext);
	}
}

BOOL CDlgUpdateBox::PreTranslateMessage(MSG* pMsg)
{
	const HWND inplace = m_pInplace != NULL ? m_pInplace->GetSafeHwnd() : NULL;
	if (m_bModule && m_capture && pMsg->message == WM_KEYDOWN && inplace != NULL
		&& (pMsg->hwnd == inplace || ::IsChild(inplace, pMsg->hwnd)))
	{
		if (pMsg->wParam == VK_TAB)
		{
			const int index = m_index;
			const int column = m_column;
			EndEdit();
			MoveToCell(index, column, GetKeyState(VK_SHIFT) < 0);
			return TRUE;
		}
		if (pMsg->wParam == VK_ESCAPE && m_pInplace == &m_combo_control && m_combo_control.GetDroppedState())
		{
			// Esc first closes an open drop-down
			m_combo_control.ShowDropDown(FALSE);
			return TRUE;
		}
		if (pMsg->wParam == VK_ESCAPE)
		{
			// Esc undoes the cell's typing instead of closing the dialog
			CancelEdit();
			m_list.SetFocus();
			return TRUE;
		}
	}
	return CDialog::PreTranslateMessage(pMsg);
}

void CDlgUpdateBox::OnKillfocusEdit()
{
	EndEdit();
}

void CDlgUpdateBox::OnKillfocusList()
{
	// EndEdit();
}

void CDlgUpdateBox::OnKillfocusCombo()
{
	EndEdit();
}

void CDlgUpdateBox::OnSetfocusUpdateList(NMHDR* pNMHDR, LRESULT* pResult)
{
	if (m_destroying)
	{
		// the focus came from the closing editor (see DestroyInplace)
	}
	else if (m_bModule && !m_capture && GetKeyState(VK_TAB) < 0)
	{
		// Tabbed into the list: edit its first cell (Shift+Tab: its last)
		const int last = m_list.GetItemCount() * ColumnCount() - 1;
		if (GetKeyState(VK_SHIFT) < 0)
		{
			MoveToCell((last + 1) / ColumnCount(), 0, true);
		}
		else
		{
			MoveToCell(0, 0, false);
		}
	}
	else if (!m_capture)
	{
		m_inSetFocus = true;
		OnClickUpdateList(pNMHDR, pResult);
		m_inSetFocus = false;
	}

	*pResult = 0;
}

void CDlgUpdateBox::OnDrawItem(int nIDCtl, LPDRAWITEMSTRUCT lpDrawItemStruct)
{
	CDC dc;
	dc.Attach(lpDrawItemStruct->hDC);

	CPen *old_pen;
	CBrush *old_brush;
	CPen select_pen;
	CBrush select_brush;
	COLORREF old_colour;

	if ( (lpDrawItemStruct->itemState & ODS_SELECTED) != 0)
	{
		select_pen.CreatePen(PS_SOLID, 1, GetSysColor(COLOR_HIGHLIGHT));
		select_brush.CreateSolidBrush(GetSysColor(COLOR_HIGHLIGHT));

		old_pen = dc.SelectObject(&select_pen);
		old_brush = dc.SelectObject(&select_brush);

		old_colour = dc.SetTextColor(GetSysColor(COLOR_HIGHLIGHTTEXT));
	}
	else
	{
		old_pen = (CPen *) dc.SelectStockObject(WHITE_PEN);
		old_brush = (CBrush *) dc.SelectStockObject(WHITE_BRUSH);
		old_colour = dc.SetTextColor(RGB(0,0,0));
	}

	dc.Rectangle(&lpDrawItemStruct->rcItem);

	TCHAR buffer[512];
	buffer[0] = 0;
	int left = 0;
	int right = lpDrawItemStruct->rcItem.left;
	for (int column = ColumnCount() - 1; column >= 0; column--)
	{
		right += m_list.GetColumnWidth(column);
	}
	for (int column = ColumnCount() - 1; column >= 0; column--)
	{
		// Create the rectangle to draw into
		left = right - m_list.GetColumnWidth(column);
		CRect r = lpDrawItemStruct->rcItem;
		r.left = left + 2;
		r.right = right;
		// Now draw this item's text
		LVITEM item;
		item.mask = LVIF_TEXT;
		item.iItem = lpDrawItemStruct->itemID;
		item.iSubItem = column;
		item.state = 0;
		item.stateMask = 0;
		item.iImage = 0;
		item.iIndent = 0;
		item.pszText = buffer;
		item.cchTextMax = sizeof (buffer)/sizeof (TCHAR);
		m_list.GetItem(&item);

		if (column == LinkColumn())
		{
			// The Link tick box, centred in its column
			const int size = min(r.Height() - 2, 13);
			CRect box(CPoint((left + right - size) / 2, r.top + (r.Height() - size) / 2), CSize(size, size));
			dc.DrawFrameControl(box, DFC_BUTTON, DFCS_BUTTONCHECK | DFCS_FLAT | (_tcscmp(buffer, _T("1")) == 0 ? DFCS_CHECKED : 0));
			right = left;
			continue;
		}

		dc.DrawText(buffer, &r, DT_LEFT | DT_VCENTER | DT_NOPREFIX);

		right = left;
	}

	dc.SetTextColor(old_colour);
	dc.SelectObject(old_pen);
	dc.SelectObject(old_brush);
	dc.Detach();
}

void CDlgUpdateBox::EndEdit()
{
	// Now end the editing...
	if (m_capture)
	{
		CString v;
		m_capture = FALSE;

		if (m_pInplace != NULL)
		{
			m_pInplace->GetWindowText(v);
		}
		DestroyInplace();
		if (m_column == ChoicesColumn())
		{
			v = CDrawModuleInfo::NormalizeChoices(v);
		}
		else if (m_bModule && m_column == ValueColumn() && v.Find(_T(';')) >= 0)
		{
			// Several values "a; b; c": they are added to the row's
			// choices, and the first is the value (for Name and Type also
			// the name in the library)
			std::vector<CString> values;
			CDrawModuleInfo::SplitChoices(v, values);
			// Linked choices match by position: the existing ones keep
			// theirs, new values go at the end
			const CString old = m_list.GetItemText(m_index, ChoicesColumn());
			std::vector<CString> list;
			CDrawModuleInfo::SplitChoicesByPosition(old, list);
			CString merged = old;
			for (size_t i = 0; i < values.size(); i++)
			{
				if (std::find(list.begin(), list.end(), values[i]) == list.end())
				{
					list.push_back(values[i]);
					merged += _T(";") + values[i];
				}
			}
			m_list.SetItemText(m_index, ChoicesColumn(), CDrawModuleInfo::NormalizeChoices(merged));
			v = values.empty() ? CString() : values[0];
		}
		// .. and re-display...
		LVITEM item;
		item.iItem = m_index;
		item.iSubItem = m_column;
		item.mask = LVIF_TEXT;
		item.pszText = v.GetBuffer(256);
		m_list.SetItem(&item);
		v.ReleaseBuffer();

		// .. if this was the name, then we update the list box...
		if (!m_bModule && m_index == 1 && m_column == 2)
		{
			m_List_Names.DeleteString(m_current_record);
			m_List_Names.InsertString(m_current_record, v);
		}
		// .. linked choices (ticked under Link): the 2nd Name sets the 2nd
		// Partnumber, the 2nd Size, ...
		const bool linked = m_bModule && m_column == ValueColumn() && IsRowLinked(m_index);
		if (linked)
		{
			for (int row = 0; row < m_list.GetItemCount(); row++)
			{
				CString value;
				if (row != m_index && IsRowLinked(row)
					&& CDrawModuleInfo::LinkedChoice(m_list.GetItemText(m_index, ChoicesColumn()), v, m_list.GetItemText(row, ChoicesColumn()), value))
				{
					m_list.SetItemText(row, ValueColumn(), value);
				}
			}
		}
		// .. or the module's library name (from Name and Type)
		if (m_bModule && m_column == ValueColumn() && (m_index == ModuleNameRow || m_index == ModuleTypeRow || linked))
		{
			UpdateModuleLibraryName();
		}
	}

}

CSymbolField CDlgUpdateBox::GetSymbolField(int index)
{
	CSymbolField f;
	LVITEM item;
	item.mask = LVIF_TEXT;
	item.iItem = index;
	item.iSubItem = 0;
	item.cchTextMax = 256;
	item.pszText = f.field_name.GetBuffer(256);
	m_list.GetItem(&item);
	f.field_name.ReleaseBuffer();

	if (m_bModule)
	{
		// Module parameters are never drawn as symbol fields; texts in
		// the module show them through {tokens}
		f.field_type = always_hidden;
	}
	else
	{
		CString ft;
		item.iSubItem = 1;
		item.pszText = ft.GetBuffer(256);
		m_list.GetItem(&item);
		ft.ReleaseBuffer();

		// Perform conversion...
		for (int i = 0; i < last_symbol_field_type; i++)
		{
			if (ft == field_types[i])
			{
				f.field_type = static_cast<SymbolFieldType> (i);
			}
		}
	}

	item.iSubItem = ValueColumn();
	item.pszText = f.field_default.GetBuffer(256);
	m_list.GetItem(&item);
	f.field_default.ReleaseBuffer();

	return f;
}

void CDlgUpdateBox::OnAddName()
{
	// Write back the old data
	UpdateToRecord();

	// Create a new name that is a copy of the current name...
	CLibraryStoreSymbol r = getCurrentRecord();

	r.NameID = (DWORD) -1;
	r.name = "New Symbol";
	m_records.push_back(r);

	// Now update the list box...
	m_List_Names.AddString(r.name);
	m_List_Names.SetCurSel(((int) m_records.size()) - 1);

	m_Delete_Name.EnableWindow(TRUE);
}

void CDlgUpdateBox::OnDeleteName()
{
	// Write back the old data
	UpdateToRecord();

	// Delete the current record
	m_records.erase(m_records.begin() + m_current_record);
	m_List_Names.DeleteString(m_current_record);

	m_Delete_Name.EnableWindow(m_records.size() > 1);

	// .. and reset the pointer
	if (m_current_record > ((unsigned int) m_records.size()) - 1)
	{
		m_current_record = ((unsigned int) m_records.size()) - 1;
	}

	InitFromRecord();

	m_List_Names.SetCurSel(m_current_record);
}

void CDlgUpdateBox::OnSelchangeListNames()
{
	// Write back the old data
	UpdateToRecord();

	// Change the current record to the new selection
	m_current_record = m_List_Names.GetCurSel();

	// Read in the new data
	InitFromRecord();
}
