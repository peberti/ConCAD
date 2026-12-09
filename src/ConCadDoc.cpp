/*
 * Project:		TinyCAD program for schematic capture
 *				https://www.tinycad.net
 * Copyright:	� 1994-2019 Matt Pyne
 * License:		Lesser GNU Public License 2.1 (LGPL)
 *				http://www.opensource.org/licenses/lgpl-license.html
 */

#include "stdafx.h"
#include <algorithm>
#include "ConCad.h"
#include "ConCadDoc.h"
#include "ConCadRegistry.h" 
#include "LineUtils.h"
#include <math.h>
#include "ImagePNG.h"
#include "ConCadMultiDoc.h"
#include "colour.h"
#include "DrawModuleInfo.h"
#include "Net.h"

unsigned int CConCadDoc::s_net_generation = 0;

/////////////////////////////////////////////////////////////////////////////
// CConCadDoc

#if 0
IMPLEMENT_DYNCREATE(CConCadDoc, CDocument)

BEGIN_MESSAGE_MAP(CConCadDoc, CDocument)
//{{AFX_MSG_MAP(CConCadDoc)
// NOTE - the ClassWizard will add and remove mapping macros here.
//    DO NOT EDIT what you see in these blocks of generated code!
//}}AFX_MSG_MAP
END_MESSAGE_MAP()
#endif

/////////////////////////////////////////////////////////////////////////////
// CConCadDoc construction/destruction

CConCadDoc::CConCadDoc(CMultiSheetDoc *pParent)
{

	theOptions.Init(this);

	m_pParent = pParent;
	selectable = NULL;
	m_undo_level = 0;
	m_change_set = FALSE;
	m_InUndoAddAction = FALSE;
	m_DuplicateObjectOnly = FALSE;
	m_open_group = 0;
	m_group_frames_shown = false;
	m_align_anchor = NULL;
	m_net_hl_source = NULL;
	m_net_hl_generation = 0;
	m_net_hl_painted = NULL;
	m_net_hl_pending = false;
	m_net_hl_requested = NULL;
	edit = NULL;
	NameDir = 1;
	PinDir = 1;

	// Configure the transform
	m_Transform.SetZoomFactor(1.0);
	m_Transform.SetOrigin(CDPoint(0, 0));

	// Now select a drawing object
	SelectObject(new CDrawEditItem(this));

	// Attempt to load the defaults for the grid
	m_snap.SetAccurateGrid(CConCadRegistry::GetDouble("GridSpacingF", NormalGrid));
	m_snap.SetGridSnap(CConCadRegistry::GetBool("GridSnap", TRUE));
}

CConCadDoc::~CConCadDoc()
{
	CConCadRegistry::Set("GridSpacingF", m_snap.GetAccurateGrid());
	CConCadRegistry::Set("GridSnap", m_snap.GetGridSnap());

	// Remove any editing tool
	if (edit)
	{
		edit->EndEdit();
		delete edit;
	}

	// Unselect all items
	UnSelect();

	// Now delete the contents of this document
	for (drawingIterator i = GetDrawingBegin(); i != GetDrawingEnd(); i++)
	{
		CDrawingObject *pointer = *i;
		delete pointer;
	}

	m_drawing.clear();

	// Remove the undo/redo list
	m_undo_level = 0;
	FlushRedo();
}

// Iterate through the drawing
drawingIterator CConCadDoc::GetDrawingBegin()
{
	return m_drawing.begin();
}

drawingIterator CConCadDoc::GetDrawingEnd()
{
	return m_drawing.end();
}

/////////////////////////////////////////////////////////////////////////////
// CConCadDoc serialization


BOOL CConCadDoc::Import(CStream& ar, int group)
{
	drawingCollection drawing;

	if (ReadFile(ar, FALSE, drawing))
	{
		if (group != 0)
		{
			SetGroup(drawing, group);
		}
		else
		{
			// A pasted module is a new module, not part of the one it was copied from
			RemapGroups(drawing);
		}

		for (drawingCollection::iterator i = drawing.begin(); i != drawing.end(); i++)
		{
			Add(*i);
		}

		// Now select the objects
		UnSelect();

		for (drawingIterator j = drawing.begin(); j != drawing.end(); j++)
		{
			Select(*j);
		}

		return TRUE;
	}

	return FALSE;
}

/////////////////////////////////////////////////////////////////////////////
// CConCadDoc commands


// Save as a PNG file
void CConCadDoc::SavePNG(const TCHAR *file_name, CDC &ref_dc, int scaling, bool bw, bool rotate)
{
	// Calculate the boundaries
	CDRect rect = CDRect(0, 0, 0, 0);

	if (IsSelected())
	{
		BOOL first = TRUE;

		selectIterator it = GetSelectBegin();
		while (it != GetSelectEnd())
		{
			CDrawingObject *pointer = *it;

			if (first)
			{
				rect.top = pointer->m_point_a.y;
				rect.bottom = pointer->m_point_a.y;
				rect.left = pointer->m_point_a.x;
				rect.right = pointer->m_point_a.x;
				first = FALSE;
			}

			rect.top = min(rect.top,min(pointer->m_point_a.y,pointer->m_point_b.y));
			rect.bottom = max(rect.bottom,max(pointer->m_point_a.y,pointer->m_point_b.y));
			rect.left = min(rect.left,min(pointer->m_point_a.x,pointer->m_point_b.x));
			rect.right = max(rect.right,max(pointer->m_point_a.x,pointer->m_point_b.x));

			++it;
		}
	}
	else
	{
		rect = CDRect(0, 0, GetDetails().m_szPage.cx, GetDetails().m_szPage.cy);
	}

	rect.InflateRect(0, 0, 10, 10);

	// Transform the origin so the design lies at 0,0
	Transform newTransform;
	newTransform.SetOrigin(CDPoint(rect.left, rect.top));

	// Set the scaling
	newTransform.SetZoomFactor(static_cast<double> (scaling) / 100.0);
	rect.right = (rect.right * scaling) / 100;
	rect.bottom = (rect.bottom * scaling) / 100;

	CImagePNG png;

	CBitmap *bitmap = png.CreateImageBitmap(static_cast<int> (rect.Width()), static_cast<int> (rect.Height()), ref_dc, 32);

	CDC bitmap_dc;
	bitmap_dc.CreateCompatibleDC(&ref_dc);
	CBitmap *old_bitmap = bitmap_dc.SelectObject(bitmap);

	bitmap_dc.SelectStockObject(WHITE_BRUSH);
	bitmap_dc.SelectStockObject(WHITE_PEN);
	bitmap_dc.Rectangle(0, 0, static_cast<int> (rect.Width()), static_cast<int> (rect.Height()));

	// Create the DC and render...
	{
		CContext dc(&bitmap_dc, newTransform);
		if (bw)
		{
			dc.SetBlack(TRUE);
		}

		if (IsSelected())
		{
			// Draw just the selected part
			CJunctionUtils j(this);
			for (selectIterator i = GetSelectBegin(); i != GetSelectEnd(); i++)
			{
				j.AddObjectToTodo(*i);
				(*i)->Paint(dc, draw_normal);
			}
			j.PaintJunctions(dc, draw_normal);
		}
		else
		{
			// Draw the whole design into the metafile
			drawingIterator it = GetDrawingBegin();
			while (it != GetDrawingEnd())
			{
				(*it)->Paint(dc, draw_normal);
				++it;
			}

			// Show the design 
			Display(dc);
		}

	}

	bitmap_dc.SelectObject(old_bitmap);

	// Do we rotate?
	if (rotate)
	{
		png.Rotate(ref_dc);
	}

	// ... and save to a png
	png.Save(ref_dc, file_name);
}

// Convert this document into a metafile for pasting into
// other applications
HENHMETAFILE CConCadDoc::CreateMetafile(CDC &ref_dc, const TCHAR *file_name, bool bw)
{
	HDC hdcMeta = NULL;
	CRect rect = CRect(0, 0, 0, 0);
	for (int loop = 0; loop < 2; ++loop)
	{
		// Pass 1: Calculate the boundaries
		// Pass 2: Draw in to the metafile

		Transform newTransform;
		CDC render_dc;

		if (loop == 0)
		{
			render_dc.CreateCompatibleDC(AfxGetMainWnd()->GetDC());
		}
		else
		{
			// Transform the origin so the design lies at 10,10
			newTransform.SetOrigin(CDPoint(rect.left - 10, rect.top - 10));

			rect.InflateRect(10, 10);

			// We hard-code these to make the output the same regardless of monitor
			int iWidthMM = ref_dc.GetDeviceCaps(HORZSIZE);
			int iHeightMM = ref_dc.GetDeviceCaps(VERTSIZE);
			int iWidthPels = ref_dc.GetDeviceCaps(HORZRES);
			int iHeightPels = ref_dc.GetDeviceCaps(VERTRES);

			// Convert client coordinates to .01-mm units. 
			// Use iWidthMM, iWidthPels, iHeightMM, and 
			// iHeightPels to determine the number of 
			// .01-millimeter units per pixel in the x- 
			//  and y-directions. 

			rect.left = (rect.left * iWidthMM * 100) / iWidthPels;
			rect.top = (rect.top * iHeightMM * 100) / iHeightPels;
			rect.right = (rect.right * iWidthMM * 100) / iWidthPels;
			rect.bottom = (rect.bottom * iHeightMM * 100) / iHeightPels;

			// Create the metafile device context. 
			CRect ir(0, 0, static_cast<int> (rect.Width()), static_cast<int> (rect.Height()));
			hdcMeta = CreateEnhMetaFile(ref_dc.m_hDC, file_name, &ir, GetDetails().GetTitle());
			render_dc.Attach(hdcMeta);

			if (!hdcMeta)
			{
				AfxMessageBox(_T("Cannot create enhanced metafile for the copy"));
				return NULL;
			}
		}

		// Now render into this dc
		newTransform.SetZoomFactor(1.0);

		// Create the DC and render...
		{
			CContext dc(&render_dc, newTransform);
			dc.SetBlack(bw);

			if (IsSelected())
			{
				// Draw just the selected part
				CJunctionUtils j(this);
				selectIterator it = GetSelectBegin();
				while (it != GetSelectEnd())
				{
					j.AddObjectToTodo(*it);
					(*it)->Paint(dc, draw_normal);
					++it;
				}
				j.PaintJunctions(dc, draw_normal);
			}
			else
			{
				// Draw the whole design into the metafile
				for (drawingIterator i = GetDrawingBegin(); i != GetDrawingEnd(); i++)
				{
					(*i)->Paint(dc, draw_normal);
				}

				// Show the design details
				Display(dc);
			}

			if (loop == 0)
			{
				if (IsSelected())
				{
					rect = dc.GetDrawingExtent();
				}
				else
				{
					rect = CRect(0, 0, GetDetails().m_szPage.cx, GetDetails().m_szPage.cy);
				}
			}
		}

		if (loop == 1)
		{
			render_dc.Detach();
		}

	}

	return CloseEnhMetaFile(hdcMeta);
}

