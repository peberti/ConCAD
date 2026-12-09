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
#include <math.h>

#include "ConCadView.h"
#include "diag.h"
#include "colour.h"
#include "option.h"
#include "LineUtils.h"
#include "JunctionUtils.h"
#include "EditToolbar.h"
#include "DrawModuleInfo.h"

////// The item edit object //////

// A write-protected version (File > Create Version): objects can be
// selected - to copy them or their text - but not moved or edited; Tool
// Options opens read-only for them (CEditDlg::IsReadOnly)
static bool IsReadOnlyDesign(CConCadDoc *pDesign)
{
	return pDesign != NULL && pDesign->GetParent() != NULL && pDesign->GetParent()->IsWriteProtected();
}


CDrawEditItem::CDrawEditItem(CConCadDoc *pDesign) :
	CDrawingObject(pDesign), m_drag_utils(pDesign)
{
	m_segment = 1;
	EditMethodText = -1;
	InMove = FALSE;
	InSelectByDrag = FALSE;
	m_add_box = false;
	LastPos = CDPoint(-1, -1);
	m_last_click_time = 0;
}

void CDrawEditItem::BeginEdit(BOOL re_edit)
{
	AspectRatio = 1.0;
	// If there is a single item selected then
	// begin editing it...
	if (m_pDesign->IsSingleItemSelected())
	{
		m_pDesign->GetSingleSelectedItem()->BeginEdit(TRUE);
		m_segment = 0;
		AspectRatio = m_pDesign->GetSingleSelectedItem()->AspectRatio();
	}
}

void CDrawEditItem::Display(BOOL erase)
{
	if (m_point_a != m_point_b)
	{
		CDRect r(m_point_a.x, m_point_a.y, m_point_b.x, m_point_b.y);
		m_pDesign->InvalidateRect(r, erase, 2, TRUE);
	}
}

void CDrawEditItem::EndEdit()
{
	Display();

	if (!m_segment)
	{
		if (m_pDesign->GetSingleSelectedItem())
		{
			(m_pDesign->GetSingleSelectedItem())->EndEdit();
		}
	}

	m_drag_utils.End(false);
	m_pDesign->UnSelect();
	UpdateModulePanel();
	m_segment = 1;

	// Undo move action if we're still moving
	if (InMove)
	{
		// Undo latest initiated movement
		m_pDesign->Undo(TRUE);
		InMove = FALSE;
	}

	// Turn off the drag box (if there is one...)
	if (InSelectByDrag)
	{
		Display();
		InSelectByDrag = FALSE;
	}

	m_pDesign->ShowModifiedFlag();
}

void CDrawEditItem::NewOptions()
{
	selectIterator it = m_pDesign->GetSelectBegin();
	while (it != m_pDesign->GetSelectEnd())
	{
		CDrawingObject *obj = *it;
		obj->NewOptions();
		++it;
	}
}

void CDrawEditItem::Move(CDPoint p, CDPoint no_snap_p)
{
	CDPoint r = CDPoint(p.x - LastPos.x, p.y - LastPos.y);

	if (EditMethodText != -1)
	{
		m_pDesign->SetSelectable(NULL);

		// Is the control key down?
		if (GetAsyncKeyState(VK_CONTROL) < 0 && m_pDesign->GetSingleSelectedItem()->CanControlAspect())
		{
			// Ctrl key pressed, so force the movement to be
			// in a fixed aspect ratio way
			switch (EditMethodText)
			{
				// Tracker movement...
			case CRectTracker::hitBottomLeft:
			case CRectTracker::hitTopRight:
				if (fabs(r.x) > fabs(r.y)) {
					r.y = -r.x * AspectRatio;
				}
				else {
					r.x = -r.y / AspectRatio;
				}
				break;
			case CRectTracker::hitTopLeft:
			case CRectTracker::hitBottomRight:
				if (fabs(r.x) > fabs(r.y)) {
					r.y = r.x * AspectRatio;
				}
				else {
					r.x = r.y / AspectRatio;
				}
				break;
			case CRectTracker::hitTop:
			case CRectTracker::hitRight:
			case CRectTracker::hitBottom:
			case CRectTracker::hitLeft:
				break;
			}
		}
		m_pDesign->GetSingleSelectedItem()->MoveField(EditMethodText, r);
	}
	else if (InSelectByDrag)
	{
		m_pDesign->SetSelectable(NULL);
		if (m_point_b != no_snap_p)
		{
			Display();
			m_point_b = no_snap_p;
			Display(FALSE);

		}
	}
	else if (InMove)
	{
		m_pDesign->SetSelectable(NULL);

		if (r != CDPoint(0, 0))
		{
			// Is the control key down?
			bool do_move = GetAsyncKeyState(VK_CONTROL) < 0;
			if (!m_pDesign->GetOptions()->GetAutoDrag())
			{
				do_move = !do_move;
			}

			if (do_move)
			{
				m_drag_utils.Move(r);
			}
			else
			{
				m_drag_utils.Drag(r);
			}
		}
	}
	else
	{
		// Is there anything under the pointer?
		int check_field = -1;
		if (m_pDesign->IsSingleItemSelected())
		{
			check_field = m_pDesign->GetSingleSelectedItem()->IsInsideField(p);
		}

		if (check_field == -1)
		{
			m_pDesign->SetSelectable(GetClosestObject(no_snap_p));
		}
		else
		{
			m_pDesign->SetSelectable(NULL);
		}
	}

	LastPos = p;
}

