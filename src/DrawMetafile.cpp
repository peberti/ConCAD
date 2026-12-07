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
#include "revision.h"

#include "ImageMetafile.h"
#include "ImagePNG.h"
#include "ImageJpeg.h"
#include "ImageSvg.h"

// The Constructor
CDrawMetaFile::CDrawMetaFile(CConCadDoc *pDesign) :
	CDrawRectOutline(pDesign)
{
	m_segment = 1;
	m_metafile = -1;
	m_point_a = CDPoint(30, 30);
	m_point_b = CDPoint(130, 130);
	m_lock_aspect = true;
}

CDrawMetaFile::~CDrawMetaFile()
{
}

void CDrawMetaFile::setMetaFile(HENHMETAFILE data)
{
	HENHMETAFILE copy = CopyEnhMetaFile(data, NULL);

	ENHMETAHEADER hdr;
	GetEnhMetaFileHeader(data, sizeof (hdr), &hdr);

	double width = fabs(static_cast<double> (hdr.rclFrame.left - hdr.rclFrame.right));
	double height = fabs(static_cast<double> (hdr.rclFrame.bottom - hdr.rclFrame.top));

	m_point_b.x = fabs(static_cast<double> (m_point_b.y - m_point_a.y)) * height / width;

	m_metafile = m_pDesign->GetOptions()->AddMetaFile(new CImageMetafile(copy));
}

bool CDrawMetaFile::setBitmap(CBitmap &bitmap)
{
	CImagePNG *i = new CImagePNG();
	i->ImportBitmap(bitmap);
	m_metafile = m_pDesign->GetOptions()->AddMetaFile(i);

	return true;
}

bool CDrawMetaFile::setImageFile(const TCHAR *filename)
{
	CTCImage *i = NULL;

	// Determine the image type
	TCHAR* ext = (TCHAR *) _tcsrchr(filename, '.');
	if (!ext)
	{
		AfxMessageBox(_T("Unknown image file type"));
		return false;
	}

	// Special case...
	if (_tcsicmp(ext, _T(".bmp")) == 0)
	{
		// Create the png
		CImagePNG *p = new CImagePNG;
		if (!p->ImportBMP(filename))
		{
			return false;
		}

		m_metafile = m_pDesign->GetOptions()->AddMetaFile(p);
		return true;
	}

	// First read in the file
	FILE *fin;
	errno_t err;
	err = _tfopen_s(&fin, filename, _T("rb"));
	if (!fin || (err != 0))
	{
		AfxMessageBox(_T("Cannot open file"));
		return false;
	}

	// Get the file length
	fseek(fin, 0, SEEK_END);
	size_t bytes = (size_t) ftell(fin);
	fseek(fin, 0, SEEK_SET);

	// Read in the data
	unsigned char *buffer = new unsigned char[bytes];
	bytes = fread(buffer, 1, bytes, fin);

	// Close the file
	fclose(fin);

	if (_tcsicmp(ext, _T(".png")) == 0)
	{
		i = new CImagePNG;
	}
	else if (_tcsicmp(ext,_T(".jpeg")) == 0
			||	 _tcsicmp(ext,_T(".jpg")) == 0
			||	 _tcsicmp(ext,_T(".jpe")) == 0)
	{
		i = new CImageJpeg;
	}
	else if (_tcsicmp(ext, _T(".emf")) == 0)
	{
		// Create a metafile
		i = new CImageMetafile;
	}
	else if (_tcsicmp(ext, _T(".svg")) == 0)
	{
		i = new CImageSvg;
		if (!i->SetCompressedData(buffer, bytes))
		{
			delete i;
			AfxMessageBox(_T("Cannot read this SVG file (it is empty or not valid SVG)"));
			return false;
		}
		m_metafile = m_pDesign->GetOptions()->AddMetaFile(i);
		return true;
	}
	else
	{
		AfxMessageBox(_T("Unknown image file type"));
		return false;
	}

	// Read in the buffer
	i->SetCompressedData(buffer, bytes);
	m_metafile = m_pDesign->GetOptions()->AddMetaFile(i);

	return true;
}