// Render this sheet onto a printer/PDF DC page.
// The DC must already be inside a StartPage()/EndPage() pair.
// The whole design page is scaled to fit the printable area,
// preserving the aspect ratio and centred on the page.
void CConCadDoc::SavePDFPage(CDC &dc)
{
	// The printable area of the page in device pixels
	double devW = dc.GetDeviceCaps(HORZRES);
	double devH = dc.GetDeviceCaps(VERTRES);

	// The design page size in TinyCAD units
	CPoint page = GetDetails().GetPageBoundsAsPoint();
	double pageW = page.x;
	double pageH = page.y;

	if (pageW <= 0 || pageH <= 0 || devW <= 0 || devH <= 0)
	{
		return;
	}

	// Scale so the whole page fits, keeping the aspect ratio
	double zoom = min(devW / pageW, devH / pageH);

	// Centre the design on the page
	Transform newTransform;
	newTransform.SetZoomFactor(zoom);
	newTransform.SetOriginX(-((devW - pageW * zoom) / 2.0) / zoom);
	newTransform.SetOriginY(-((devH - pageH * zoom) / 2.0) / zoom);

	// Render the whole design and the title block into the page
	CContext dc_context(&dc, newTransform);

	for (drawingIterator i = GetDrawingBegin(); i != GetDrawingEnd(); ++i)
	{
		(*i)->Paint(dc_context, draw_normal);
	}

	// Show the design details (title block); this also refreshes "Sheets N of M"
	Display(dc_context);
}

// Tag all the resources being used by this design
void CConCadDoc::TagAllResources()
{
	for (drawingIterator i = GetDrawingBegin(); i != GetDrawingEnd(); i++)
	{
		(*i)->TagResources();
	}
}

// Remove all errors from this design
void CConCadDoc::DeleteErrors()
{
	// Get rid of any drawing tool
	SelectObject(new CDrawEditItem(this));

	drawingIterator it = GetDrawingBegin();
	//(Don't prefetch GetDrawingEnd here)
	while (it != GetDrawingEnd())
	{
		drawingIterator current = it;
		++it;

		CDrawingObject *pointer = *current;
		if (pointer->GetType() == xError)
		{
			m_drawing.erase(current);
			delete pointer;
			// Reset iterator because it was invalidated
			it = GetDrawingBegin();
		}
	}

	Invalidate();
}

// Is this document editing a library?
bool CConCadDoc::IsLibInUse(CLibraryStore *lib)
{
	return false;
}

BOOL CConCadDoc::IsSelected() const
{
	return m_selected.size() > 0;
}

selectIterator CConCadDoc::GetSelectBegin()
{
	return m_selected.begin();
}

selectIterator CConCadDoc::GetSelectEnd()
{
	return m_selected.end();
}

BOOL CConCadDoc::IsSelected(CDrawingObject * p) const
{
	return m_selected.find(p) != m_selected.end();
}
BOOL CConCadDoc::IsSingleItemSelected() const
{
	return m_selected.size() == 1;
}

CDrawingObject* CConCadDoc::GetSingleSelectedItem()
{
	if (m_selected.size() == 1)
	{
		return * (m_selected.begin());
	}
	else
	{
		return NULL;
	}
}

void CConCadDoc::Add(drawingCollection& drawing)
{
	for (drawingCollection::iterator i = drawing.begin(); i != drawing.end(); ++i)
	{
		(*i)->m_pDesign = this;
		m_drawing.push_back(*i);
	}
}

// Add a new object to this drawing
void CConCadDoc::Add(CDrawingObject *NewObject)
{
	// Is this a valid object?
	if (m_DuplicateObjectOnly || NewObject == NULL) return;

	// Always append to back?
	if (m_InUndoAddAction || NewObject->GetType() == xError)
	{
		// Append to back of list
		m_drawing.push_back(NewObject);
	}
	else
	{

		bool added = false;
		// Insert the object in front of all error objects
		// This is done so that the Undo action will be recorded for this object.
		for (drawingCollection::reverse_iterator rit = m_drawing.rbegin(); rit != m_drawing.rend(); ++rit)
		{
			// skip all xError objects
			if ( (*rit)->GetType() != xError)
			{
				// convert reverse iterator back to normal iterator
				drawingCollection::iterator it = rit.base();
				// Insert the object in the linked list
				m_drawing.insert(it, NewObject);
				added = true;
				break;
			}
		}

		// in case the list is empty or contains only xError objects...
		if (!added)
		{
			// Append to front of list
			m_drawing.insert(m_drawing.begin(), NewObject);
		}
	}

	// Store object and set the dirty flag
	if (NewObject->GetType() != xError)
	{
		if (!m_InUndoAddAction)
		{
			// Objects added while a module is open for editing join it
			if (m_open_group != 0 && NewObject->m_group == 0)
			{
				NewObject->m_group = m_open_group;
			}
			MarkAdditionForUndo(NewObject);
			SetModifiedFlag(TRUE);
		}
	}
}

void CConCadDoc::BeginNewChangeSet()
{
	m_change_set = TRUE;
}

// Flush the Redo Buffer
void CConCadDoc::FlushRedo()
{
	for (unsigned int i = m_undo_level; i < m_undo.size(); i++)
	{
		CDocUndoSet &s = m_undo[i];
		CDocUndoSet::actionCollection::iterator act_it = s.m_actions.begin();

		while (act_it != s.m_actions.end())
		{
			delete (*act_it).m_object;
			++act_it;
		}

		s.m_actions.resize(0);
	}

	m_undo.resize(m_undo_level + 1);
}

// Undo the last action
void CConCadDoc::Undo(BOOL SingleLevel)
{
	++s_net_generation;
	SetSelectable(NULL);
	BOOL action_taken = FALSE;

	m_InUndoAddAction = 1;

	// Is this possible?
	while (CanUndo() && !action_taken)
	{
		if (SingleLevel)
		{
			action_taken = TRUE;
		}
		// Re-apply all of the changes we have done at this level
		CDocUndoSet &s = m_undo[m_undo_level];

		if (s.m_dirty == 2)
		{
			m_pParent->CDocument::SetModifiedFlag(FALSE);
			m_undo_level--;
			continue;
		}

		// Copy dirty flag to Document modified flag
		BOOL dirty = m_pParent->CDocument::IsModified();
		m_pParent->CDocument::SetModifiedFlag(s.m_dirty);
		s.m_dirty = (BYTE) dirty;

		// Go through the list of action and undo each one in the reverse
		// order that they were applied
		CDocUndoSet::actionCollection::reverse_iterator act_it = s.m_actions.rbegin();

		while (act_it != s.m_actions.rend())
		{
			CDocUndoSet::CDocUndoAction &act = *act_it;

			// Look up this item from the index...
			drawingCollection::iterator it = m_drawing.begin();
			drawingCollection::iterator itEnd = m_drawing.end();
			int index = act.m_index;
			while (index > 0 && it != itEnd)
			{
				++it;
				--index;
			}

			if (it != itEnd)
			{
				// Remove old object
				(*it)->Display();
			}
			act.m_object->Display();

			switch (act.m_action)
			{
				case CDocUndoSet::Deletion:
				{
					CDrawingObject *obj = Dup(act.m_object);
					// We must re-insert the deleted objects
					m_drawing.insert(it, obj);
					obj->NotifyEdit(CDocUndoSet::Addition);
					action_taken = TRUE;
				}
					break;
				case CDocUndoSet::Addition:
					// We must remove the additions
					if (it != itEnd)
					{
						CDrawingObject *obj = *it;
						obj->NotifyEdit(CDocUndoSet::Deletion);
						delete *it;
						m_drawing.erase(it);
					}
					action_taken = TRUE;
					break;
				case CDocUndoSet::Change:
					// We convert the old objects into the new objects...
					if (it != itEnd)
					{
						// Keep a copy for the redo...
						CDrawingObject *copy = Dup(*it);
						delete *it;

						copy->Display();
						*it = act.m_object;
						(*it)->NotifyEdit(CDocUndoSet::Change);

						// Action taken when object contents differs
						if (*act.m_object != *copy)
						{
							action_taken = TRUE;
						}

						act.m_object = copy;
					}
					break;
			}

			++act_it;
		}

		m_undo_level--;
	}

	// Update the GUI
	ShowModifiedFlag();

	m_InUndoAddAction = 0;
}

// Redo the last action
void CConCadDoc::Redo()
{
	++s_net_generation;
	SetSelectable(NULL);
	BOOL action_taken = FALSE;

	m_InUndoAddAction = 1;

	// Is this possible?
	while (CanRedo())
	{
		m_undo_level++;

		// Re-apply all of the changes we have done at this level
		CDocUndoSet &s = m_undo[m_undo_level];

		// Is this a document-saved action?
		if (s.m_dirty == 2)
		{
			m_pParent->CDocument::SetModifiedFlag(FALSE);
			if (!action_taken)
			{
				continue;
			}
			// Stop at this undo level
			break;
		}

		if (action_taken)
		{
			m_undo_level--;
			break;
		}

		// Copy dirty flag to Document modified flag
		BOOL dirty = m_pParent->CDocument::IsModified();
		m_pParent->CDocument::SetModifiedFlag(s.m_dirty);
		s.m_dirty = (BYTE) dirty;

		// Go through the list of action and redo each one 
		//
		CDocUndoSet::actionCollection::iterator act_it = s.m_actions.begin();

		while (act_it != s.m_actions.end())
		{
			CDocUndoSet::CDocUndoAction &act = *act_it;

			// Look up this item from the index...
			drawingCollection::iterator it = m_drawing.begin();
			drawingCollection::iterator itEnd = m_drawing.end();
			int index = act.m_index;
			while (index > 0 && it != itEnd)
			{
				++it;
				--index;
			}

			if (it != itEnd)
			{
				(*it)->Display();
			}
			act.m_object->Display();

			switch (act.m_action)
			{
				case CDocUndoSet::Deletion:
					// We must re-delete the deleted objects
					if (it != itEnd)
					{
						CDrawingObject *obj = *it;
						obj->NotifyEdit(CDocUndoSet::Deletion);
						delete *it;
						m_drawing.erase(it);
					}
					action_taken = TRUE;
					break;
				case CDocUndoSet::Addition:
				{
					CDrawingObject *obj = Dup(act.m_object);
					// We must re-insert the additions
					m_drawing.insert(it, obj);
					obj->NotifyEdit(CDocUndoSet::Addition);
					action_taken = TRUE;
				}
					break;
				case CDocUndoSet::Change:
					// We convert the old objects into the new objects...
					if (it != itEnd)
					{
						// Keep a copy for the redo...
						CDrawingObject *copy = Dup(*it);
						delete *it;

						copy->Display();
						*it = act.m_object;
						(*it)->NotifyEdit(CDocUndoSet::Change);

						// Action taken when object contents differs
						if (*act.m_object != *copy)
						{
							action_taken = TRUE;
						}

						act.m_object = copy;
					}
					break;
			}

			++act_it;
		}
	}

	// Update the GUI
	ShowModifiedFlag();

	m_InUndoAddAction = 0;
}