int CDrawEditItem::SetCursor(CDPoint p)
{
	if (InSelectByDrag)
	{
		// ::SetCursor( AfxGetApp()->LoadStandardCursor( IDC_ARROW ) );
		return -1;
	}

	//ALT key won't edit or move item, so don't change cursor
	if (m_pDesign->IsSelected() && ! (GetAsyncKeyState(VK_MENU) < 0))
	{
		// Is this object currently being edited a method object?
		if (m_pDesign->IsSingleItemSelected())
		{
			// Has the user clicked on one of the method fields?
			return m_pDesign->GetSingleSelectedItem()->SetCursorEdit(p);
		}
		else
		{
			// Use the same selection criteria as in GetClosestObject
			double closest_distance = 10.0 / (m_pDesign->GetTransform().GetZoomFactor());
			selectIterator it = m_pDesign->GetSelectBegin();
			while (it != m_pDesign->GetSelectEnd())
			{
				CDrawingObject *obj = *it;
				if (obj->GetType() == xMethodEx3 && obj->IsInside(p.x, p.x, p.y, p.y))
				{
					return 11;
				}
				if (obj->DistanceFromPoint(p) <= closest_distance)
				{
					return 11;
				}

				++it;
			}
		}
	}

	if (EditMethodText == -1 && GetAsyncKeyState(VK_MENU) < 0)
	{
		//change cursor to 'block select' cursor
		return 12;
	}

	return -1;
}