void CDrawMetaFile::determineSize(CDC &dc)
{
	CTCImage *pImage = m_pDesign->GetOptions()->GetImage(m_metafile);
	if (pImage)
	{
		const int max_dim = 500;
		CSize sz = pImage->GetSize(dc);
		if (sz.cx > max_dim)
		{
			sz.cy = (max_dim * sz.cy) / sz.cx;
			sz.cx = max_dim;
		}
		if (sz.cy > max_dim)
		{
			sz.cx = (max_dim * sz.cx) / sz.cy;
			sz.cy = max_dim;
		}

		m_point_b.x = m_point_a.x + sz.cx;
		m_point_b.y = m_point_a.y + sz.cy;
	}
}

ObjType CDrawMetaFile::GetType()
{
	return xMetaFile;
}

CString CDrawMetaFile::GetName() const
{
	return "MetaFile";
}

void CDrawMetaFile::TagResources()
{
	m_pDesign->GetOptions()->TagMetaFile(m_metafile);
}

BOOL CDrawMetaFile::RButtonDown(CDPoint p, CDPoint s)
{
	BOOL r = !m_segment;

	Display();
	m_segment = 1;

	return r;
}

// Load the rectange from a file
void CDrawMetaFile::Load(CStream& archive)
{
	// Read in the location
	m_point_a = ReadPoint(archive);
	m_point_b = ReadPoint(archive);
	archive >> m_metafile;
	m_metafile = m_pDesign->GetOptions()->GetNewMetaFileNumber(m_metafile);
	m_lock_aspect = false;
}

const TCHAR* CDrawMetaFile::GetXMLTag()
{
	return _T("METAFILE");
}

// Load and save to an XML file
void CDrawMetaFile::SaveXML(CXMLWriter &xml)
{
	xml.addTag(GetXMLTag());

	xml.addAttribute(_T("a"), CDPoint(m_point_a));
	xml.addAttribute(_T("b"), CDPoint(m_point_b));
	xml.addAttribute(_T("id"), m_metafile);
	if (m_lock_aspect)
	{
		// Only when locked: older builds ignore it
		xml.addAttribute(_T("lock"), 1);
	}

	xml.closeTag();

}

void CDrawMetaFile::LoadXML(CXMLReader &xml)
{
	xml.getAttribute(_T("a"), m_point_a);
	xml.getAttribute(_T("b"), m_point_b);
	xml.getAttribute(_T("id"), m_metafile);
	m_metafile = m_pDesign->GetOptions()->GetNewMetaFileNumber(m_metafile);

	int lock = 0;
	m_lock_aspect = xml.getAttribute(_T("lock"), lock) && lock != 0;

	// Older files may hold an SVG in a box of another aspect ratio; the
	// picture is drawn centred in it, so this does not move anything
	FitBoxToSvg();
}

bool CDrawMetaFile::IsSvg() const
{
	if (m_metafile == -1)
	{
		return false;
	}
	CTCImage *pImage = m_pDesign->GetOptions()->GetImage(m_metafile);
	return pImage != NULL && pImage->GetType() == _T("SVG");
}