// Make a duplicate of an object..
CDrawingObject* CConCadDoc::Dup(CDrawingObject *p)
{
	// Now make a duplicate for the Undo/Redo list
	// Don't actualy store the object
	m_DuplicateObjectOnly = TRUE;
	CDrawingObject *pNewObject = p->Store();
	m_DuplicateObjectOnly = FALSE;
	return pNewObject;
}

void CConCadDoc::AddUndoAction(CDocUndoSet::action action, CDrawingObject *index_object)
{
	++s_net_generation; // nets may change

	// Don't store Error objects
	if (index_object && index_object->GetType() == xError)
	{
		return;
	}

	// Look up this index...
	int index = 0;
	if (index_object)
	{
		drawingIterator it = GetDrawingBegin();
		drawingIterator itEnd = GetDrawingEnd();
		while (it != itEnd)
		{
			// No undo action possible for indexes higher than any Error object.
			// This is because error objects will be deleted from the drawing
			// which would cause higher index numbers in the UndoSet to become invalid.
			if ( (*it)->GetType() == xError)
			{
				return;
			}

			if (*it == index_object)
			{
				break;
			}

			++it;
			++index;
		}
	}

	m_InUndoAddAction++;

	// Do we need to increment the undo level?
	if (m_change_set || index_object == NULL || m_undo.size() == 0)
	{
		m_change_set = FALSE;
		// Increment the Undo position...
		m_undo_level++;
		FlushRedo();

		if (m_undo_level >= m_undo.size())
		{
			m_undo.resize(m_undo_level + 1);
		}

		CDocUndoSet &s = m_undo[m_undo_level];
		BOOL dirty = m_pParent->CDocument::IsModified();
		s.m_dirty = (BYTE) dirty;
		if (action == CDocUndoSet::Addition || action == CDocUndoSet::Deletion)
		{
			m_pParent->CDocument::SetModifiedFlag(TRUE);
		}
		else
		{
			if (index_object == NULL)
			{
				// Indicate this is a document-saved action
				s.m_dirty = 2;
				m_change_set = TRUE;
				m_InUndoAddAction--;

				// Update the GUI
				ShowModifiedFlag();
				// Nothing more to do here
				return;
			}

			m_pParent->CDocument::SetModifiedFlag(IsModified());
		}

		// Update the GUI
		ShowModifiedFlag();
	}

	index_object->NotifyEdit(action);

	CDocUndoSet &s = m_undo[m_undo_level];

	// Now add this to the back of the undo action list
	CDocUndoSet::CDocUndoAction act;
	act.m_action = action;
	act.m_index = index;
	act.m_object = Dup(index_object);

	s.m_actions.push_back(act);

	m_InUndoAddAction--;
}

void CConCadDoc::MarkDeleteForUndo(CDrawingObject *pObject)
{
	AddUndoAction(CDocUndoSet::Deletion, pObject);
}

void CConCadDoc::MarkAdditionForUndo(CDrawingObject *pObject)
{
	AddUndoAction(CDocUndoSet::Addition, pObject);
}

void CConCadDoc::MarkDocSavedForUndo()
{
	AddUndoAction(CDocUndoSet::Change, NULL);
}

void CConCadDoc::MarkChangeForUndo(CDrawingObject* pObject)
{
	AddUndoAction(CDocUndoSet::Change, pObject);
}

void CConCadDoc::MarkSelectChangeForUndo()
{
	selectIterator it = GetSelectBegin();
	while (it != GetSelectEnd())
	{
		MarkChangeForUndo(*it);
		++it;
	}

}

// Real Undo action available
BOOL CConCadDoc::IsModified()
{
	if (m_pParent->CDocument::IsModified())
	{
		return TRUE;
	}

	BOOL action_taken = FALSE;
	unsigned int undo_level = m_undo_level;

	// Is this possible?
	while (undo_level > 0 && !action_taken)
	{
		// Re-apply all of the changes we have done at this level
		CDocUndoSet &s = m_undo[undo_level];
		if (s.m_dirty == 2) return FALSE;

		if (s.m_dirty)
		{
			action_taken = TRUE;
			break;
		}

		// Go through the list of action and undo each one in the reverse
		// order that they were applied
		CDocUndoSet::actionCollection::reverse_iterator act_it = s.m_actions.rbegin();

		while (act_it != s.m_actions.rend())
		{
			CDocUndoSet::CDocUndoAction &act = *act_it;

			// Look up this item from the index...
			drawingCollection::iterator it = m_drawing.begin();
			drawingCollection::iterator itEnd = m_drawing.end();
			int index = act.m_index;
			while (index > 0 && it != itEnd)
			{
				++it;
				--index;
			}

			switch (act.m_action)
			{
				case CDocUndoSet::Deletion:
					action_taken = TRUE;
					break;

				case CDocUndoSet::Addition:
					action_taken = TRUE;
					break;

				case CDocUndoSet::Change:

					if (it != itEnd)
					{
						// Action taken when object contents differs
						//CDrawingObject *copy = *it;
						if (*act.m_object != **it)
						{
							action_taken = TRUE;
						}
					}
					break;
			}

			++act_it;
		}

		undo_level--;
	}

	return action_taken;
}

// The object selection functions
// This selects objects in a box
// (We don't select construction objects)
void CConCadDoc::Select(CDPoint p1, CDPoint p2)
{
	double left = min(p1.x,p2.x);
	double right = max(p1.x,p2.x);
	double top = min(p1.y,p2.y);
	double bottom = max(p1.y,p2.y);

	// Right-to-Left selects only completely surrounded objects
	BOOL lefttoright = (p1.x < p2.x);

	//UnSelect();

	drawingIterator it = GetDrawingBegin();
	drawingIterator itEnd = GetDrawingEnd();
	while (it != itEnd)
	{
		CDrawingObject *obj = *it;

		if ( (lefttoright ? obj->IsInside(left,right,top,bottom) :
		                    obj->IsCompletelyInside(left,right,top,bottom)) 
			&& 
			(obj->GetType() != xJunction || !GetOption().GetAutoJunc() ) )
		{
			obj->Display();
			Select(obj);
		}

		++it;
	}

	SelectWholeGroups();
}

// Select an object
void CConCadDoc::Select(CDrawingObject *obj)
{
	m_selected.insert(obj);
}

// Unselect a single object
void CConCadDoc::UnSelect(CDrawingObject *p)
{
	selectIterator it = m_selected.find(p);
	if (it != m_selected.end())
	{
		m_selected.erase(it);
	}
	if (p == m_align_anchor)
	{
		m_align_anchor = NULL;
	}
}

// Unselect the objects
void CConCadDoc::UnSelect()
{
	// Get rid of any currently selected objects
	selectIterator it = GetSelectBegin();
	while (it != GetSelectEnd())
	{
		(*it)->Display();
		++it;
	}

	m_selected.erase(m_selected.begin(), m_selected.end());
	m_align_anchor = NULL;
}

// Change the Z-order of the selected objects
void CConCadDoc::BringToFront()
{
	if (!IsSelected()) return;

	drawingCollection selectedObjects;
	drawingIterator it = GetDrawingBegin();
	//(Don't prefetch GetDrawingEnd here)
	while (it != GetDrawingEnd())
	{
		drawingIterator current = it;
		++it;

		CDrawingObject *pointer = *current;
		if (IsSelected(pointer))
		{
			MarkDeleteForUndo(pointer);
			m_drawing.erase(current);
			selectedObjects.push_back(pointer);
			// Reset iterator because it was invalidated
			it = GetDrawingBegin();
		}
	}

	// Now push them back on (in the right order)
	drawingCollection::iterator itx = selectedObjects.begin();
	while (itx != selectedObjects.end())
	{
		m_drawing.push_back(*itx);
		MarkAdditionForUndo(*itx);
		(*itx)->Display();
		++itx;
	}

}

BOOL CConCadDoc::IsInDrawing(CDrawingObject *obj)
{
	drawingIterator it = GetDrawingBegin();
	drawingIterator itEnd = GetDrawingEnd();
	while (it != itEnd)
	{
		if (obj == *it)
		{
			return TRUE;
		}
		++it;
	}

	return FALSE;
}

// Change the Z-order of the selected objects
void CConCadDoc::SendToBack()
{
	if (!IsSelected()) return;

	drawingCollection selectedObjects;
	drawingIterator it = GetDrawingBegin();
	//(Don't prefetch GetDrawingEnd here)
	while (it != GetDrawingEnd())
	{
		drawingIterator current = it;
		++it;

		CDrawingObject *pointer = *current;
		if (IsSelected(pointer))
		{
			MarkDeleteForUndo(pointer);
			m_drawing.erase(current);
			selectedObjects.push_back(pointer);
			// Reset iterator because it was invalidated
			it = GetDrawingBegin();
		}
	}

	// Now re-insert them at the front
	m_drawing.insert(m_drawing.begin(), selectedObjects.begin(), selectedObjects.end());
}

// The area an object covers, for the z-order step
static CDRect ZOrderBox(CDrawingObject* obj)
{
	CDRect r(min(obj->m_point_a.x, obj->m_point_b.x), min(obj->m_point_a.y, obj->m_point_b.y),
		max(obj->m_point_a.x, obj->m_point_b.x), max(obj->m_point_a.y, obj->m_point_b.y));
	return r;
}

static bool ZOrderOverlaps(const CDRect& a, const CDRect& b)
{
	return a.left <= b.right && b.left <= a.right && a.top <= b.bottom && b.top <= a.bottom;
}