void CDrawEditItem::ClickSelection(CDPoint p, CDPoint no_snap_p)
{
	LastPos = p;

	//Don't select closest object when ALT is down.
	if (GetAsyncKeyState(VK_MENU) < 0)
	{
		return;
	}

	const bool read_only = IsReadOnlyDesign(m_pDesign);

	// Has the user clicked in a field to be moved/edited?
	if (!read_only && m_pDesign->IsSingleItemSelected())
	{
		AspectRatio = m_pDesign->GetSingleSelectedItem()->AspectRatio();
		// Has the user clicked on one of the method fields?
		EditMethodText = m_pDesign->GetSingleSelectedItem()->IsInsideField(no_snap_p);
		if (EditMethodText != -1)
		{
			// Begin Editing of a method field
			m_pDesign->BeginNewChangeSet();
			m_pDesign->MarkChangeForUndo(m_pDesign->GetSingleSelectedItem());
			InMove = TRUE;
			return;
		}
	}

	// Has the user clicked on a new item to be selected?

	// Unselect the curently selected items
	BOOL ctrl_pressed = GetAsyncKeyState(VK_CONTROL) < 0;

	CDrawingObject *closest_object = GetClosestObject(no_snap_p);
	bool changeset_started = false;

	// Clicking an object outside the module being edited finishes editing it
	if (closest_object != NULL && m_pDesign->GetOpenGroup() != 0 && closest_object->m_group != m_pDesign->GetOpenGroup())
	{
		EndSelection();
		m_pDesign->CloseGroup();
		closest_object = GetClosestObject(no_snap_p);
	}

	if (!ctrl_pressed)
	{
		if (!m_pDesign->IsSelected(closest_object))
		{
			// This can cause the selection to change, so we
			// search again...
			EndSelection();

			closest_object = GetClosestObject(no_snap_p);
		}
	}

	if (closest_object != NULL)
	{
		// If necessary remove the line from the screen
		if (!m_segment && m_pDesign->IsSingleItemSelected())
		{
			(m_pDesign->GetSingleSelectedItem())->EndEdit();
			closest_object = GetClosestObject(no_snap_p);
			m_segment = 1;
		}

		if (ctrl_pressed)
		{
			// If ctrl is pressed then toggle the state...
			if (m_pDesign->IsSelected(closest_object))
			{

				m_pDesign->UnSelectGroup(closest_object);
			}
			else
			{
				m_pDesign->KeepFirstAsAnchor(closest_object);
				m_pDesign->SelectGroup(closest_object);
			}
		}
		else if (read_only)
		{
			m_pDesign->SelectGroup(closest_object);
		}
		else
		{
			// Move selected item to the head
			m_pDesign->BeginNewChangeSet();
			changeset_started = true;
			m_pDesign->SelectGroup(closest_object);
			m_pDesign->MarkChangeForUndo(closest_object);

			// The object selected first, or a selected one clicked, is the
			// anchor that Align lines the others up with
			m_pDesign->SetAlignAnchor(closest_object);
		}

		closest_object->Display();

		// Is there a single item selected?
		if (m_pDesign->IsSingleItemSelected())
		{

			// Select this item
			m_drag_utils.Begin(p, p);

			if ( (m_pDesign->GetSingleSelectedItem())->CanEdit())
			{
				// Begin Editing this Item
				if (!changeset_started)
				{
					m_pDesign->BeginNewChangeSet();
				}
				(m_pDesign->GetSingleSelectedItem())->BeginEdit(TRUE);
				m_segment = 0;
			}
			else
			{
				m_segment = 1;
			}
		}
		else
		{
			m_segment = 1;

			// A module moves as a block: its wires move with both ends.
			// Only when the module is all that is selected - otherwise the
			// module's extent would replace the selection box, and wires
			// from the module to objects outside it would leave their
			// outside end behind
			CDRect ext;
			if (m_pDesign->IsInClosedGroup(closest_object) && m_pDesign->IsSelectionOneGroup(closest_object->m_group)
				&& m_pDesign->GetGroupExtent(closest_object->m_group, ext))
			{
				m_drag_utils.Begin(CDPoint(ext.left, ext.top), CDPoint(ext.right, ext.bottom));
			}
		}
	}

	UpdateModulePanel();
}

// A selection that is exactly one placed module shows its parameters in
// Tool Options; anything else closes that panel
void CDrawEditItem::UpdateModulePanel()
{
	CEditDlgModuleEdit &panel = g_EditToolBar.m_ModuleEdit;
	const int group = m_pDesign->GetSelectedGroup();
	CDrawModuleInfo *pInfo = m_pDesign->IsSelectionOneGroup(group) ? m_pDesign->GetModuleInfo(group) : NULL;
	if (pInfo == NULL)
	{
		panel.CloseIfShowing();
	}
	else if (!panel.IsShowing(m_pDesign, group))
	{
		// Parameter changes in the panel are one undo step
		m_pDesign->BeginNewChangeSet();
		m_pDesign->MarkChangeForUndo(pInfo);
		panel.Open(m_pDesign, pInfo);
	}
}

