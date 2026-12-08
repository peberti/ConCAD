/*
 * Project:		TinyCAD program for schematic capture
 *				https://www.tinycad.net
 * Copyright:	© 1994-2019 Matt Pyne
 * License:		Lesser GNU Public License 2.1 (LGPL)
 *				http://www.opensource.org/licenses/lgpl-license.html
 */

#pragma once

#include "NewTypes.h"
#include "DocResource.h"

//*************************************************************************
//*                                                                       *
//*                Storage of line style                                  *
//*                                                                       *
//*************************************************************************
// The line style type
typedef hRESOURCE hSTYLE;

//=========================================================================
class LineStyle
{
public:
	Int32 Style;
public:
	// In drawing units (0.2 mm), in steps of 0.1.  1 = hairline on screen.
	double Thickness;
public:
	COLORREF Colour;

	// Thickness as typed in Tool Options: "1", "1.5" (accepts ',' too).
	// Rounded to 0.1, at least 0.1; false (and 1) if not a number.
	static bool ParseThickness(CString s, double& t);
	static CString FormatThickness(double t);
};
//=========================================================================
// Storage of line style settings
class ListOfStyles: public CDocResource
{
	typedef CDocResource super;

	//-- The Line style this describes
private:
	LineStyle m_oStyle;

	//=====================================================================
	//== ctor/dtor/initializing                                          ==
	//=====================================================================
public:
	ListOfStyles();
public:
	ListOfStyles(const ListOfStyles& oStyle);
public:
	ListOfStyles(LineStyle s);
public:
	ListOfStyles(Int32 nStyle, double nThickness, COLORREF crLine);
public:
	virtual ~ListOfStyles();
private:
	void Init();
private:
	void Init(Int32 nStyle, double nThickness, COLORREF crLine);

	//=====================================================================
	//== accessor/mutator                                                ==
	//=====================================================================
	//-- Get the data associated with this resource
public:
	LineStyle* GetLineStylePtr();

	//=====================================================================
	//== serialization                                                   ==
	//=====================================================================
public:
	virtual void ReadNative(CStream& oStream);
public:
	virtual void Read(CXMLReader& xml, hSTYLE& nID);
public:
	virtual void Write(CXMLWriter& xml) const;

public:
	virtual void SaveItemXML(CConCadDoc*, CXMLWriter& xml);
public:
	virtual void LoadItem(CConCadDoc*, CStream &, hRESOURCE);
public:
	virtual void LoadItemXML(CConCadDoc*, CXMLReader& xml);

	//=====================================================================
	//== Comparision                                                     ==
	//=====================================================================
	//-- Compare this resource with another resource of the same type
public:
	virtual BOOL Compare(CDocResource *);
};
//=========================================================================