bool CConCadDoc::ZOrderStep(bool forward)
{
	if (!IsSelected())
	{
		return false;
	}

	// The selected objects (in drawing order) and where the first / last is
	std::vector<CDrawingObject*> sel;
	std::vector<CDRect> boxes;
	drawingIterator first = m_drawing.end(), last = m_drawing.end();
	for (drawingIterator it = m_drawing.begin(); it != m_drawing.end(); ++it)
	{
		if (IsSelected(*it))
		{
			sel.push_back(*it);
			boxes.push_back(ZOrderBox(*it));
			if (first == m_drawing.end())
			{
				first = it;
			}
			last = it;
		}
	}
	if (sel.empty())
	{
		return false;
	}

	// The next unselected object above the topmost selected one (below the
	// lowest) that overlaps one of them
	CDrawingObject* target = NULL;
	if (forward)
	{
		drawingIterator it = last;
		for (++it; it != m_drawing.end() && target == NULL; ++it)
		{
			const CDRect r = ZOrderBox(*it);
			for (size_t i = 0; i < boxes.size() && target == NULL; i++)
			{
				if (!IsSelected(*it) && (*it)->GetType() != xModuleInfo && ZOrderOverlaps(r, boxes[i]))
				{
					target = *it;
				}
			}
		}
	}
	else
	{
		drawingIterator it = first;
		while (it != m_drawing.begin() && target == NULL)
		{
			--it;
			const CDRect r = ZOrderBox(*it);
			for (size_t i = 0; i < boxes.size() && target == NULL; i++)
			{
				if (!IsSelected(*it) && (*it)->GetType() != xModuleInfo && ZOrderOverlaps(r, boxes[i]))
				{
					target = *it;
				}
			}
		}
	}
	if (target == NULL)
	{
		return false;
	}

	// Take the selection out and put it back just above / below the target
	// (keeping its own order); undo restores the old positions
	BeginNewChangeSet();
	for (size_t i = 0; i < sel.size(); i++)
	{
		MarkDeleteForUndo(sel[i]);
		m_drawing.remove(sel[i]);
	}
	drawingIterator pos = std::find(m_drawing.begin(), m_drawing.end(), target);
	if (forward)
	{
		++pos;
	}
	for (size_t i = 0; i < sel.size(); i++)
	{
		m_drawing.insert(pos, sel[i]);
		MarkAdditionForUndo(sel[i]);
		sel[i]->Display();
	}
	SetModifiedFlag(TRUE);
	Invalidate();
	return true;
}

// One thing to align: a selected object, or all of a selected group
struct CAlignItem
{
	int group;
	std::vector<CDrawingObject*> objects;
	CDRect box;
	bool hasBox;
	CDPoint shift;
};

// Wires and the like are not aligned themselves; they follow the items
static bool IsAlignObject(CDrawingObject* obj)
{
	switch (obj->GetType())
	{
		case xWire:
		case xBus:
		case xCable:
		case xJunction:
		case xNoConnect:
		case xBusSlash:
		case xModuleInfo:
		case xRuler:
			return false;
		default:
			return true;
	}
}

static void GetAlignItems(CConCadDoc* pDoc, std::vector<CAlignItem>& items)
{
	items.clear();
	for (drawingIterator it = pDoc->GetDrawingBegin(); it != pDoc->GetDrawingEnd(); ++it)
	{
		CDrawingObject* obj = *it;
		if (!pDoc->IsSelected(obj))
		{
			continue;
		}
		// Inside the group being edited the objects are separate items
		const int group = obj->m_group == pDoc->GetOpenGroup() ? 0 : obj->m_group;
		CAlignItem* pItem = NULL;
		if (group != 0)
		{
			for (size_t i = 0; i < items.size() && pItem == NULL; i++)
			{
				if (items[i].group == group)
				{
					pItem = &items[i];
				}
			}
		}
		else if (!IsAlignObject(obj))
		{
			continue;
		}
		if (pItem == NULL)
		{
			CAlignItem item;
			item.group = group;
			item.hasBox = false;
			items.push_back(item);
			pItem = &items.back();
		}
		pItem->objects.push_back(obj);
		// A module's box is all of its objects (as its frame)
		if (obj->GetType() != xModuleInfo && (group != 0 || IsAlignObject(obj)))
		{
			CDRect box(obj->m_point_a.x, obj->m_point_a.y, obj->m_point_b.x, obj->m_point_b.y);
			box.NormalizeRect();
			if (!pItem->hasBox)
			{
				pItem->box = box;
				pItem->hasBox = true;
			}
			else
			{
				pItem->box.left = min(pItem->box.left, box.left);
				pItem->box.top = min(pItem->box.top, box.top);
				pItem->box.right = max(pItem->box.right, box.right);
				pItem->box.bottom = max(pItem->box.bottom, box.bottom);
			}
		}
	}
	for (size_t i = items.size(); i-- > 0;)
	{
		if (!items[i].hasBox)
		{
			items.erase(items.begin() + i);
		}
	}
}

// The item that holds the anchor object (-1 = none)
static int FindAnchorItem(const std::vector<CAlignItem>& items, CDrawingObject* anchor)
{
	if (anchor == NULL)
	{
		return -1;
	}
	for (size_t i = 0; i < items.size(); i++)
	{
		for (size_t j = 0; j < items[i].objects.size(); j++)
		{
			if (items[i].objects[j] == anchor)
			{
				return (int)i;
			}
		}
	}
	return -1;
}

void CConCadDoc::SetAlignAnchor(CDrawingObject *obj)
{
	if (obj != m_align_anchor)
	{
		m_align_anchor = obj;
		Invalidate();
	}
}

void CConCadDoc::KeepFirstAsAnchor(CDrawingObject *added)
{
	if (GetAlignAnchor() != NULL)
	{
		return;
	}
	std::vector<CAlignItem> items;
	GetAlignItems(this, items);
	if (items.empty())
	{
		if (added != NULL && !IsSelected())
		{
			SetAlignAnchor(added);
		}
	}
	else if (items.size() == 1)
	{
		SetAlignAnchor(items[0].objects[0]);
	}
}

CDrawingObject* CConCadDoc::GetAlignAnchor() const
{
	return m_align_anchor != NULL && IsSelected(m_align_anchor) ? m_align_anchor : NULL;
}

// The anchor gets a thicker frame, while there is something to align it with
void CConCadDoc::PaintAlignAnchor(CContext &dc)
{
	CDrawingObject *anchor = GetAlignAnchor();
	if (anchor == NULL)
	{
		return;
	}
	std::vector<CAlignItem> items;
	GetAlignItems(this, items);
	const int i = FindAnchorItem(items, anchor);
	if (items.size() >= 2 && i >= 0)
	{
		dc.PaintAnchorFrame(items[i].box);
	}
}

int CConCadDoc::CountAlignItems()
{
	if (!IsSelected())
	{
		return 0;
	}
	std::vector<CAlignItem> items;
	GetAlignItems(this, items);
	return (int)items.size();
}

static bool LessCenterX(const CAlignItem* a, const CAlignItem* b)
{
	return a->box.left + a->box.right < b->box.left + b->box.right;
}

static bool LessCenterY(const CAlignItem* a, const CAlignItem* b)
{
	return a->box.top + a->box.bottom < b->box.top + b->box.bottom;
}

void CConCadDoc::AlignSelection(AlignMode mode)
{
	CDrawingObject *anchor = GetAlignAnchor();
	std::vector<CAlignItem> items;
	GetAlignItems(this, items);
	const bool distribute = mode == DistributeH || mode == DistributeV;
	if (items.size() < (distribute ? 3u : 2u))
	{
		return;
	}

	// The box around all items
	CDRect all = items[0].box;
	for (size_t i = 1; i < items.size(); i++)
	{
		all.left = min(all.left, items[i].box.left);
		all.top = min(all.top, items[i].box.top);
		all.right = max(all.right, items[i].box.right);
		all.bottom = max(all.bottom, items[i].box.bottom);
	}

	// With an anchor (the selected object clicked last) the others line up
	// with it instead of with the outermost item
	const int anchor_item = FindAnchorItem(items, anchor);
	if (anchor_item >= 0)
	{
		all = items[anchor_item].box;
	}

	for (size_t i = 0; i < items.size(); i++)
	{
		const CDRect& b = items[i].box;
		CDPoint& r = items[i].shift;
		r = CDPoint(0, 0);
		switch (mode)
		{
			case AlignLeft:
				r.x = all.left - b.left;
				break;
			case AlignRight:
				r.x = all.right - b.right;
				break;
			case AlignHCenter:
				r.x = (all.left + all.right) / 2 - (b.left + b.right) / 2;
				break;
			case AlignTop:
				r.y = all.top - b.top;
				break;
			case AlignBottom:
				r.y = all.bottom - b.bottom;
				break;
			case AlignVCenter:
				r.y = (all.top + all.bottom) / 2 - (b.top + b.bottom) / 2;
				break;
			default:
				break;
		}
	}

	// Distribute: the first and last stay, the others get equal gaps
	if (distribute)
	{
		const bool horiz = mode == DistributeH;
		std::vector<CAlignItem*> order;
		for (size_t i = 0; i < items.size(); i++)
		{
			order.push_back(&items[i]);
		}
		std::sort(order.begin(), order.end(), horiz ? LessCenterX : LessCenterY);
		double sizes = 0;
		for (size_t i = 0; i < order.size(); i++)
		{
			sizes += horiz ? order[i]->box.Width() : order[i]->box.Height();
		}
		const CDRect& first = order.front()->box;
		const CDRect& last = order.back()->box;
		const double span = horiz ? last.right - first.left : last.bottom - first.top;
		const double gap = (span - sizes) / (order.size() - 1);
		double pos = (horiz ? first.right : first.bottom) + gap;
		for (size_t i = 1; i + 1 < order.size(); i++)
		{
			const CDRect& b = order[i]->box;
			if (horiz)
			{
				order[i]->shift.x = pos - b.left;
				pos += b.Width() + gap;
			}
			else
			{
				order[i]->shift.y = pos - b.top;
				pos += b.Height() + gap;
			}
		}
	}

	// With snap to grid the moves are whole grid steps, so pins stay on
	// the grid
	if (m_snap.GetGridSnap())
	{
		const double grid = m_snap.GetGrid();
		for (size_t i = 0; i < items.size(); i++)
		{
			items[i].shift.x = floor(items[i].shift.x / grid + 0.5) * grid;
			items[i].shift.y = floor(items[i].shift.y / grid + 0.5) * grid;
		}
	}

	// Move each item like a drag, so the wires attached to it follow
	std::vector<CDrawingObject*> selection(m_selected.begin(), m_selected.end());
	SelectObject(new CDrawEditItem(this));
	BeginNewChangeSet();
	for (size_t i = 0; i < items.size(); i++)
	{
		const CDPoint r = items[i].shift;
		if (r == CDPoint(0, 0))
		{
			continue;
		}
		UnSelect();
		for (size_t j = 0; j < items[i].objects.size(); j++)
		{
			if (IsInDrawing(items[i].objects[j]))
			{
				Select(items[i].objects[j]);
			}
		}
		CDragUtils drag(this);
		drag.Begin(CDPoint(items[i].box.left, items[i].box.top), CDPoint(items[i].box.right, items[i].box.bottom));
		if (GetOptions()->GetAutoDrag())
		{
			drag.Drag(r);
		}
		else
		{
			drag.Move(r);
		}
		drag.End(false);
	}

	// Select the same objects again (the ones still there)
	UnSelect();
	for (size_t i = 0; i < selection.size(); i++)
	{
		if (IsInDrawing(selection[i]))
		{
			Select(selection[i]);
		}
	}
	if (anchor != NULL && IsSelected(anchor))
	{
		m_align_anchor = anchor;
	}
	SetModifiedFlag(TRUE);
	Invalidate();
}