void CDrawEditItem::LButtonDown(CDPoint p, CDPoint no_snap_p)
{
	// The view's window class has no CS_DBLCLKS (adding it would change how
	// the drawing tools see fast clicks), so detect a double click here
	CPoint pos;
	GetCursorPos(&pos);
	const DWORD now = (DWORD) GetMessageTime();
	const bool double_click = m_last_click_time != 0
		&& now - m_last_click_time <= GetDoubleClickTime()
		&& abs(pos.x - m_last_click_pos.x) <= GetSystemMetrics(SM_CXDOUBLECLK) / 2
		&& abs(pos.y - m_last_click_pos.y) <= GetSystemMetrics(SM_CYDOUBLECLK) / 2;
	m_last_click_time = double_click ? 0 : now;
	m_last_click_pos = pos;
	const bool read_only = IsReadOnlyDesign(m_pDesign);
	if (double_click && !read_only && GroupDoubleClick(p, no_snap_p))
	{
		m_pDesign->ForceSetCursor();
		return;
	}

	// Ctrl+drag from an empty place: a selection box that adds to the
	// selection (also when one object is selected and being edited)
	const bool ctrl_on_empty = GetAsyncKeyState(VK_CONTROL) < 0 && GetAsyncKeyState(VK_MENU) >= 0
		&& m_pDesign->IsSelected() && GetClosestObject(no_snap_p) == NULL;

	ClickSelection(p, no_snap_p);

	// Double-click a wire, cable, label, power symbol, junction or
	// no-connect: highlight its net
	if (double_click && m_pDesign->HighlightSelectedNet())
	{
		InMove = FALSE;
		m_pDesign->ForceSetCursor();
		return;
	}

	// Was a selection found?
	// Or force selection of grabbox by holding down ALT?
	const bool add_box = ctrl_on_empty && EditMethodText == -1;
	if (!m_pDesign->IsSelected() || GetAsyncKeyState(VK_MENU) < 0 || add_box)
	{
		// No, so start the select box...
		m_point_a = no_snap_p;
		m_point_b = no_snap_p;

		InMove = FALSE;
		InSelectByDrag = TRUE;
		m_add_box = add_box || GetAsyncKeyState(VK_CONTROL) < 0;

		Display();
	}
	else if (!read_only)
	{
		//Don't select closest object when ALT is down.
		if (GetAsyncKeyState(VK_MENU) >= 0)
		{
			// Is this object currently being edited a method object?
			if (m_pDesign->IsSingleItemSelected())
			{
				// Has the user clicked on one of the method fields?
				EditMethodText = m_pDesign->GetSingleSelectedItem()->IsInsideField(no_snap_p);
			}

			InMove = TRUE;
		}
	}

	m_pDesign->ForceSetCursor();
	m_pDesign->ShowModifiedFlag();
}

// Double-click a group (placed module) to edit its objects one by one;
// double-click outside the group being edited to close it again
void CDrawEditItem::DblLButtonDown(CDPoint p, CDPoint no_snap_p)
{
	GroupDoubleClick(p, no_snap_p);
}

// Returns true when the double click opened or closed a group
bool CDrawEditItem::GroupDoubleClick(CDPoint p, CDPoint no_snap_p)
{
	CDrawingObject *obj = GetClosestObject(no_snap_p);
	if (m_pDesign->GetOpenGroup() != 0)
	{
		if (obj != NULL && obj->m_group == m_pDesign->GetOpenGroup())
		{
			return false;
		}
		InMove = FALSE;
		EditMethodText = -1;
		EndSelection();
		m_pDesign->CloseGroup();
		return true;
	}
	if (m_pDesign->IsInClosedGroup(obj))
	{
		InMove = FALSE;
		EditMethodText = -1;
		EndSelection();
		m_pDesign->OpenGroup(obj->m_group);
		ClickSelection(p, no_snap_p);
		InMove = FALSE;
		return true;
	}
	return false;
}

void CDrawEditItem::Paint(CContext &dc, paint_options options)
{
	// Draw marquee
	dc.SelectBrush();
	if (m_point_a.x < m_point_b.x)
	{
		dc.SelectPen(PS_MARQUEE, 1, cBLOCK);
	}
	else
	{
		// Other marquee pen for right to left selection
		dc.SelectPen(PS_MARQUEE2, 1, cBLOCK);
	}

	dc.SetROP2(R2_COPYPEN);

	dc.Rectangle(CDRect(m_point_a.x, m_point_a.y, m_point_b.x, m_point_b.y));
}

// Rulers lie behind the other objects: an object on (or as close as) a
// ruler is picked rather than the ruler; the ruler only when it is clearly
// the closer one
CDrawingObject* CDrawEditItem::GetClosestObject(CDPoint p)
{
	CDrawingObject* object = GetClosestObject(p, false);
	CDrawingObject* ruler = GetClosestObject(p, true);
	if (object == NULL || ruler == NULL)
	{
		return object != NULL ? object : ruler;
	}
	const double pixel = 1.0 / m_pDesign->GetTransform().GetZoomFactor();
	return ruler->DistanceFromPoint(p) + 2 * pixel < object->DistanceFromPoint(p) ? ruler : object;
}

