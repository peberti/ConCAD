/*
 * ConCAD: Tool Options panel for a selected image (size in mm, aspect lock)
 * License:		Lesser GNU Public License 2.1 (LGPL)
 */

#pragma once

#include "Diag.h"

class CDrawMetaFile;

// Shows the image's width and height in mm and its "Lock aspect ratio"
// flag.  A typed size is applied on Enter or when the field loses focus;
// with the lock on, changing one dimension changes the other with it.
class CEditDlgImageEdit: public CEditDlg
{
public:
	CEditDlgImageEdit();

	enum
	{
		IDD = IDD_IMAGE_EDIT
	};

	void Create();
	void Open(CConCadDoc *pDesign, CDrawingObject *pObject);

	// The image was resized on the drawing: show its new size
	void Refresh(CDrawingObject *pObject);

	// Enter applies the typed value instead of closing the panel
	void OnOK();

protected:
	bool m_reading; // Open / Refresh are filling the fields

	CDrawMetaFile *GetImage();
	bool IsShowingThis() const;
	void ShowSize();
	void Apply(int changed);
	static bool ParseMM(const CString &s, double &mm);
	static CString FormatMM(double mm);

	afx_msg void OnKillfocusWidth();
	afx_msg void OnKillfocusHeight();
	afx_msg void OnLock();
	DECLARE_MESSAGE_MAP()
};