// Remove an item from the drawing...
void CConCadDoc::Delete(drawingIterator it)
{
	CDrawingObject *pointer = *it;

	pointer->Display();
	if (pointer == GetSelectable())
	{
		SetSelectable(NULL);
	}
	UnSelect(pointer);

	MarkDeleteForUndo(*it);
	delete *it;
	m_drawing.erase(it);

	SetModifiedFlag(TRUE);
}

// Remove an item from the drawing...
void CConCadDoc::Delete(CDrawingObject *p)
{
	drawingIterator it = GetDrawingBegin();
	//(Don't prefetch GetDrawingEnd here)
	while (it != GetDrawingEnd())
	{
		drawingIterator current = it;

		CDrawingObject *pointer = *current;
		if (pointer == p)
		{
			Delete(current);
			break;
		}

		++it;
	}
}

// Delete the selected objects!
void CConCadDoc::SelectDelete()
{
	if (!IsSelected()) return;

	CJunctionUtils j(this);

	drawingIterator it = GetDrawingBegin();
	//(Don't prefetch GetDrawingEnd here)
	while (it != GetDrawingEnd())
	{
		drawingIterator current = it;
		++it;

		CDrawingObject *pointer = *current;
		if (IsSelected(pointer))
		{
			if (pointer == GetSelectable())
			{
				SetSelectable(NULL);
			}

			j.AddObjectToTodo(pointer);
			MarkDeleteForUndo(pointer);
			m_drawing.erase(current);
			pointer->Display();
			delete pointer;
			// Reset iterator because it was invalidated
			it = GetDrawingBegin();
		}
	}

	m_selected.erase(m_selected.begin(), m_selected.end());

	// ... and perform the junction requirements...
	j.CheckTodoList(true);

	SetModifiedFlag(TRUE);
}

// Place the Selected objects into the Undo List in the original position
void CConCadDoc::SelectUndoMove(CDPoint r)
{

	if (!IsSelected()) return;

	selectIterator it = GetSelectBegin();
	while (it != GetSelectEnd())
	{
		CDrawingObject *obj = *it;

		// Now move the object
		obj->m_point_a.x += r.x;
		obj->m_point_a.y += r.y;
		obj->m_point_b.x += r.x;
		obj->m_point_b.y += r.y;

		// Make a copy of the selected objects (so as to perform add/delete operation for Redo List)
		MarkChangeForUndo(obj);

		// Now move the object back...
		obj->m_point_a.x -= r.x;
		obj->m_point_a.y -= r.y;
		obj->m_point_b.x -= r.x;
		obj->m_point_b.y -= r.y;

		++it;
	}

	SetModifiedFlag(TRUE);

}

// Load a new design
BOOL CConCadDoc::Import(BOOL select_import_object)
{
	CFileDialog dlg(TRUE, _T("*.con"), NULL, OFN_HIDEREADONLY, _T("Designs (*.con;*.dsn)|*.con;*.dsn|All files (*.*)|*.*||"), AfxGetMainWnd());

	if (dlg.DoModal() != IDOK) return FALSE;

	// Do we use the text loading procedure or load from a CArchive?
	CFile theFile;
	if (!theFile.Open(dlg.GetPathName(), CFile::modeRead))
	{
		// Could not open file to start loading
		Message(IDS_ABORTLOAD, MB_ICONEXCLAMATION);
		return FALSE;
	}

	CStreamFile stream(&theFile, CArchive::load);
	BOOL r = Import(stream);

	if (r && select_import_object)
	{
		CDrawBlockImport *pImport = new CDrawBlockImport(this);
		selectCollection sel = m_selected;
		SelectObject(pImport);
		m_selected = sel;
		pImport->Import();
	}

	return r;
}

void CConCadDoc::ForceSetCursor()
{
	m_pParent->UpdateAllViews(NULL, DOC_UPDATE_SETCURSOR, NULL);
}

// Redraw our window
void CConCadDoc::Invalidate()
{
	if (m_pParent)
	{
		m_pParent->UpdateAllViews(NULL, DOC_UPDATE_INVALIDATE, NULL);
	}
}

// Redraw the rulers
void CConCadDoc::InvalidateRulers()
{
	if (m_pParent)
	{
		m_pParent->UpdateAllViews(NULL, DOC_UPDATE_RULERS, NULL);
	}
}

void CConCadDoc::InvalidateRect(CDRect r, BOOL erase, int grow, BOOL outline_only)
{
	if (outline_only)
	{
		CDRect r1(r.left, r.top, r.right, r.top);
		CDRect r2(r.right, r.top, r.right, r.bottom);
		CDRect r3(r.right, r.bottom, r.left, r.bottom);
		CDRect r4(r.left, r.bottom, r.left, r.top);
		InvalidateRect(r1, erase, grow);
		InvalidateRect(r2, erase, grow);
		InvalidateRect(r3, erase, grow);
		InvalidateRect(r4, erase, grow);
	}
	else if (m_open_group != 0 || m_group_frames_shown || GetSelectedGroup() != 0)
	{
		// A module frame spans more than the changed objects: redraw it all
		Invalidate();
	}
	else
	{
		doc_invalidrect hint;
		hint.r = r;
		hint.grow = grow;
		if (m_pParent)
		{
			m_pParent->UpdateAllViews(NULL, erase ? DOC_UPDATE_INVALIDRECTERASE : DOC_UPDATE_INVALIDRECT, &hint);
		}
	}
}

// No obvious answer to this one, but it is
// a function that should go in here...
CDSize CConCadDoc::GetTextExtent(const TCHAR *str, int style)
{
	Transform dummy;
	CContext dc(AfxGetMainWnd(), dummy);
	dc.SelectFont(*GetOptions()->GetFont(static_cast<hFONT>(style)), 0);
	return dc.GetTextExtent(str);
}

CDSize CConCadDoc::GetTextExtent(const TCHAR *str, const LOGFONT &font)
{
	Transform dummy;
	CContext dc(AfxGetMainWnd(), dummy);
	LOGFONT lf = font;	// SelectFont takes a non-const reference
	dc.SelectFont(lf, 0);
	return dc.GetTextExtent(str);
}

// Select/add a new symbol for editing
void CConCadDoc::SelectSymbol(CLibraryStoreSymbol *theSymbol)
{
	SelectObject(new CDrawEditItem(this));
	hSYMBOL symbol = GetOptions()->AddSymbol(theSymbol->GetDesignSymbol(this));
	CDrawMethod *NewMethod = new CDrawMethod(this, symbol, theSymbol->m_pParent->orientation);

	SelectObject(NewMethod);
}

// Select a new editing object
void CConCadDoc::SelectObject(CDrawingObject *NewO)
{
	if (edit)
	{
		edit->EndEdit();
		delete edit;
	}

	if (NewO)
	{
		// Not when it is an editing object
		if (NewO->GetType() != xEditItem && NewO->GetType() != xAnnotation)
		{
			BeginNewChangeSet();
		}
		NewO->BeginEdit(FALSE);
	}

	ShowModifiedFlag();

	edit = NewO;
}

// Draw the design rulers and the details box
void CConCadDoc::Display(CContext& dc)
{
	CString pathName;
	CString fileName;
	CString preFix = L"";
	int startChar;
	int maxDisplayCharacters = 45;	//see note below
	CString ellipsisString = L" ... ";
	//Set preFix string to first 45 or fewer characters and append ellipsis string if necessary
	//Note that since this is a proportionally spaced font, it still may not fit and will be right justified and
	//truncated at the far left of the display space.  The length in characters of a proportionally spaced font 
	//is very difficult to calculate and this class is not aware of the font and font size to be used.

	pathName = m_pParent->GetPathName();
	startChar = pathName.ReverseFind('\\') + 1;	//Move one character past the backslash
	fileName = pathName.Right(pathName.GetLength() - startChar);
	if (fileName.GetLength() > 50)
	{
		fileName = fileName.Left(50);
	}

	if (fileName.GetLength() < 1)
	{	//No backslash character found in pathName so use the full path name
		fileName = pathName;
		preFix = L"";
	}
	else
	{
		preFix = pathName.Left(pathName.GetLength() - fileName.GetLength());

		//If you add the ellipsis string, you must account for the extra length of the ellipsis string
		if (preFix.GetLength() > maxDisplayCharacters - ellipsisString.GetLength() - fileName.GetLength())
		{
			//if the calculated left string length is negative, the .Left() function will set it to 0
			preFix = preFix.Left(maxDisplayCharacters - ellipsisString.GetLength() - fileName.GetLength()) + ellipsisString;
		}
	}
	
	// Update transient sheet context (sheet N of M) before rendering so the
	// title block always shows the current value.
	if (m_pParent != NULL)
	{
		int total = m_pParent->GetNumberOfSheets();
		int num = 0;
		for (int i = 0; i < total; ++i)
		{
			if (m_pParent->GetSheet(i) == this)
			{
				num = i + 1;
				break;
			}
		}
		GetDetails().SetSheetContext(num, total);
	}

	// Prior to TinyCAD 2.90.00, the full path was displayed, but frequently there wasn't room and it overran its allocated drawing space
	//	GetDetails().Display(dc, theOptions, m_pParent->GetPathName());
	GetDetails().Display(dc, theOptions, preFix + fileName);
}

void CConCadDoc::SetSelectable(CDrawingObject *obj)
{
	// Only redraw if the selectable changes
	if (obj != selectable)
	{
		if (selectable)
		{
			selectable->Display(FALSE);	//djl - something different is needed here - selectable can sometimes be uninitialized and cause an exception at this statement, but I don't how.
		}

		selectable = obj;

		if (selectable)
		{
			selectable->Display(FALSE);
		}
	}
}

CDrawingObject* CConCadDoc::GetSelectable()
{
	return selectable;
}

#if 0
BOOL CConCadDoc::OnOpenDocument(LPCTSTR lpszPathName)
{
	// Is this an emf file?
	CString path = lpszPathName;
	CString extension;
	int brk = path.ReverseFind('.');
	if (brk != -1)
	{
		extension = path.Mid(brk);
	}
	if (extension.CompareNoCase(".emf") == 0)
	{
		// Load a wmf
		HENHMETAFILE data = (HENHMETAFILE)::GetEnhMetaFile( lpszPathName );
		CDrawMetaFile *pObject = new CDrawMetaFile( this );
		pObject->setMetaFile( data );
		Add( pObject );
	}
	else
	{
		// Load normally
		if (!CDocument::OnOpenDocument(lpszPathName))
		return FALSE;
	}

	return TRUE;
}
#endif

