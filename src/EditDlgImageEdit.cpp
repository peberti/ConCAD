/*
 * ConCAD: Tool Options panel for a selected image (size in mm, aspect lock)
 * License:		Lesser GNU Public License 2.1 (LGPL)
 */

#include "stdafx.h"
#include "ConCadDoc.h"
#include "EditToolbar.h"
#include "EditDlgImageEdit.h"
#include "Object.h"

extern CEditToolbar g_EditToolBar;

//-------------------------------------------------------------------------
// CRectSizeFields

CRectSizeFields::CRectSizeFields()
{
	m_reading = false;
}

void CRectSizeFields::ShowControls(CDialog &dlg, bool show)
{
	static const int ids[] = { IDC_IMAGE_WIDTH_LABEL, IDC_IMAGE_WIDTH, IDC_IMAGE_HEIGHT_LABEL, IDC_IMAGE_HEIGHT, IDC_IMAGE_LOCK };
	for (int i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i)
	{
		CWnd *pWnd = dlg.GetDlgItem(ids[i]);
		if (pWnd != NULL)
		{
			pWnd->ShowWindow(show ? SW_SHOW : SW_HIDE);
		}
	}
}

void CRectSizeFields::Show(CDialog &dlg, CDrawRectOutline *pObject)
{
	if (pObject == NULL)
	{
		return;
	}
	m_reading = true;
	dlg.SetDlgItemText(IDC_IMAGE_WIDTH, FormatMM(pObject->GetWidthMM()));
	dlg.SetDlgItemText(IDC_IMAGE_HEIGHT, FormatMM(pObject->GetHeightMM()));
	dlg.CheckDlgButton(IDC_IMAGE_LOCK, pObject->IsAspectLocked() ? BST_CHECKED : BST_UNCHECKED);
	// SVG pictures always keep their aspect ratio
	dlg.GetDlgItem(IDC_IMAGE_LOCK)->EnableWindow(pObject->CanUnlockAspect());
	m_reading = false;
}

// "12.5" or "12,5" (decimal comma), must be > 0
bool CRectSizeFields::ParseMM(const CString &text, double &mm)
{
	CString s = text;
	s.Trim();
	s.Replace(_T(','), _T('.'));
	if (s.IsEmpty())
	{
		return false;
	}
	TCHAR *end = NULL;
	mm = _tcstod(s, &end);
	while (end != NULL && *end == _T(' '))
	{
		end++;
	}
	return end != NULL && *end == 0 && mm > 0 && mm < 100000;
}

// Up to two decimals, without trailing zeros
CString CRectSizeFields::FormatMM(double mm)
{
	CString s;
	s.Format(_T("%.2f"), mm);
	s.TrimRight(_T('0'));
	s.TrimRight(_T('.'));
	return s;
}

bool CRectSizeFields::OnOK(CDialog &dlg, CConCadDoc *pDesign, CDrawRectOutline *pObject, bool read_only)
{
	CWnd *pFocus = dlg.GetFocus();
	const int id = pFocus != NULL ? pFocus->GetDlgCtrlID() : 0;
	if (id != IDC_IMAGE_WIDTH && id != IDC_IMAGE_HEIGHT)
	{
		return false;
	}
	Apply(dlg, pDesign, pObject, id, read_only);
	// Select the value so another one can be typed straight away
	static_cast<CEdit*>(pFocus)->SetSel(0, -1);
	return true;
}

void CRectSizeFields::Apply(CDialog &dlg, CConCadDoc *pDesign, CDrawRectOutline *pObject, int changed, bool read_only)
{
	if (m_reading || pObject == NULL || pDesign == NULL)
	{
		return;
	}

	CString text;
	dlg.GetDlgItemText(changed, text);
	double mm = 0;
	if (read_only || !ParseMM(text, mm))
	{
		Show(dlg, pObject); // put back the current value
		return;
	}

	double w = pObject->GetWidthMM();
	double h = pObject->GetHeightMM();
	const double old_w = w, old_h = h;
	if (changed == IDC_IMAGE_WIDTH)
	{
		if (pObject->IsAspectLocked() && w > 0)
		{
			h = h * mm / w;
		}
		w = mm;
	}
	else
	{
		if (pObject->IsAspectLocked() && h > 0)
		{
			w = w * mm / h;
		}
		h = mm;
	}

	if (fabs(w - old_w) > 1e-6 || fabs(h - old_h) > 1e-6)
	{
		pDesign->BeginNewChangeSet();
		pDesign->MarkChangeForUndo(pObject);
		pObject->SetSizeMM(w, h);
		pDesign->SetModifiedFlag(TRUE);
	}
	Show(dlg, pObject);
}

void CRectSizeFields::OnLock(CDialog &dlg, CConCadDoc *pDesign, CDrawRectOutline *pObject, bool read_only)
{
	if (m_reading || pObject == NULL || pDesign == NULL)
	{
		return;
	}
	const bool lock = dlg.IsDlgButtonChecked(IDC_IMAGE_LOCK) == BST_CHECKED;
	if (read_only)
	{
		Show(dlg, pObject);
		return;
	}
	if (lock != pObject->IsAspectLocked())
	{
		pDesign->BeginNewChangeSet();
		pDesign->MarkChangeForUndo(pObject);
		pObject->SetAspectLocked(lock);
		pDesign->SetModifiedFlag(TRUE);
	}
}

//-------------------------------------------------------------------------
// CEditDlgImageEdit

CEditDlgImageEdit::CEditDlgImageEdit()
{
}

void CEditDlgImageEdit::Create()
{
	CDialog::Create(IDD_IMAGE_EDIT, &g_EditToolBar);
}

BEGIN_MESSAGE_MAP(CEditDlgImageEdit, CEditDlg)
	ON_EN_KILLFOCUS(IDC_IMAGE_WIDTH, OnKillfocusWidth)
	ON_EN_KILLFOCUS(IDC_IMAGE_HEIGHT, OnKillfocusHeight)
	ON_BN_CLICKED(IDC_IMAGE_LOCK, OnLock)
END_MESSAGE_MAP()

void CEditDlgImageEdit::Open(CConCadDoc *pDesign, CDrawingObject *pObject)
{
	Show(pDesign, pObject);
	m_size.Show(*this, GetImage());
}

bool CEditDlgImageEdit::IsShowingThis() const
{
	return g_EditToolBar.m_pCurrentTool == this && GetSafeHwnd() != NULL;
}

CDrawRectOutline *CEditDlgImageEdit::GetImage()
{
	CDrawingObject *pObject = getObject();
	if (!IsShowingThis() || m_pDesign == NULL || pObject == NULL || pObject->GetType() != xMetaFile)
	{
		return NULL;
	}
	return static_cast<CDrawMetaFile*>(pObject);
}

void CEditDlgImageEdit::Refresh(CDrawingObject *pObject)
{
	if (IsShowingThis() && getObject() == pObject)
	{
		m_size.Show(*this, GetImage());
	}
}

void CEditDlgImageEdit::OnOK()
{
	m_size.OnOK(*this, m_pDesign, GetImage(), IsReadOnly());
}

void CEditDlgImageEdit::OnKillfocusWidth()
{
	m_size.Apply(*this, m_pDesign, GetImage(), IDC_IMAGE_WIDTH, IsReadOnly());
}

void CEditDlgImageEdit::OnKillfocusHeight()
{
	m_size.Apply(*this, m_pDesign, GetImage(), IDC_IMAGE_HEIGHT, IsReadOnly());
}

void CEditDlgImageEdit::OnLock()
{
	m_size.OnLock(*this, m_pDesign, GetImage(), IsReadOnly());
}