CDrawingObject* CDrawEditItem::GetClosestObject(CDPoint p, bool rulers)
{
	// Search each object in turn
	CDrawingObject* closest_object = NULL;
	CDrawingObject* inside_object = NULL;
	double closest_distance = 100;

	drawingIterator it = m_pDesign->GetDrawingBegin();
	while (it != m_pDesign->GetDrawingEnd())
	{
		CDrawingObject *pointer = *it;
		if ((pointer->GetType() == xRuler) != rulers)
		{
			++it;
			continue;
		}

		double distance = pointer->DistanceFromPoint(p);
		if (distance <= closest_distance)
		{
			closest_object = pointer;
			closest_distance = distance;
		}

		// Are we inside a symbol?
		if (distance == 0 || (pointer->GetType() == xMethodEx3 && pointer->IsInside(p.x, p.x, p.y, p.y)))
		{
			inside_object = pointer;
		}

		// Move pointer on
		++it;
	}

	if (closest_object)
	{
		// If nothing is within range or inside object (closest_distance=0)
		// then use the symbol which we are inside
		if (closest_distance == 0 || closest_distance > 10.0 / (m_pDesign->GetTransform().GetZoomFactor()))
		{
			closest_object = inside_object;
		}
	}

	return closest_object;
}

// Arrow keys: move the selection by r (one grid step) like a mouse move -
// wires attached to it follow (Ctrl+drag behaviour swapped as for the mouse
// when auto-drag is off).  Undone with the rest of the selection's moves.
void CDrawEditItem::Nudge(CDPoint r)
{
	if (!m_pDesign->IsSelected() || InMove || InSelectByDrag || EditMethodText != -1 || IsReadOnlyDesign(m_pDesign))
	{
		return;
	}
	m_pDesign->SetSelectable(NULL);
	if (m_pDesign->GetOptions()->GetAutoDrag())
	{
		m_drag_utils.Drag(r);
	}
	else
	{
		m_drag_utils.Move(r);
	}
	m_pDesign->SetModifiedFlag(TRUE);
	m_pDesign->Invalidate();
}

void CDrawEditItem::LButtonUp(CDPoint p, CDPoint no_snap_p)
{
	// Keep a copy of this position
	LastPos = p;

	// Were we moving a method field?
	if (EditMethodText != -1)
	{
		EditMethodText = -1;
	}

	// Are we in a move?
	if (InMove)
	{
		InMove = FALSE;
		return;
	}

	// Turn off the drag box (if there is one...)
	if (InSelectByDrag)
	{
		Display();
		InSelectByDrag = FALSE;
	}
	else
	{
		m_point_a = m_point_b = CDPoint(0, 0);
	}

	// If this was a dragged box then select all the items inside the box!
	if (m_point_a != m_point_b)
	{
		//*** Must select a block of items
		//*** Select so they can be moved or cut/copied

		// Unselect the edited items, unless Ctrl adds to the selection
		if (m_add_box)
		{
			// Stop editing the one selected object; it stays selected
			if (!m_segment && m_pDesign->IsSingleItemSelected())
			{
				(m_pDesign->GetSingleSelectedItem())->EndEdit();
			}
			m_segment = 1;
			m_pDesign->KeepFirstAsAnchor(NULL);
		}
		else
		{
			EndSelection();
		}
		m_add_box = false;

		// Select the items in the box (if any)
		m_pDesign->Select(m_point_a, m_point_b);
		m_drag_utils.Begin(m_point_a, m_point_b);
		UpdateModulePanel();
		m_point_a = m_point_b = CDPoint(0, 0);

		// If only one item selected then start editing it!
		if (m_pDesign->IsSingleItemSelected() && (m_pDesign->GetSingleSelectedItem())->CanEdit())
		{
			// Begin Editing this Item
			(m_pDesign->GetSingleSelectedItem())->BeginEdit(TRUE);
			m_segment = 0;
		}
		else
		{
			m_segment = 1;
		}
	}
}