// Called after a paste or import to enable the
// document to sort out the imported block when
// necessary
void CConCadDoc::PostPaste()
{
}

// Called after a paste or import to enable the
// document to sort out the imported block when
// necessary
void CConCadDoc::UngroupSymbols()
{
	// Scan and convert any imported symbols
	// into their component parts
	drawingIterator it = GetDrawingBegin();
	bool specialEndOfDrawing = false;

	//(Don't prefetch GetDrawingEnd here)
	while (specialEndOfDrawing == false) 
	{
		if (it != GetDrawingEnd())
		{
			drawingIterator current = it;
			++it;

			specialEndOfDrawing = (it == GetDrawingEnd());
		
			CDrawingObject *pObject = *current;
		
			// Is this a method object?
			if (pObject->GetType() == xMethodEx3 && IsSelected(pObject))
			{
				// Convert to the actual type
				CDrawMethod *pMethod = static_cast<CDrawMethod*> (pObject);

				// Get the symbol data
				CDPoint tr;
				drawingCollection method;
				pMethod->ExtractSymbol(tr, method);

				// Remove the method from the linked list
				UnSelect(pMethod);
				Delete(pMethod);

				// Now re-insert using the offset of the main
				// method
				CDPoint offset = method.front()->m_point_a;
				for (drawingIterator it = method.begin(); (it != method.end());)
				{
					CDrawingObject *pInsertObject = *it;
					CDrawingObject *pDup = pInsertObject->Store();

					pDup->m_point_a += offset;
					pDup->m_point_b += offset;

					Select(pDup);

					++it;
					specialEndOfDrawing |= (it != method.end());
				}
			}
		}
		else 
		{
			specialEndOfDrawing = true;
		}
	}
}

CDPoint CConCadDoc::GetStickyPoint(CDPoint no_snap_q, BOOL pins, BOOL wires, BOOL &is_stuck, BOOL &is_junction)
{
	CDPoint r(0, 0);
	bool first = true;
	int items = 0;
	double min_distance = 0;
	double range = GetOption().GetAutoSnapRange();

	CDPoint q = m_snap.Snap(no_snap_q);
	CDPoint q_snap_x = CDPoint(q.x, no_snap_q.y);
	CDPoint q_snap_y = CDPoint(no_snap_q.x, q.y);

	if (GetTransform().GetZoomFactor() > 1.0)
	{
		range /= GetTransform().GetZoomFactor();

		// Range can not be smaller than 0.5*SQRT(1^2+1^2)*Grid = 0.7071*Grid
		// Which is the maximum distance from a snap point.
		// Otherwise it can snap to the correct point but still outside the range.
		if (range < m_snap.GetGrid() * 0.71)
		{
			range = m_snap.GetGrid() * 0.71;
		}
	}

	if (!GetOption().GetAutoSnap())
	{
		is_stuck = FALSE;
		is_junction = FALSE;
		return q;
	}

	// Search for methods, and look at their pins
	drawingIterator it = GetDrawingBegin();
	drawingIterator itEnd = GetDrawingEnd();
	while (it != itEnd)
	{
		CDrawingObject *ObjPtr = *it;

		switch (ObjPtr->GetType())
		{
			case xWire:
			case xCable:
#define theLine ((CDrawLine*)ObjPtr)
				if (wires)
				{
					CDPoint d;
					CDPoint d2;
					double distance;
					double distance2;

					CLineUtils l(theLine->m_point_a, theLine->m_point_b);

					// Diagonal lines
					if (l.IsDiagonal())
					{
						// Snap on X or Y position
						// whichever is closest to the line
						distance = l.DistanceFromPointY(q_snap_x, d);
						distance2 = l.DistanceFromPointX(q_snap_y, d2);

						if (distance2 < distance)
						{
							distance = distance2;
							d = d2;
						}
					}
					else
					{
						distance = l.DistanceFromPoint(q, d);
					}

					// Calculate real distance from sticky point to mouse position
					double dx = d.x - no_snap_q.x;
					double dy = d.y - no_snap_q.y;
					distance = sqrt(dx * dx + dy * dy);

					if (d == r)
					{
						items++;
					}

					if (first || distance < min_distance)
					{
						if (r != d)
						{
							// have we split this wire?
							if (d != theLine->m_point_a && d != theLine->m_point_b)
							{
								items = 2;
							}
							else
							{
								items = 1;
							}
						}
						r = d;
						first = false;
						min_distance = distance;
					}
				}
				break;
			default:
				if (pins)
				{
					CDRect s(ObjPtr->m_point_a.x, ObjPtr->m_point_a.y, ObjPtr->m_point_b.x, ObjPtr->m_point_b.y);
					s.NormalizeRect();
					s.left -= range;
					s.right += range;
					s.bottom += range;
					s.top -= range;

					if (s.PtInRect(no_snap_q))
					{
						CActiveNode a;
						ObjPtr->GetActiveListFirst(a);
						while (ObjPtr->GetActive(a))
						{
							// This is a valid pin...
							CDPoint d = a.m_a;
							double dx = d.x - no_snap_q.x;
							double dy = d.y - no_snap_q.y;
							double distance = sqrt(dx * dx + dy * dy);

							if (r == d)
							{
								items++;
							}

							if (first || distance < min_distance)
							{
								if (r != d)
								{
									items = 1;
								}

								r = d;
								first = false;
								min_distance = distance;
							}
						}
					}
				}
				break;
		}

		++it;
	}

	if (!first && min_distance <= range)
	{
		is_stuck = TRUE;
		is_junction = GetOption().GetAutoJunc() ? items > 1 : FALSE;
		return r;
	}
	else
	{
		is_junction = FALSE;
		is_stuck = FALSE;
	}

	return q;
}

// Replace all of the symbols in our drawing with a different one...
void CConCadDoc::ReplaceSymbol(hSYMBOL old_symbol, hSYMBOL new_symbol, bool keep_old_fields)
{
	// Search for methods, and look at their pins
	drawingIterator it = GetDrawingBegin();
	while (it != GetDrawingEnd())
	{
		CDrawingObject *ObjPtr = *it;
		if (ObjPtr->GetType() == xMethodEx3)
		{
			CDrawMethod *pMethod = static_cast<CDrawMethod*> (ObjPtr);
			pMethod->ReplaceSymbol(old_symbol, new_symbol, keep_old_fields);
			pMethod->Display(TRUE);
		}

		++it;
	}
}

// Duplicate the selected objects
void CConCadDoc::SelectDup()
{
	drawingCollection newSelection;

	selectIterator it = GetSelectBegin();
	while (it != GetSelectEnd())
	{
		CDrawingObject *obj = *it;

		CDrawingObject *pNewObject = obj->Store();
		newSelection.push_back(pNewObject);

		obj->Display();
		++it;
	}

	// A duplicated module is a new module
	RemapGroups(newSelection);

	// Swap over the selection to the new
	// objects...
	UnSelect();
	drawingCollection::iterator itx = newSelection.begin();
	while (itx != newSelection.end())
	{
		Select(*itx);

		// ... and mark for change...
		MarkChangeForUndo(*itx);
		++itx;
	}
}

// Move the selected items (the CPoint is the relative shift)
void CConCadDoc::SelectMove(CDPoint r)
{
	CJunctionUtils j(this);

	if (!IsSelected()) return;

	// Remove all the objects from the screen
	selectIterator it = GetSelectBegin();
	while (it != GetSelectEnd())
	{
		CDrawingObject *obj = *it;

		// Redraw it's old position
		obj->Display();

		// Add this object to the todo list..
		j.AddObjectToTodo(obj);

		// Move the object
		obj->Shift(r);

		// Add the new position to the todo list
		j.AddObjectToTodo(obj);

		obj->Display();

		++it;
	}

	j.CheckTodoList(false);
}

// Select all objects
void CConCadDoc::SelectAll()
{
	drawingIterator it = GetDrawingBegin();
	drawingIterator itEnd = GetDrawingEnd();
	while (it != itEnd)
	{
		CDrawingObject *obj = *it;

		obj->Display();
		Select(obj);

		++it;
	}
}

void CConCadDoc::AddNewJunction(CDPoint q)
{
	// A junction is required, create it!
	CDrawJunction *junction = new CDrawJunction(this);
	junction->m_point_a = q;
	junction->m_point_b = q;

	m_drawing.push_back(junction);
	MarkAdditionForUndo(junction);
	junction->Display();
}

//-------------------------------------------------------------------------
CDetails& CConCadDoc::GetDetails()
{
	return m_oDetails;
}
//-------------------------------------------------------------------------
// Get the current options for this document
COption *CConCadDoc::GetOptions()
{
	return &theOptions;
}
//-------------------------------------------------------------------------
// Get the current options for this document
COption& CConCadDoc::GetOption()
{
	return theOptions;
}

void CConCadDoc::ShowModifiedFlag()
{
	if (m_pParent)
	{
		// Update the window titles
		m_pParent->DelayUpdateFrameTitle();
	}
}

//-------------------------------------------------------------------------
void CConCadDoc::SetModifiedFlag(BOOL bModified)
{
	if (m_pParent)
	{
		if (!m_InUndoAddAction)
		{
			// bModified == FALSE means the document has just 
			// been saved or loaded.
			if (bModified == FALSE)
			{
				// Tell MFC this document is not modified anymore
				m_pParent->SetModifiedFlag(FALSE);
				// And store this state in the undo buffer
				MarkDocSavedForUndo();
			}
		}

		// Update the 'Modified' flag in the window caption
		ShowModifiedFlag();
	}
}

//-------------------------------------------------------------------------
CString CConCadDoc::GetSheetName() const
{
	return m_sheet_name;
}
//-------------------------------------------------------------------------
bool CConCadDoc::IsHierarchicalSymbol() const
{
	return false;
}
//-------------------------------------------------------------------------
void CConCadDoc::SetSheetName(const TCHAR *n)
{
	m_sheet_name = n;
}
//-------------------------------------------------------------------------
void CConCadDoc::AddImage(CDrawMetaFile *pObject)
{
	Add(pObject);
	UnSelect();
	CDrawBlockImport *pImport = new CDrawBlockImport(this);
	SelectObject(pImport);
	Select(pObject);
	pImport->Import();
}
//-------------------------------------------------------------------------

