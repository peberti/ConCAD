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

// This handles the actual drawing of objects

#include "stdafx.h"
#include <math.h>
#include "ConCadView.h"
#include "diag.h"
#include "colour.h"
#include "option.h"

/////// The CDrawRectOutline class /////////


// Redraw this object (including the handles)
void CDrawRectOutline::Display(BOOL erase)
{
	CDRect r(m_point_a.x, m_point_a.y, m_point_b.x, m_point_b.y);
	m_pDesign->InvalidateRect(r, erase, 10);
}

void CDrawRectOutline::PaintHandles(CContext &dc)
{
	// Put some handles around this object
	CDRect r(m_point_a.x, m_point_a.y, m_point_b.x, m_point_b.y);

	dc.PaintTracker(r);
}

// Move fields of this object about
int CDrawRectOutline::IsInsideField(CDPoint p)
{
	CPoint q(m_pDesign->GetTransform().Scale(p));
	CRect rect(m_pDesign->GetTransform().Scale(CDRect(m_point_a.x, m_point_a.y, m_point_b.x, m_point_b.y)));

	rect.NormalizeRect();
	CRectTracker tracker(rect, CRectTracker::dottedLine | CRectTracker::resizeOutside);
	int r = tracker.HitTest(q);

	if (r == 8)
	{
		r = 11;
	}
	return r;
}

// Dragging a handle without keeping the aspect ratio
void CDrawRectOutline::MoveFieldFree(int w, CDPoint r)
{
	Display();

	CDRect rect(m_point_a.x, m_point_a.y, m_point_b.x, m_point_b.y);
	rect.NormalizeRect();

	switch (w)
	{
		case CRectTracker::hitTopLeft:
			rect.left += r.x;
			rect.top += r.y;
			break;
		case CRectTracker::hitTopRight:
			rect.right += r.x;
			rect.top += r.y;
			break;
		case CRectTracker::hitBottomRight:
			rect.right += r.x;
			rect.bottom += r.y;
			break;
		case CRectTracker::hitBottomLeft:
			rect.left += r.x;
			rect.bottom += r.y;
			break;
		case CRectTracker::hitTop:
			rect.top += r.y;
			break;
		case CRectTracker::hitRight:
			rect.right += r.x;
			break;
		case CRectTracker::hitBottom:
			rect.bottom += r.y;
			break;
		case CRectTracker::hitLeft:
			rect.left += r.x;
			break;
		case 11:
		case CRectTracker::hitMiddle:
			rect += r;
			break;
	}

	if (m_point_a.x < m_point_b.x)
	{
		m_point_a.x = rect.left;
		m_point_b.x = rect.right;
	}
	else
	{
		m_point_b.x = rect.left;
		m_point_a.x = rect.right;
	}

	if (m_point_a.y < m_point_b.y)
	{
		m_point_a.y = rect.top;
		m_point_b.y = rect.bottom;
	}
	else
	{
		m_point_b.y = rect.top;
		m_point_a.y = rect.bottom;
	}

	Display();
}

double CDrawRectOutline::GetWidthMM() const
{
	return CDPoint::makeXMLUnits(fabs(m_point_b.x - m_point_a.x));
}

double CDrawRectOutline::GetHeightMM() const
{
	return CDPoint::makeXMLUnits(fabs(m_point_b.y - m_point_a.y));
}

void CDrawRectOutline::SetSizeMM(double width, double height)
{
	Display();

	const double w = CDPoint::unmakeXMLUnits(width);
	const double h = CDPoint::unmakeXMLUnits(height);

	// Keep the top-left corner, and which of a / b is on which side
	const double left = min(m_point_a.x, m_point_b.x);
	const double top = min(m_point_a.y, m_point_b.y);
	if (m_point_a.x <= m_point_b.x)
	{
		m_point_b.x = left + w;
	}
	else
	{
		m_point_a.x = left + w;
	}
	if (m_point_a.y <= m_point_b.y)
	{
		m_point_b.y = top + h;
	}
	else
	{
		m_point_a.y = top + h;
	}

	Display();
}