void CDrawEditItem::ReleaseSelection()
{
	// If in the middle of a move then cancel it!
	InMove = FALSE;

	g_EditToolBar.m_ModuleEdit.CloseIfShowing();

	// If necessary remove the edit item dialog
	if (!m_segment && m_pDesign->IsSingleItemSelected())
	{
		(m_pDesign->GetSingleSelectedItem())->EndEdit();
		if (m_pDesign->GetSingleSelectedItem())
		{
			(m_pDesign->GetSingleSelectedItem())->Display();
		}
	}

	m_segment = 1;

}

void CDrawEditItem::RButtonUp(CDPoint p, CDPoint)
{
}

void CDrawEditItem::ContextMenu(CDPoint p, UINT id)
{

	switch (id)
	{
		case IDM_EDITDELITEM:
		{
			if (m_pDesign->IsSelected())
			{
				CJunctionUtils j(m_pDesign);

				selectIterator it = m_pDesign->GetSelectBegin();
				while (it != m_pDesign->GetSelectEnd())
				{
					CDrawingObject *obj = *it;
					j.AddObjectToTodo(obj);

					++it;
				}
				ReleaseSelection();
				m_pDesign->BeginNewChangeSet();
				m_pDesign->SelectDelete();
				j.CheckTodoList(true);
				m_pDesign->Invalidate();
			}
		}
			break;
		default:
			if (!m_segment && m_pDesign->IsSingleItemSelected())
			{
				(m_pDesign->GetSingleSelectedItem())->ContextMenu(p, id);
			}
	}
}

BOOL CDrawEditItem::RButtonDown(CDPoint p, CDPoint s)
{
	// Same selection rules as LButtonDown(), but no moving!
	ClickSelection(p, s);
	EditMethodText = -1;
	InMove = FALSE;

	// Turn off the drag box (if there is one...)
	if (InSelectByDrag)
	{
		Display();
		InSelectByDrag = FALSE;
		m_point_a = m_point_b = CDPoint(0, 0);
	}

	// Get the current location of the mouse
	CPoint mp;
	GetCursorPos(&mp);

	// Now bring up the context menu..
	CMenu menu;
	if (!m_segment && m_pDesign->IsSingleItemSelected())
	{
		menu.LoadMenu( (m_pDesign->GetSingleSelectedItem())->GetContextMenu());
	}
	else
	{
		menu.LoadMenu(IDR_EDITTOOL);
	}

	// Group and module commands (as in the Object menu)
	CMenu *pPopup = menu.GetSubMenu(0);
	const bool any_selected = m_pDesign->IsSelected() != FALSE;
	const bool group_selected = m_pDesign->GetSelectedGroup() != 0;
	const bool group_open = m_pDesign->GetOpenGroup() != 0;
	if (any_selected || group_open)
	{
		pPopup->AppendMenu(MF_SEPARATOR);
	}
	if (any_selected && !m_pDesign->IsSingleItemSelected())
	{
		pPopup->AppendMenu(MF_STRING, IDM_OBJECT_GROUP, _T("Create Group\tCtrl+G"));
	}
	if (group_selected)
	{
		pPopup->AppendMenu(MF_STRING, IDM_MODULE_EDIT, _T("Edit Group\tDouble-click"));
		pPopup->AppendMenu(MF_STRING, IDM_MODULE_UNGROUP, _T("Ungroup\tCtrl+Shift+G"));
	}
	if (group_open)
	{
		pPopup->AppendMenu(MF_STRING, IDM_MODULE_FINISHEDIT, _T("Finish Editing Group\tEsc"));
	}
	if (any_selected)
	{
		pPopup->AppendMenu(MF_STRING, IDM_SPECIAL_CREATEMODULE, _T("Create Module..."));
	}

	// Own colour for components, wires, cables, polygons and rectangles
	if (m_pDesign->IsColorableSelected())
	{
		CMenu colour;
		colour.CreatePopupMenu();
		colour.AppendMenu(MF_STRING, IDM_COLOR_CONSAT, _T("Consat"));
		colour.AppendMenu(MF_STRING, IDM_COLOR_FACTORY, _T("Factory"));
		colour.AppendMenu(MF_STRING, IDM_COLOR_CUSTOM, _T("Custom..."));
		colour.AppendMenu(MF_SEPARATOR);
		colour.AppendMenu(MF_STRING, IDM_COLOR_DEFAULT, _T("Default Colour"));
		pPopup->AppendMenu(MF_SEPARATOR);
		pPopup->AppendMenu(MF_POPUP, (UINT_PTR)colour.Detach(), _T("Colour"));
	}

	pPopup->TrackPopupMenu(TPM_LEFTALIGN | TPM_RIGHTBUTTON, mp.x, mp.y, AfxGetMainWnd(), NULL);

	return TRUE;
}