// Format a filename for display
CString CConCadDoc::formatFilename(const TCHAR *filename)
{
	TCHAR *brk = (TCHAR *) _tcsrchr(filename, '\\');
	if (brk)
	{
		return brk + 1;
	}
	else
	{
		return filename;
	}
}
//-------------------------------------------------------------------------

// Format a filename for saving
CString CConCadDoc::formatXMLFilename(const TCHAR *filename)
{

	TCHAR out[MAX_PATH];
	if (PathRelativePathTo(out, m_pParent->GetXMLPathName(), 0, filename, 0))
	{
		return out;
	}
	else
	{
		return filename;
	}
}

//-------------------------------------------------------------------------

// Unformat a filename after loading
CString CConCadDoc::unformatXMLFilename(const TCHAR *filename)
{
	TCHAR out[MAX_PATH];

	CString s = m_pParent->GetXMLPathName();
	int brk = s.ReverseFind('\\');
	if (brk != -1)
	{
		s = s.Left(brk);
	}

	if (PathCombine(out, s, filename))
	{
		return out;
	}
	else
	{
		return filename;
	}
}
//-------------------------------------------------------------------------

CString CConCadDoc::getDefaultReferenceString() const
{
	// this is important for documents which are
	// used as embedded hierarchical designs
	return "H?";
}

//-------------------------------------------------------------------------
// Module groups

int CConCadDoc::GetNewGroupId()
{
	int id = 0;
	for (drawingIterator it = m_drawing.begin(); it != m_drawing.end(); ++it)
	{
		id = max(id, (*it)->m_group);
	}
	return max(id, m_open_group) + 1;
}

void CConCadDoc::OpenGroup(int group)
{
	UnSelect();
	m_open_group = group;
	Invalidate();
}

void CConCadDoc::CloseGroup()
{
	if (m_open_group != 0)
	{
		m_open_group = 0;
		Invalidate();
	}
}

bool CConCadDoc::IsInClosedGroup(CDrawingObject *obj) const
{
	return obj != NULL && obj->m_group != 0 && obj->m_group != m_open_group;
}

void CConCadDoc::SelectGroup(CDrawingObject *obj)
{
	Select(obj);
	if (IsInClosedGroup(obj))
	{
		for (drawingIterator it = m_drawing.begin(); it != m_drawing.end(); ++it)
		{
			if ((*it)->m_group == obj->m_group && !IsSelected(*it))
			{
				Select(*it);
				(*it)->Display();
			}
		}
	}
}

void CConCadDoc::UnSelectGroup(CDrawingObject *obj)
{
	UnSelect(obj);
	if (IsInClosedGroup(obj))
	{
		for (drawingIterator it = m_drawing.begin(); it != m_drawing.end(); ++it)
		{
			if ((*it)->m_group == obj->m_group && IsSelected(*it))
			{
				UnSelect(*it);
				(*it)->Display();
			}
		}
	}
}

void CConCadDoc::SelectWholeGroups()
{
	std::set<int> groups;
	for (selectIterator it = m_selected.begin(); it != m_selected.end(); ++it)
	{
		if (IsInClosedGroup(*it))
		{
			groups.insert((*it)->m_group);
		}
	}
	if (groups.empty())
	{
		return;
	}
	for (drawingIterator it = m_drawing.begin(); it != m_drawing.end(); ++it)
	{
		if (groups.find((*it)->m_group) != groups.end() && !IsSelected(*it))
		{
			Select(*it);
			(*it)->Display();
		}
	}
}

int CConCadDoc::GetSelectedGroup()
{
	for (selectIterator it = m_selected.begin(); it != m_selected.end(); ++it)
	{
		if (IsInClosedGroup(*it))
		{
			return (*it)->m_group;
		}
	}
	return 0;
}

bool CConCadDoc::GetGroupExtent(int group, CDRect &r)
{
	bool found = false;
	if (group == 0)
	{
		return false;
	}
	for (drawingIterator it = m_drawing.begin(); it != m_drawing.end(); ++it)
	{
		CDrawingObject *obj = *it;
		if (obj->m_group != group || obj->GetType() == xModuleInfo)
		{
			continue;
		}
		CDRect box(obj->m_point_a.x, obj->m_point_a.y, obj->m_point_b.x, obj->m_point_b.y);
		box.NormalizeRect();
		if (!found)
		{
			r = box;
			found = true;
		}
		else
		{
			r.left = min(r.left, box.left);
			r.top = min(r.top, box.top);
			r.right = max(r.right, box.right);
			r.bottom = max(r.bottom, box.bottom);
		}
	}
	return found;
}

void CConCadDoc::SetGroup(drawingCollection &objs, int group)
{
	for (drawingIterator it = objs.begin(); it != objs.end(); ++it)
	{
		(*it)->m_group = group;
	}
}

void CConCadDoc::RemapGroups(drawingCollection &objs)
{
	std::map<int, int> ids;
	int next = GetNewGroupId();
	for (drawingIterator it = objs.begin(); it != objs.end(); ++it)
	{
		CDrawingObject *obj = *it;
		if (obj->m_group == 0 || obj->m_group == m_open_group)
		{
			continue;
		}
		std::map<int, int>::iterator f = ids.find(obj->m_group);
		if (f == ids.end())
		{
			f = ids.insert(std::make_pair(obj->m_group, next++)).first;
		}
		obj->m_group = f->second;
	}
}

// Dissolve the modules in the selection: their objects become ordinary
// objects (undoable)
void CConCadDoc::UngroupSelection()
{
	std::set<int> groups;
	for (selectIterator it = m_selected.begin(); it != m_selected.end(); ++it)
	{
		if (IsInClosedGroup(*it))
		{
			groups.insert((*it)->m_group);
		}
	}
	if (groups.empty())
	{
		return;
	}

	// A module's texts keep its parameter values; the parameters go
	BeginNewChangeSet();
	std::vector<CDrawingObject*> infos;
	for (drawingIterator it = m_drawing.begin(); it != m_drawing.end(); ++it)
	{
		if (groups.find((*it)->m_group) != groups.end())
		{
			if ((*it)->GetType() == xModuleInfo)
			{
				infos.push_back(*it);
				continue;
			}
			MarkChangeForUndo(*it);
			BakeModuleTokens(*it);
			(*it)->m_group = 0;
		}
	}
	for (size_t i = 0; i < infos.size(); i++)
	{
		Delete(infos[i]);
	}
	SetModifiedFlag(TRUE);
	Invalidate();
}

// Create Group: the selected objects become one new group (undoable).
// Groups already in the selection are merged into it.
void CConCadDoc::GroupSelection()
{
	if (m_selected.size() < 2)
	{
		return;
	}

	// Modules in the selection become plain objects of the new group:
	// their texts keep the parameter values, the parameters go
	BeginNewChangeSet();
	const int group = GetNewGroupId();
	std::vector<CDrawingObject*> infos;
	for (drawingIterator it = m_drawing.begin(); it != m_drawing.end(); ++it)
	{
		if (IsSelected(*it))
		{
			if ((*it)->GetType() == xModuleInfo)
			{
				infos.push_back(*it);
				continue;
			}
			MarkChangeForUndo(*it);
			BakeModuleTokens(*it);
			(*it)->m_group = group;
		}
	}
	for (size_t i = 0; i < infos.size(); i++)
	{
		Delete(infos[i]);
	}
	SetModifiedFlag(TRUE);
	Invalidate();
}

CDrawModuleInfo* CConCadDoc::GetModuleInfo(int group)
{
	if (group == 0)
	{
		return NULL;
	}
	for (drawingIterator it = m_drawing.begin(); it != m_drawing.end(); ++it)
	{
		if ((*it)->m_group == group && (*it)->GetType() == xModuleInfo)
		{
			return static_cast<CDrawModuleInfo*>(*it);
		}
	}
	return NULL;
}

bool CConCadDoc::IsSelectionOneGroup(int group)
{
	if (group == 0 || m_selected.empty())
	{
		return false;
	}
	for (selectIterator it = m_selected.begin(); it != m_selected.end(); ++it)
	{
		if ((*it)->m_group != group)
		{
			return false;
		}
	}
	return true;
}

CString CConCadDoc::ResolveModuleTokens(const CString &s, int group)
{
	if (group == 0 || s.Find(_T('{')) < 0)
	{
		return s;
	}
	CDrawModuleInfo *pInfo = GetModuleInfo(group);
	return pInfo != NULL ? pInfo->Resolve(s) : s;
}

CString CConCadDoc::ResolveText(const CString &s, int group)
{
	return GetDetails().Resolve(ResolveModuleTokens(s, group));
}

void CConCadDoc::BakeModuleTokens(CDrawingObject *obj)
{
	switch (obj->GetType())
	{
		case xText:
		case xTextEx:
		case xTextEx2:
		{
			CDrawText *pText = static_cast<CDrawText*>(obj);
			pText->SetValue(ResolveModuleTokens(pText->GetValue(), obj->m_group));
		}
			break;
		case xNoteText:
		{
			CDrawNoteText *pNote = static_cast<CDrawNoteText*>(obj);
			pNote->SetValue(ResolveModuleTokens(pNote->GetValue(), obj->m_group));
		}
			break;
		default:
			break;
	}
}

bool CConCadDoc::IsColorableSelected()
{
	for (selectIterator it = m_selected.begin(); it != m_selected.end(); ++it)
	{
		if ((*it)->CanColor())
		{
			return true;
		}
	}
	return false;
}

bool CConCadDoc::GetSelectionColor(COLORREF &c)
{
	for (selectIterator it = m_selected.begin(); it != m_selected.end(); ++it)
	{
		if ((*it)->CanColor() && (*it)->m_use_color)
		{
			c = (*it)->m_color;
			return true;
		}
	}
	return false;
}

// Undoable; objects that cannot be coloured are left alone
void CConCadDoc::SetSelectionColor(BOOL use, COLORREF c)
{
	if (!IsColorableSelected())
	{
		return;
	}

	// A selected wire or cable is coloured over its whole length, not just
	// the selected segment
	std::set<CDrawingObject*> targets;
	for (selectIterator it = m_selected.begin(); it != m_selected.end(); ++it)
	{
		CDrawingObject *obj = *it;
		if (!obj->CanColor())
		{
			continue;
		}
		targets.insert(obj);
		if (obj->GetType() == xWire || obj->GetType() == xCable)
		{
			CollectLineRun(obj, targets);
		}
	}

	BeginNewChangeSet();
	for (drawingIterator it = m_drawing.begin(); it != m_drawing.end(); ++it)
	{
		CDrawingObject *obj = *it;
		if (targets.find(obj) != targets.end())
		{
			MarkChangeForUndo(obj);
			obj->m_use_color = use;
			obj->m_color = use ? c : RGB(0, 0, 0);
		}
	}
	SetModifiedFlag(TRUE);
	Invalidate();
}