// Dragging a handle: with the aspect ratio locked a corner handle scales
// the object about the opposite corner, and a side handle scales it about
// the middle of the opposite side
void CDrawRectOutline::MoveField(int w, CDPoint r)
{
	CDRect rect(m_point_a.x, m_point_a.y, m_point_b.x, m_point_b.y);
	rect.NormalizeRect();
	const double old_w = rect.right - rect.left;
	const double old_h = rect.bottom - rect.top;

	if (!IsAspectLocked() || w == 11 || w == CRectTracker::hitMiddle || old_w <= 0 || old_h <= 0)
	{
		MoveFieldFree(w, r);
		return;
	}

	const double ratio = old_h / old_w;
	const double min_size = 1.0; // one drawing unit (0.2 mm)
	double nw = old_w;
	double nh = old_h;

	switch (w)
	{
		case CRectTracker::hitTopLeft:
			nw -= r.x;
			nh -= r.y;
			break;
		case CRectTracker::hitTopRight:
			nw += r.x;
			nh -= r.y;
			break;
		case CRectTracker::hitBottomRight:
			nw += r.x;
			nh += r.y;
			break;
		case CRectTracker::hitBottomLeft:
			nw -= r.x;
			nh += r.y;
			break;
		case CRectTracker::hitLeft:
			nw -= r.x;
			break;
		case CRectTracker::hitRight:
			nw += r.x;
			break;
		case CRectTracker::hitTop:
			nh -= r.y;
			break;
		case CRectTracker::hitBottom:
			nh += r.y;
			break;
		default:
			return;
	}

	// The dimension that changed most (relative to the image) decides
	const bool by_width = w == CRectTracker::hitLeft || w == CRectTracker::hitRight
		|| (w != CRectTracker::hitTop && w != CRectTracker::hitBottom && fabs(nw - old_w) * ratio >= fabs(nh - old_h));
	if (by_width)
	{
		nw = max(nw, min_size);
		nh = nw * ratio;
	}
	else
	{
		nh = max(nh, min_size);
		nw = nh / ratio;
	}

	Display();

	CDRect n = rect;
	switch (w)
	{
		case CRectTracker::hitTopLeft:
			n.left = rect.right - nw;
			n.top = rect.bottom - nh;
			break;
		case CRectTracker::hitTopRight:
			n.right = rect.left + nw;
			n.top = rect.bottom - nh;
			break;
		case CRectTracker::hitBottomRight:
			n.right = rect.left + nw;
			n.bottom = rect.top + nh;
			break;
		case CRectTracker::hitBottomLeft:
			n.left = rect.right - nw;
			n.bottom = rect.top + nh;
			break;
		case CRectTracker::hitLeft:
		case CRectTracker::hitRight:
			if (w == CRectTracker::hitLeft)
			{
				n.left = rect.right - nw;
			}
			else
			{
				n.right = rect.left + nw;
			}
			n.top = (rect.top + rect.bottom - nh) / 2;
			n.bottom = n.top + nh;
			break;
		case CRectTracker::hitTop:
		case CRectTracker::hitBottom:
			if (w == CRectTracker::hitTop)
			{
				n.top = rect.bottom - nh;
			}
			else
			{
				n.bottom = rect.top + nh;
			}
			n.left = (rect.left + rect.right - nw) / 2;
			n.right = n.left + nw;
			break;
	}

	if (m_point_a.x < m_point_b.x)
	{
		m_point_a.x = n.left;
		m_point_b.x = n.right;
	}
	else
	{
		m_point_b.x = n.left;
		m_point_a.x = n.right;
	}
	if (m_point_a.y < m_point_b.y)
	{
		m_point_a.y = n.top;
		m_point_b.y = n.bottom;
	}
	else
	{
		m_point_b.y = n.top;
		m_point_a.y = n.bottom;
	}

	Display();
}

int CDrawRectOutline::SetCursorEdit(CDPoint p)
{
	return IsInsideField(p);
}

/////// The Object classes /////////