void CDrawEditItem::EndSelection()
{
	m_drag_utils.End(false);

	// If necessary end the selected item
	if (!m_segment)
	{
		if (m_pDesign->IsSingleItemSelected())
		{
			(m_pDesign->GetSingleSelectedItem())->EndEdit();
		}

		if (m_pDesign->IsSingleItemSelected())
		{
			(m_pDesign->GetSingleSelectedItem())->Display();
		}
	}

	// Unselect the last object
	m_pDesign->UnSelect();
	UpdateModulePanel();
	m_segment = 1;
}

void CDrawEditItem::ChangeDir(int NewDir)
{
	if (!m_pDesign->IsSelected()) return;

	BOOL storeUndo = m_pDesign->GetEdit()->GetType() == GetType();

	if (storeUndo)
	{
		m_pDesign->BeginNewChangeSet();
	}

	// Center drawing inside view
	selectIterator it = m_pDesign->GetSelectBegin();
	CDrawingObject *obj = *it;
	CDRect ext;//(obj->m_point_a.x,obj->m_point_a.y,obj->m_point_b.x,obj->m_point_b.y);
	BOOL found = FALSE;
	ext.NormalizeRect();
	while (it != m_pDesign->GetSelectEnd())
	{
		obj = (CDrawingObject *) *it;
		if (!obj->IsConstruction())
		{
			if (storeUndo)
			{
				m_pDesign->MarkChangeForUndo(obj);
			}

			CDRect box(obj->m_point_a.x, obj->m_point_a.y, obj->m_point_b.x, obj->m_point_b.y);
			box.NormalizeRect();

			if (!found)
			{
				ext = box;
				found = TRUE;
			}
			else
			{
				if (ext.left > box.left) ext.left = box.left;

				if (ext.top > box.top) ext.top = box.top;

				if (ext.right < box.right) ext.right = box.right;

				if (ext.bottom < box.bottom) ext.bottom = box.bottom;
			}
		}
		++it;
	}

	if (found)
	{
		// Find the centre of rotation
		CDPoint centre = m_pDesign->m_snap.Snap(CDPoint( (ext.left + ext.right) / 2, (ext.top + ext.bottom) / 2));

		//
		// Compensate rotation centre when centre was snapped to grid.
		// This does not work correctly in all situation,
		// but better than no correction at all.
		//

		double grid = m_pDesign->m_snap.GetGrid();
		if (grid != 0)
		{
			CDPoint topleft = m_pDesign->m_snap.Snap(CDPoint(ext.left, ext.top));
			CDPoint rightbottom = m_pDesign->m_snap.Snap(CDPoint(ext.right, ext.bottom));

			// Snapped horizontally to grid?
			if (centre.x != (topleft.x + rightbottom.x) / 2)
			{
				if (centre.y == (topleft.y + rightbottom.y) / 2) centre += CDPoint(grid, 0);
			}
			// Snapped vertically to grid?
			else if (centre.y != (topleft.y + rightbottom.y) / 2)
			{
				if (centre.x == (topleft.x + rightbottom.x) / 2) centre += CDPoint(0, grid);
			}
		}

		//if (m_pDesign->IsSingleItemSelected())
		//{
		//	selectIterator it = m_pDesign->GetSelectBegin();
		//	if ((*it)->GetType() == xMethodEx3)
		//	{
		//		centre = CDPoint(0, 0);
		//	}
		//}

		CJunctionUtils j(m_pDesign);

		it = m_pDesign->GetSelectBegin();
		while (it != m_pDesign->GetSelectEnd())
		{
			CDrawingObject *obj = *it;
			if (!obj->IsConstruction())
			{
				j.AddObjectToTodo(obj);
				obj->Rotate(centre, NewDir);
				j.AddObjectToTodo(obj);
			}
			++it;
		}

		j.CheckTodoList(false);

		Rotate(centre, NewDir);

		Display();

		m_pDesign->Invalidate();
	}
}

