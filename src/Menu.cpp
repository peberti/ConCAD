/*
 * Project:		TinyCAD program for schematic capture
 *				https://www.tinycad.net
 * Copyright:	© 1994-2004 Matt Pyne
 * License:		Lesser GNU Public License 2.1 (LGPL)
 *				http://www.opensource.org/licenses/lgpl-license.html
 */

#include "stdafx.h"
#include "ConCadView.h"
#include "ConCad.h"
#include "MainFrm.h"
#include "StreamClipboard.h"
#include "DlgAbout.h"
#include "DetailsPropertySheet.h"

// The menu commands!
// NOTE: many menu commands are in-line in main.h


//////// the FILE menu ////////


void CConCadView::OnFileDesign()
{
	CDetailsPropertySheet theDialog(GetDocument(), this);

	if (theDialog.DoModal() == IDOK)
	{
		GetCurrentDocument()->SetModifiedFlag(TRUE);
		GetCurrentDocument()->Invalidate();
	}
}

void CConCadView::OnFileImport()
{
	GetCurrentDocument()->SelectObject(new CDrawEditItem(GetCurrentDocument()));
	GetCurrentDocument()->UnSelect();
	GetCurrentDocument()->Import(TRUE);
}

void CConCadView::OnFilePageSet()
{
	// Get rid of any drawing tool
	GetCurrentDocument()->SelectObject(new CDrawEditItem(GetCurrentDocument()));

	CDlgPageSizeBox theDialog(this, GetCurrentDocument()->GetDetails().GetPageBoundsAsPoint());
	if (theDialog.DoModal() == IDOK)
	{
		GetCurrentDocument()->GetDetails().SetPageBounds(theDialog.GetSize());
		Invalidate();
	}
}

////// The Find Menu //////

extern CDlgERCListBox theERCListBox;

// Find a string in this design
void CConCadView::OnFindFind()
{
	// Get rid of any drawing tool at this moment
	GetCurrentDocument()->SelectObject(new CDrawEditItem(GetCurrentDocument()));

	// Do the dialog
	CDlgFindBox theDialog(this);

	if (theDialog.DoModal() != IDOK) return;

	// Get the string to be found
	CString FindString = theDialog.GetString();

	// Now convert it to lower case only (as this will be a case insensive search)
	FindString.MakeLower();

	// Delete all the errors which are currently in the design
	theERCListBox.Close();
	// GetCurrentDocument()->DeleteErrors();

	CMultiSheetDoc *pDoc = static_cast<CMultiSheetDoc*> (GetDocument());
	theERCListBox.Open(pDoc, NULL);
	int CurrentError = 0;

	// Now look for this string
	CString theFoundString = "";

	for (int i = 0; i < pDoc->GetNumberOfSheets(); i++)
	{
		drawingIterator it = pDoc->GetSheet(i)->GetDrawingBegin();
		while (it != pDoc->GetSheet(i)->GetDrawingEnd())
		{
			CDrawingObject *pointer = *it;

			theFoundString = pointer->Find(FindString);
			if (theFoundString != "")
			{
				// A module's fields are not drawn and have no position:
				// mark one of the module's drawn objects instead
				CDPoint at = pointer->m_point_a;
				if (pointer->GetType() == xModuleInfo && pointer->m_group != 0)
				{
					for (drawingIterator m = pDoc->GetSheet(i)->GetDrawingBegin(); m != pDoc->GetSheet(i)->GetDrawingEnd(); ++m)
					{
						if ((*m)->m_group == pointer->m_group && !(*m)->IsConstruction())
						{
							at = (*m)->m_point_a;
							break;
						}
					}
				}
				theFoundString.Replace(_T("\r\n"), _T(" "));
				theFoundString.Replace(_T("\n"), _T(" "));
				pDoc->GetSheet(i)->Add(new CDrawError(pDoc->GetSheet(i), at, CurrentError++));
				theERCListBox.AddString(pointer->GetName() + _T(": ") + theFoundString);
			}

			++it;
		}
	}

	// Was the string found?
	if (CurrentError == 0)
	{
		Message(IDS_NOFIND);
		theERCListBox.Close();
	}
}

//////// The VIEW menu ////////

