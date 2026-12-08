/*
 * ConCAD: how the grids are drawn (Options -> Settings -> Grid)
 * License:		Lesser GNU Public License 2.1 (LGPL)
 */

#pragma once

#include "Registry.h"

// The look of the snap grid (dots) and of the second grid (small crosses,
// only drawn - no snapping).  User settings in the registry, read once and
// kept here so painting does not read the registry.
struct CGridLook
{
	COLORREF colour; // snap grid dots
	int weight; // 1..3: dot size in pixels
	bool show2; // the second grid
	double spacing2; // its spacing in mm
	COLORREF colour2;
	int weight2; // 1..3: line width of its crosses

	static CGridLook& Get()
	{
		static CGridLook look;
		static bool loaded = false;
		if (!loaded)
		{
			loaded = true;
			look.colour = (COLORREF) CRegistry::GetInt(_T("GridColour"), RGB(0, 0, 0));
			look.weight = ClampWeight(CRegistry::GetInt(_T("GridWeight"), 1));
			look.show2 = CRegistry::GetInt(_T("Grid2Show"), 0) != 0;
			look.spacing2 = CRegistry::GetDouble(_T("Grid2Spacing"), 10.0);
			look.colour2 = (COLORREF) CRegistry::GetInt(_T("Grid2Colour"), RGB(160, 160, 160));
			look.weight2 = ClampWeight(CRegistry::GetInt(_T("Grid2Weight"), 1));
			if (look.spacing2 <= 0)
			{
				look.spacing2 = 10.0;
			}
		}
		return look;
	}

	void Save() const
	{
		CRegistry::Set(_T("GridColour"), (int) colour);
		CRegistry::Set(_T("GridWeight"), weight);
		CRegistry::Set(_T("Grid2Show"), show2 ? 1 : 0);
		CRegistry::Set(_T("Grid2Spacing"), spacing2);
		CRegistry::Set(_T("Grid2Colour"), (int) colour2);
		CRegistry::Set(_T("Grid2Weight"), weight2);
	}

	static int ClampWeight(int w)
	{
		return w < 1 ? 1 : w > 3 ? 3 : w;
	}
};