static bool SamePoint(const CDPoint &a, const CDPoint &b)
{
	return fabs(a.x - b.x) < 0.01 && fabs(a.y - b.y) < 0.01;
}

// p lies on the segment a-b, strictly between its ends
static bool InsideSegment(const CDPoint &p, const CDPoint &a, const CDPoint &b)
{
	if (SamePoint(p, a) || SamePoint(p, b))
	{
		return false;
	}
	const double dx = b.x - a.x, dy = b.y - a.y;
	const double len = sqrt(dx * dx + dy * dy);
	if (len < 0.01)
	{
		return false;
	}
	const double cross = (p.x - a.x) * dy - (p.y - a.y) * dx;
	if (fabs(cross) / len > 0.01)
	{
		return false;
	}
	const double dot = (p.x - a.x) * dx + (p.y - a.y) * dy;
	return dot > 0 && dot < len * len;
}

static bool Collinear(CDrawingObject *s, CDrawingObject *t)
{
	const double sx = s->m_point_b.x - s->m_point_a.x, sy = s->m_point_b.y - s->m_point_a.y;
	const double tx = t->m_point_b.x - t->m_point_a.x, ty = t->m_point_b.y - t->m_point_a.y;
	const double ls = sqrt(sx * sx + sy * sy), lt = sqrt(tx * tx + ty * ty);
	if (ls < 0.01 || lt < 0.01)
	{
		return false;
	}
	return fabs(sx * ty - sy * tx) / (ls * lt) < 0.001;
}

// The whole run of a wire/cable: the segments of the same type (and group)
// joined end to end, followed through bends.  Where the line branches (more
// than one other line end, a line passing through, or a junction dot) it
// only goes straight on, so a branch is not part of the run.
void CConCadDoc::CollectLineRun(CDrawingObject *start, std::set<CDrawingObject*> &run)
{
	const ObjType type = start->GetType();
	std::vector<CDrawingObject*> lines;      // all wires and cables
	std::vector<CDPoint> junctions;
	for (drawingIterator it = m_drawing.begin(); it != m_drawing.end(); ++it)
	{
		CDrawingObject *o = *it;
		if (o->GetType() == xWire || o->GetType() == xCable)
		{
			lines.push_back(o);
		}
		else if (o->GetType() == xJunction)
		{
			junctions.push_back(o->m_point_a);
		}
	}

	run.insert(start);
	std::vector<CDrawingObject*> pending(1, start);
	while (!pending.empty())
	{
		CDrawingObject *s = pending.back();
		pending.pop_back();
		const CDPoint ends[2] = { s->m_point_a, s->m_point_b };
		for (int e = 0; e < 2; ++e)
		{
			const CDPoint &p = ends[e];
			bool branch = false;
			int others = 0;
			std::vector<CDrawingObject*> candidates;
			for (size_t i = 0; i < lines.size(); ++i)
			{
				CDrawingObject *o = lines[i];
				if (o == s)
				{
					continue;
				}
				if (SamePoint(o->m_point_a, p) || SamePoint(o->m_point_b, p))
				{
					++others;
					if (o->GetType() == type && o->m_group == start->m_group)
					{
						candidates.push_back(o);
					}
				}
				else if (InsideSegment(p, o->m_point_a, o->m_point_b))
				{
					branch = true;
				}
			}
			for (size_t j = 0; j < junctions.size() && !branch; ++j)
			{
				branch = SamePoint(junctions[j], p);
			}
			if (others > 1)
			{
				branch = true;
			}
			for (size_t i = 0; i < candidates.size(); ++i)
			{
				CDrawingObject *o = candidates[i];
				if (run.find(o) == run.end() && (!branch || Collinear(s, o)))
				{
					run.insert(o);
					pending.push_back(o);
				}
			}
		}
	}
}

bool CConCadDoc::GetSelectedText(CString &text)
{
	text.Empty();
	bool found = false;
	for (drawingIterator it = m_drawing.begin(); it != m_drawing.end(); ++it)
	{
		CString s;
		if (IsSelected(*it) && (*it)->GetText(s))
		{
			if (found)
			{
				text += _T("\r\n");
			}
			text += s;
			found = true;
		}
	}
	return found;
}

// Frame the selected modules and the module open for editing
static bool IsNetLine(CDrawingObject *o)
{
	return o->GetType() == xWire || o->GetType() == xCable;
}

// Labels are drawn with a glow box in the highlight (their rectangle)
static bool IsNetBox(CDrawingObject *o)
{
	return o->GetType() == xLabelEx2;
}

// Double-clicking one of these highlights its net
static bool IsNetMember(CDrawingObject *o)
{
	ObjType t = o->GetType();
	return IsNetLine(o) || IsNetBox(o) || t == xJunction || t == xPower || t == xNoConnect;
}

// Collect the wires/cables, labels and the connection points (pins,
// junctions, power, no-connects) of the net of 'source' on this sheet
void CConCadDoc::BuildNetHighlight(CDrawingObject *source)
{
	m_net_hl_source = source;
	m_net_hl_generation = s_net_generation;
	m_net_hl_lines.clear();
	m_net_hl_boxes.clear();
	m_net_hl_points.clear();

	if (m_pParent == NULL || !m_pParent->IsKindOf(RUNTIME_CLASS(CConCadMultiDoc)))
	{
		return;
	}

	// All sheets of this design (labels join nets across sheets), not the
	// designs of hierarchical symbols
	CNetList netlist;
	netlist.m_follow_imports = FALSE;
	netlist.MakeNet(static_cast<CConCadMultiDoc*> (m_pParent));

	// The net of the source and the file/sheet its nodes are on
	nodeVector *pNet = NULL;
	int file = 0, sheet = 0;
	for (netCollection::iterator ni = netlist.m_nets.begin(); ni != netlist.m_nets.end() && pNet == NULL; ++ni)
	{
		for (nodeVector::iterator vi = ni->second.begin(); vi != ni->second.end(); ++vi)
		{
			if (vi->m_parent == source)
			{
				pNet = &ni->second;
				file = vi->getFileNameIndex();
				sheet = vi->m_sheet;
				break;
			}
		}
	}
	if (pNet == NULL)
	{
		return;
	}

	for (nodeVector::iterator vi = pNet->begin(); vi != pNet->end(); ++vi)
	{
		if (vi->getFileNameIndex() != file || vi->m_sheet != sheet)
		{
			continue;
		}
		if (vi->m_parent != NULL && IsNetLine(vi->m_parent))
		{
			m_net_hl_lines.insert(vi->m_parent);
		}
		else if (vi->m_parent != NULL && IsNetBox(vi->m_parent))
		{
			m_net_hl_boxes.insert(vi->m_parent);
		}
		else
		{
			m_net_hl_points.push_back(vi->m_a); // pins, junctions, power, no-connects
		}
	}
}

bool CConCadDoc::HighlightSelectedNet()
{
	CDrawingObject *o = IsSingleItemSelected() ? GetSingleSelectedItem() : NULL;
	if (o == NULL || !IsNetMember(o))
	{
		return false;
	}
	m_net_hl_requested = o;
	Invalidate();
	return true;
}

void CConCadDoc::PaintNetHighlight(CContext &dc)
{
	// Only the double-clicked object, while it stays the only one selected;
	// any other selection ends the highlight
	CDrawingObject *source = NULL;
	CDrawingObject *o = IsSingleItemSelected() ? GetSingleSelectedItem() : NULL;
	if (o != NULL && o == m_net_hl_requested && IsNetMember(o))
	{
		source = o;
	}
	else
	{
		m_net_hl_requested = NULL;
	}

	// The highlight spans more than a selection change repaints
	if (source != m_net_hl_painted)
	{
		m_net_hl_painted = source;
		Invalidate();
	}
	if (source == NULL)
	{
		return;
	}

	if (source != m_net_hl_source || m_net_hl_generation != s_net_generation)
	{
		// Not while dragging (the net changes with every mouse move):
		// NetHighlightMouseUp repaints when the button is released
		if (GetAsyncKeyState(VK_LBUTTON) < 0)
		{
			m_net_hl_pending = true;
			return;
		}
		BuildNetHighlight(source);
	}

	const int width = max(GetOptions()->GetWireWidth(), GetOptions()->GetCableWidth()) + 6;
	dc.SelectPen(PS_SOLID, width, cNETHIGHLIGHT);
	for (std::set<CDrawingObject*>::iterator it = m_net_hl_lines.begin(); it != m_net_hl_lines.end(); ++it)
	{
		dc.MoveTo((*it)->m_point_a);
		dc.LineTo((*it)->m_point_b);
	}

	const double r = 4;
	dc.SelectPen(PS_SOLID, 1, cNETHIGHLIGHT);
	dc.SelectBrush(cNETHIGHLIGHT);
	for (std::set<CDrawingObject*>::iterator it = m_net_hl_boxes.begin(); it != m_net_hl_boxes.end(); ++it)
	{
		CDRect box((*it)->m_point_a.x, (*it)->m_point_a.y, (*it)->m_point_b.x, (*it)->m_point_b.y);
		box.NormalizeRect();
		dc.Rectangle(CDRect(box.left - 2, box.top - 2, box.right + 2, box.bottom + 2));
	}
	for (std::vector<CDPoint>::iterator p = m_net_hl_points.begin(); p != m_net_hl_points.end(); ++p)
	{
		dc.Ellipse(CDRect(p->x - r, p->y - r, p->x + r, p->y + r));
	}
}

void CConCadDoc::NetHighlightMouseUp()
{
	if (m_net_hl_pending)
	{
		m_net_hl_pending = false;
		Invalidate();
	}
}

void CConCadDoc::PaintGroupFrames(CContext &dc)
{
	std::set<int> groups;
	for (selectIterator it = m_selected.begin(); it != m_selected.end(); ++it)
	{
		if (IsInClosedGroup(*it))
		{
			groups.insert((*it)->m_group);
		}
	}

	const double margin = 3;
	CDRect r;
	m_group_frames_shown = false;
	dc.SelectBrush();
	for (std::set<int>::iterator g = groups.begin(); g != groups.end(); ++g)
	{
		if (GetGroupExtent(*g, r))
		{
			dc.SelectPen(PS_DOT, 1, cSELECT);
			dc.Rectangle(CDRect(r.left - margin, r.top - margin, r.right + margin, r.bottom + margin));
			m_group_frames_shown = true;
		}
	}
	if (m_open_group != 0 && GetGroupExtent(m_open_group, r))
	{
		dc.SelectPen(PS_DASH, 1, RGB(255, 128, 0));
		dc.Rectangle(CDRect(r.left - margin, r.top - margin, r.right + margin, r.bottom + margin));
		m_group_frames_shown = true;
	}
}