void CConCadView::OnViewZoomIn()
{
	//CMenu *pMenu = GetMenu();
	double NewZoom = GetTransform().doubleScale(1.0) * 1.3;
	CPoint p = GetTransform().Scale(MousePosition);

	// Don't reinitalize NewZoom
	// because this will prevent the zoom to ever be 1.0
	// due to 'odd' zoom increments (1.3)
	if (NewZoom < 40)
	{
		SetZoomFactor(NewZoom);
#if 1
		// Keep zoom position at the mouse position
		SetScrollPoint(MousePosition, p);
#else
		// Centre at the mouse position
		SetScrollCentre(MousePosition);
#endif
	}
}

void CConCadView::OnViewZoomOut()
{
	double NewZoom = GetTransform().doubleScale(1.0) / 1.3;
	CPoint p = GetTransform().Scale(MousePosition);

	// Don't reinitalize NewZoom
	// because this will prevent the zoom to ever be 1.0
	// due to 'odd' zoom increments (1.3)
	if (NewZoom > 0.25)
	{
		SetZoomFactor(NewZoom);

		// Always zoom out around the mouse position
		// to make the scroll position more predictable
		SetScrollPoint(MousePosition, p);
	}
}

//////// The TOOLS menu /////////


// Get an object
void CConCadView::OnSelectGet()
{
	CLibraryStoreSymbol *theSymbol = static_cast<CMainFrame*> (AfxGetMainWnd())->GetSelectSymbol();
	if (theSymbol == NULL)
	{
		return;
	}

	// A module is inserted as its objects, like a paste
	if (theSymbol->is_module)
	{
		PlaceModule(theSymbol);
		SetFocus();
		return;
	}

	GetCurrentDocument()->SelectSymbol(theSymbol);

	// Set focus to View so that it will receive keyboard messages.
	SetFocus();
}

//////// The Help Menu ////////

void CConCadView::OnAbout()
{
	CDlgAbout().DoModal();
}

////// The EDIT Menu //////


void CConCadView::OnEditCut()
{
	if (GetCurrentDocument()->GetEdit()->GetType() != xEditItem) return;

	((CDrawEditItem *) GetCurrentDocument()->GetEdit())->ReleaseSelection();
	OnEditCopy();
	GetCurrentDocument()->BeginNewChangeSet();
	GetCurrentDocument()->SelectDelete();
	Invalidate();
}

// Paste...
void CConCadView::OnEditPaste()
{
	OpenClipboard();
	if (IsClipboardAvailable())
	{
		GetCurrentDocument()->BeginNewChangeSet();
		GetCurrentDocument()->SelectObject(new CDrawEditItem(GetCurrentDocument()));

		// Now open the file
		CStreamClipboard stream;

		if (stream.ReadFromClipboard(ClipboardFormat))
		{
			GetCurrentDocument()->SelectObject(NULL);

			if (GetCurrentDocument()->Import(stream))
			{
				GetCurrentDocument()->PostPaste();
				CDrawBlockImport *pImport = new CDrawBlockImport(GetCurrentDocument());
				GetCurrentDocument()->SelectObject(pImport);
				pImport->Import();
			}
			else
			{
				GetCurrentDocument()->SelectObject(new CDrawEditItem(GetCurrentDocument()));
			}
		}

	}
	else if (::IsClipboardFormatAvailable(CF_ENHMETAFILE))
	{
		// It is a meta-file, we paste these as a new type of object
		HENHMETAFILE clipboard_data = (HENHMETAFILE) ::GetClipboardData(CF_ENHMETAFILE);
		CDrawMetaFile *pObject = new CDrawMetaFile(GetCurrentDocument());
		pObject->setMetaFile(clipboard_data);
		GetCurrentDocument()->AddImage(pObject);
	}
	else if (::IsClipboardFormatAvailable(CF_BITMAP))
	{
		// Create a PNG image with this data
		CBitmap bitmap;
		bitmap.Attach((HBITMAP) ::GetClipboardData(CF_BITMAP));

		CDrawMetaFile *pObject = new CDrawMetaFile(GetCurrentDocument());
		if (pObject->setBitmap(bitmap))
		{
			CClientDC dc(this);
			pObject->determineSize(dc);
			GetCurrentDocument()->AddImage(pObject);
		}
	}
	else if (::IsClipboardFormatAvailable(CF_TEXT))
	{
		GetCurrentDocument()->BeginNewChangeSet();
		GetCurrentDocument()->SelectObject(new CDrawEditItem(GetCurrentDocument()));

		// Now open the file
		CStreamClipboard stream;

		if (stream.ReadFromClipboard(CF_TEXT))
		{
			GetCurrentDocument()->SelectObject(NULL);

			if (GetCurrentDocument()->Import(stream))
			{
				GetCurrentDocument()->PostPaste();
				CDrawBlockImport *pImport = new CDrawBlockImport(GetCurrentDocument());
				GetCurrentDocument()->SelectObject(pImport);
				pImport->Import();
			}
			else
			{
				GetCurrentDocument()->SelectObject(new CDrawEditItem(GetCurrentDocument()));
			}
		}

	}
	else
	{
		AfxMessageBox(_T("Cannot paste"));
	}

	CloseClipboard();
}

