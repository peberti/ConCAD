/*
 * ConCAD: Tool Options panel for a selected image (size in mm, aspect lock)
 * License:		Lesser GNU Public License 2.1 (LGPL)
 */

#pragma once

#include "Diag.h"

class CDrawRectOutline;

// The Width (mm) / Height (mm) fields and the "Lock aspect ratio" tick of a
// Tool Options panel (controls IDC_IMAGE_WIDTH, IDC_IMAGE_HEIGHT and
// IDC_IMAGE_LOCK), for an image or a rectangle/ellipse.  A typed size is
// applied on Enter or when the field loses focus; with the lock on,
// changing one dimension changes the other with it.
class CRectSizeFields
{
public:
	CRectSizeFields();

	// Fill the fields from the object
	void Show(CDialog &dlg, CDrawRectOutline *pObject);

	// Apply the typed width or height (changed = the control's id)
	void Apply(CDialog &dlg, CConCadDoc *pDesign, CDrawRectOutline *pObject, int changed, bool read_only);

	// The lock tick was clicked
	void OnLock(CDialog &dlg, CConCadDoc *pDesign, CDrawRectOutline *pObject, bool read_only);

	// Enter in one of the size fields: apply it and return true
	bool OnOK(CDialog &dlg, CConCadDoc *pDesign, CDrawRectOutline *pObject, bool read_only);

	// Show / hide all the size controls
	static void ShowControls(CDialog &dlg, bool show);

	static bool ParseMM(const CString &s, double &mm);
	static CString FormatMM(double mm);

private:
	bool m_reading; // Show is filling the fields
};

// Shows the image's width and height in mm and its "Lock aspect ratio" flag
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
	CRectSizeFields m_size;

	CDrawRectOutline *GetImage();
	bool IsShowingThis() const;

	afx_msg void OnKillfocusWidth();
	afx_msg void OnKillfocusHeight();
	afx_msg void OnLock();
	DECLARE_MESSAGE_MAP()
};
