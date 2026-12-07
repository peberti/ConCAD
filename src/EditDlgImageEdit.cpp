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

CEditDlgImageEdit::CEditDlgImageEdit()
{
	m_reading = false;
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
	ShowSize();
}

bool CEditDlgImageEdit::IsShowingThis() const
{
	return g_EditToolBar.m_pCurrentTool == this && GetSafeHwnd() != NULL;
}

CDrawMetaFile *CEditDlgImageEdit::GetImage()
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
		ShowSize();
	}
}

void CEditDlgImageEdit::ShowSize()
{
	CDrawMetaFile *pImage = GetImage();
	if (pImage == NULL)
	{
		return;
	}
	m_reading = true;
	SetDlgItemText(IDC_IMAGE_WIDTH, FormatMM(pImage->GetWidthMM()));
	SetDlgItemText(IDC_IMAGE_HEIGHT, FormatMM(pImage->GetHeightMM()));
	CheckDlgButton(IDC_IMAGE_LOCK, pImage->IsAspectLocked() ? BST_CHECKED : BST_UNCHECKED);
	// SVG pictures always keep their aspect ratio
	GetDlgItem(IDC_IMAGE_LOCK)->EnableWindow(!pImage->IsSvg());
	m_reading = false;
}

// "12.5" or "12,5" (decimal comma), must be > 0
bool CEditDlgImageEdit::ParseMM(const CString &text, double &mm)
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
CString CEditDlgImageEdit::FormatMM(double mm)
{
	CString s;
	s.Format(_T("%.2f"), mm);
	s.TrimRight(_T('0'));
	s.TrimRight(_T('.'));
	return s;
}

void CEditDlgImageEdit::OnOK()
{
	CWnd *pFocus = GetFocus();
	const int id = pFocus != NULL ? pFocus->GetDlgCtrlID() : 0;
	if (id == IDC_IMAGE_WIDTH || id == IDC_IMAGE_HEIGHT)
	{
		Apply(id);
		// Select the value so another one can be typed straight away
		static_cast<CEdit*>(pFocus)->SetSel(0, -1);
	}
}

void CEditDlgImageEdit::OnKillfocusWidth()
{
	Apply(IDC_IMAGE_WIDTH);
}

void CEditDlgImageEdit::OnKillfocusHeight()
{
	Apply(IDC_IMAGE_HEIGHT);
}

// Apply the typed width or height (the other one follows when locked)
void CEditDlgImageEdit::Apply(int changed)
{
	CDrawMetaFile *pImage = GetImage();
	if (m_reading || pImage == NULL)
	{
		return;
	}

	CString text;
	GetDlgItemText(changed, text);
	double mm = 0;
	if (IsReadOnly() || !ParseMM(text, mm))
	{
		ShowSize(); // put back the current value
		return;
	}

	double w = pImage->GetWidthMM();
	double h = pImage->GetHeightMM();
	const double old_w = w, old_h = h;
	if (changed == IDC_IMAGE_WIDTH)
	{
		if (pImage->IsAspectLocked() && w > 0)
		{
			h = h * mm / w;
		}
		w = mm;
	}
	else
	{
		if (pImage->IsAspectLocked() && h > 0)
		{
			w = w * mm / h;
		}
		h = mm;
	}

	if (fabs(w - old_w) > 1e-6 || fabs(h - old_h) > 1e-6)
	{
		m_pDesign->BeginNewChangeSet();
		m_pDesign->MarkChangeForUndo(pImage);
		pImage->SetSizeMM(w, h);
		m_pDesign->SetModifiedFlag(TRUE);
	}
	ShowSize();
}

void CEditDlgImageEdit::OnLock()
{
	CDrawMetaFile *pImage = GetImage();
	if (m_reading || pImage == NULL)
	{
		return;
	}
	const bool lock = IsDlgButtonChecked(IDC_IMAGE_LOCK) == BST_CHECKED;
	if (IsReadOnly())
	{
		ShowSize();
		return;
	}
	if (lock != pImage->IsAspectLocked())
	{
		m_pDesign->BeginNewChangeSet();
		m_pDesign->MarkChangeForUndo(pImage);
		pImage->SetAspectLocked(lock);
		m_pDesign->SetModifiedFlag(TRUE);
	}
}