void CConCadView::OnDestroyClipboard()
{
	CWnd::OnDestroyClipboard();
}

BOOL CConCadView::IsClipboardAvailable()
{
	return ::IsClipboardFormatAvailable(ClipboardFormat);
}

void CConCadView::OnEditDuplicate()
{
	if (GetCurrentDocument()->GetEdit()->GetType() != xEditItem) return;
	OnEditCopy();
	OnEditPaste();
}

void CConCadView::OnEditCopy()
{
	if (GetCurrentDocument()->GetEdit()->GetType() != xEditItem) return;

	if (!GetCurrentDocument()->IsSelected()) return;

	OpenClipboard();
	EmptyClipboard();

	CClientDC ref_dc(this);
	HENHMETAFILE hmeta = GetCurrentDocument()->CreateMetafile(ref_dc, NULL, false);

	if (hmeta)
	{
		SetClipboardData(CF_ENHMETAFILE, hmeta);
	}

	// Save the selected area
	CStreamClipboard stream;
	CXMLWriter xml(&stream);

	GetCurrentDocument()->SaveXML(xml, TRUE, TRUE);

	stream.SaveToClipboard(ClipboardFormat);

	// ... and the texts as plain text, so a copied text can be pasted into
	// a text field (Tool Options, another program); Paste in the drawing
	// still pastes the objects
	CString text;
	if (GetCurrentDocument()->GetSelectedText(text))
	{
		const size_t bytes = (text.GetLength() + 1) * sizeof(TCHAR);
		HGLOBAL h = ::GlobalAlloc(GMEM_MOVEABLE, bytes);
		if (h != NULL)
		{
			memcpy(::GlobalLock(h), (LPCTSTR)text, bytes);
			::GlobalUnlock(h);
			if (::SetClipboardData(CF_UNICODETEXT, h) == NULL)
			{
				::GlobalFree(h);
			}
		}
	}

	CloseClipboard();
}

void CConCadView::OnEditCopyto()
{
	if (GetCurrentDocument()->IsSelected())
	{
		GetCurrentDocument()->Save(TRUE, TRUE);
	}
}

void CConCadView::OnEditSelectAll()
{
	// Get rid of the current editing object
	GetCurrentDocument()->SelectObject(new CDrawEditItem(GetCurrentDocument()));

	GetCurrentDocument()->UnSelect();
	GetCurrentDocument()->SelectAll();
}

void CConCadView::OnEditRotateLeft()
{
	ChangeDir(2);
}

void CConCadView::OnEditRotateRight()
{
	ChangeDir(3);
}

void CConCadView::OnEditFlip()
{
	ChangeDir(4);
}

void CConCadView::OnSelectArc()
{
	g_EditToolBar.m_DrawPolyEdit.SetArcAngle();
	GetCurrentDocument()->SelectObject(new CDrawPolygon(GetCurrentDocument()));
}

void CConCadView::OnSelectPolygon()
{
	g_EditToolBar.m_DrawPolyEdit.SetLineAngle();
	GetCurrentDocument()->SelectObject(new CDrawPolygon(GetCurrentDocument()));
}

void CConCadView::OnSelectHierarchical()
{
	// Drop the current drawing tool
	GetCurrentDocument()->SelectObject(new CDrawEditItem(GetCurrentDocument()));

	// Create a new symbol to work with...
	CDrawHierarchicalSymbol *pSymbol = new CDrawHierarchicalSymbol(GetCurrentDocument());

	if (pSymbol->SelectFile())
	{
		GetCurrentDocument()->SelectObject(pSymbol);
	}
	else
	{
		delete pSymbol;
	}
}

void CConCadView::OnSelectJunction()
{
	if (!GetCurrentDocument()->GetOptions()->GetAutoJunc())
	{
		GetCurrentDocument()->SelectObject(new CDrawJunction(GetCurrentDocument()));
	}
	else
	{
		AfxMessageBox(IDS_NOJUNCTION);
	}
}