void CDrawMetaFile::FitBoxToSvg()
{
	if (!IsSvg())
	{
		return;
	}
	double svg_w = 0, svg_h = 0;
	CImageSvg *pSvg = static_cast<CImageSvg*> (m_pDesign->GetOptions()->GetImage(m_metafile));
	if (!pSvg->GetNaturalSize(svg_w, svg_h) || svg_w <= 0 || svg_h <= 0)
	{
		return;
	}

	CDRect rect(m_point_a.x, m_point_a.y, m_point_b.x, m_point_b.y);
	rect.NormalizeRect();
	const double box_w = rect.right - rect.left;
	const double box_h = rect.bottom - rect.top;
	if (box_w <= 0 || box_h <= 0)
	{
		return;
	}

	// Same fit as the SVG renderer: uniform scale, centred
	const double s = min(box_w / svg_w, box_h / svg_h);
	const double w = svg_w * s;
	const double h = svg_h * s;
	if (fabs(w - box_w) < 1e-6 && fabs(h - box_h) < 1e-6)
	{
		return;
	}
	const double left = rect.left + (box_w - w) / 2;
	const double top = rect.top + (box_h - h) / 2;

	// Keep which of a / b is on which side
	if (m_point_a.x <= m_point_b.x)
	{
		m_point_a.x = left;
		m_point_b.x = left + w;
	}
	else
	{
		m_point_b.x = left;
		m_point_a.x = left + w;
	}
	if (m_point_a.y <= m_point_b.y)
	{
		m_point_a.y = top;
		m_point_b.y = top + h;
	}
	else
	{
		m_point_b.y = top;
		m_point_a.y = top + h;
	}
}

// Selected with the edit tool: show the size / aspect lock panel
void CDrawMetaFile::BeginEdit(BOOL re_edit)
{
	m_segment = 1;
	if (re_edit)
	{
		g_EditToolBar.m_ImageEdit.Open(m_pDesign, this);
	}
}

void CDrawMetaFile::EndEdit()
{
	Display();
	if (g_EditToolBar.m_pCurrentTool == &g_EditToolBar.m_ImageEdit && g_EditToolBar.m_ImageEdit.getObject() == this)
	{
		g_EditToolBar.m_ImageEdit.Close();
	}
}

double CDrawMetaFile::GetWidthMM() const
{
	return CDPoint::makeXMLUnits(fabs(m_point_b.x - m_point_a.x));
}

double CDrawMetaFile::GetHeightMM() const
{
	return CDPoint::makeXMLUnits(fabs(m_point_b.y - m_point_a.y));
}

void CDrawMetaFile::SetSizeMM(double width, double height)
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
	FitBoxToSvg();

	Display();
}

// Dragging a handle: with the aspect ratio locked a corner handle scales
// the image about the opposite corner, and a side handle scales it about
// the middle of the opposite side
void CDrawMetaFile::MoveField(int w, CDPoint r)
{
	CDRect rect(m_point_a.x, m_point_a.y, m_point_b.x, m_point_b.y);
	rect.NormalizeRect();
	const double old_w = rect.right - rect.left;
	const double old_h = rect.bottom - rect.top;

	if (!IsAspectLocked() || w == 11 || w == CRectTracker::hitMiddle || old_w <= 0 || old_h <= 0)
	{
		CDrawRectOutline::MoveField(w, r);
		g_EditToolBar.m_ImageEdit.Refresh(this);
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
	FitBoxToSvg();

	Display();
	g_EditToolBar.m_ImageEdit.Refresh(this);
}

void CDrawMetaFile::Paint(CContext &dc, paint_options options)
{

	CDPoint sma = m_point_a;
	CDPoint smb = m_point_b;

	CDRect drect(sma.x, sma.y, smb.x, smb.y);
	CRect rect = dc.GetTransform().Scale(drect);
	int rotmir = dc.GetTransform().GetRotMir();

	CTCImage *pImage = m_pDesign->GetOption().GetImage(m_metafile);
	if (pImage && pImage->GetType() == _T("SVG"))
	{
		static_cast<CImageSvg*> (pImage)->PaintVector(dc, sma, smb, m_pDesign->GetDetails());
	}
	else if (pImage)
	{
		pImage->Paint(*dc.GetDC(), rect, rotmir);
	}
	else
	{
		CTCImage::PaintInvalid(*dc.GetDC(), rect);
	}
}

// Store the rectangle in the drawing
CDrawingObject *CDrawMetaFile::Store()
{
	CDrawMetaFile *NewObject;

	NewObject = new CDrawMetaFile(m_pDesign);
	*NewObject = *this;

	m_pDesign->Add(NewObject);

	m_segment = 1;

	return NewObject;
}

