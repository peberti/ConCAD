/*
 * Project:		TinyCAD program for schematic capture
 *				https://www.tinycad.net
 * Copyright:	© 1994-2019 Matt Pyne
 * License:		Lesser GNU Public License 2.1 (LGPL)
 *				http://www.opensource.org/licenses/lgpl-license.html
 */

#include "stdafx.h"
#include "ListOfStyles.h"
#include "Colour.h"

//=========================================================================
//== ctor/dtor/initializing                                              ==
//=========================================================================

//-------------------------------------------------------------------------
ListOfStyles::ListOfStyles()
{
	Init();
}
//-------------------------------------------------------------------------
ListOfStyles::ListOfStyles(const ListOfStyles& oStyle)
{
	Init(oStyle.m_oStyle.Style, oStyle.m_oStyle.Thickness, oStyle.m_oStyle.Colour);
}
//-------------------------------------------------------------------------
ListOfStyles::ListOfStyles(LineStyle s)
{
	Init(s.Style, s.Thickness, s.Colour);
}
//-------------------------------------------------------------------------
ListOfStyles::ListOfStyles(Int32 nStyle, double nThickness, COLORREF crLine)
{
	Init(nStyle, nThickness, crLine);
}
//-------------------------------------------------------------------------
ListOfStyles::~ListOfStyles()
{
}
//-------------------------------------------------------------------------
//-- The default line style
void ListOfStyles::Init()
{
	Init(PS_SOLID, 1, cBLACK);
}
//-------------------------------------------------------------------------
void ListOfStyles::Init(Int32 nStyle, double nThickness, COLORREF crLine)
{
	m_oStyle.Style = nStyle;
	m_oStyle.Thickness = nThickness;
	m_oStyle.Colour = crLine;
}
//-------------------------------------------------------------------------

//=========================================================================
//== accessor/mutator                                                    ==
//=========================================================================
//-- Get the data associated with this resource
LineStyle* ListOfStyles::GetLineStylePtr()
{
	return &m_oStyle;
}
//-------------------------------------------------------------------------

//=========================================================================
//== serialization                                                       ==
//=========================================================================

//-------------------------------------------------------------------------
void ListOfStyles::ReadNative(CStream& oStream)
{
	Init();

	// The legacy binary layout: three 32-bit values
	struct
	{
		Int32 Style;
		Int32 Thickness;
		COLORREF Colour;
	} legacy;
	oStream.Read(&legacy, sizeof(legacy));
	Init(legacy.Style, legacy.Thickness, legacy.Colour);
}
//-------------------------------------------------------------------------
void ListOfStyles::Read(CXMLReader& xml, hSTYLE& nID)
{
	CString name;

	Init();

	xml.getAttribute(_T("id"), nID);
	xml.intoTag();

	while (xml.nextTag(name))
	{
		if (name == _T("STYLE"))
		{
			xml.getChildData(m_oStyle.Style);
		}
		else if (name == _T("COLOR"))
		{
			xml.getChildData(m_oStyle.Colour);
		}
		else if (name == _T("THICKNESS"))
		{
			int whole = 1;
			xml.getChildData(whole);
			m_oStyle.Thickness = whole;
		}
		else if (name == _T("THICKNESS_EXACT"))
		{
			// ConCAD: a thickness with decimals (written after THICKNESS)
			double exact = 0;
			xml.getChildData(exact);
			if (exact > 0)
			{
				m_oStyle.Thickness = exact;
			}
		}
	}

	xml.outofTag();
}
//-------------------------------------------------------------------------
void ListOfStyles::Write(CXMLWriter& xml) const
{
	xml.addTag(_T("STYLE"), m_oStyle.Style);
	xml.addTag(_T("COLOR"), m_oStyle.Colour);
	// THICKNESS stays a whole number for older readers; a thickness with
	// decimals is added as THICKNESS_EXACT only when it is needed.
	int whole = static_cast<int>(floor(m_oStyle.Thickness + 0.5));
	if (whole < 1)
	{
		whole = 1;
	}
	xml.addTag(_T("THICKNESS"), whole);
	if (fabs(m_oStyle.Thickness - whole) > 0.001)
	{
		xml.addTag(_T("THICKNESS_EXACT"), LineStyle::FormatThickness(m_oStyle.Thickness));
	}
}
//-------------------------------------------------------------------------
bool LineStyle::ParseThickness(CString s, double& t)
{
	s.Trim();
	s.Replace(_T(','), _T('.'));
	TCHAR* end = nullptr;
	const double v = _tcstod(s, &end);
	if (s.IsEmpty() || end == nullptr || *end != 0 || !(v > 0))
	{
		t = 1;
		return false;
	}
	t = floor(v * 10.0 + 0.5) / 10.0;
	if (t < 0.1)
	{
		t = 0.1;
	}
	return true;
}
//-------------------------------------------------------------------------
CString LineStyle::FormatThickness(double t)
{
	CString s;
	s.Format(_T("%.1f"), t);
	if (s.Right(2) == _T(".0"))
	{
		s = s.Left(s.GetLength() - 2);
	}
	return s;
}
//-------------------------------------------------------------------------
void ListOfStyles::LoadItem(CConCadDoc*, CStream& oStream, hRESOURCE nID)
{
	ListOfStyles oStyle;

	oStyle.ReadNative(oStream);

	Add(new ListOfStyles(oStyle), nID);
}
//-------------------------------------------------------------------------
void ListOfStyles::SaveItemXML(CConCadDoc*, CXMLWriter &xml)
{
	Write(xml);
}
//-------------------------------------------------------------------------
void ListOfStyles::LoadItemXML(CConCadDoc*, CXMLReader& xml)
{
	ListOfStyles oStyle;
	hSTYLE nID;

	oStyle.Read(xml, nID);

	Add(new ListOfStyles(oStyle), nID);
}
//-------------------------------------------------------------------------

//=========================================================================
//== Comparison                                                          ==
//=========================================================================

//-------------------------------------------------------------------------
// The resource for line styles
BOOL ListOfStyles::Compare(CDocResource* o)
{
#define  pStyle (((ListOfStyles *)o)->m_oStyle)

	return 	(pStyle.Style     == m_oStyle.Style &&
		 	fabs(pStyle.Thickness - m_oStyle.Thickness) < 0.001 &&
		 	pStyle.Colour    == m_oStyle.Colour );
}
//-------------------------------------------------------------------------
