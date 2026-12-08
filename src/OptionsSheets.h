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

// OptionsSheets.h : header file
//

#ifndef __OPTIONSSHEETS_H__
#define __OPTIONSSHEETS_H__

#include <vector>

/////////////////////////////////////////////////////////////////////////////
// COptionsGrid dialog

class CConCadDoc;

class COptionsGrid: public CPropertyPage
{
	DECLARE_DYNCREATE( COptionsGrid)

	// Construction
public:
	COptionsGrid();
	~COptionsGrid();

	// Dialog Data
	//{{AFX_DATA(COptionsGrid)
	enum
	{
		IDD = IDD_GRID
	};
	// NOTE - ClassWizard will add data members here.
	//    DO NOT EDIT what you see in these blocks of generated code !
	//}}AFX_DATA

	CConCadDoc *GetDocument();
	void OnChange();

	double Grid;
	BOOL ShowGrid;
	BOOL SnapGrid;
	int Units;

	// The look of the grid and the second grid (CGridLook)
	CMFCColorButton m_colour;
	CMFCColorButton m_colour2;
	CComboBox m_weight;
	CComboBox m_weight2;

	// Overrides
	// ClassWizard generate virtual function overrides
	//{{AFX_VIRTUAL(COptionsGrid)
public:
	virtual BOOL OnApply();
protected:
	virtual void DoDataExchange(CDataExchange* pDX); // DDX/DDV support
	//}}AFX_VIRTUAL

	// Implementation
protected:
	// Generated message map functions
	//{{AFX_MSG(COptionsGrid)
	virtual BOOL OnInitDialog();
	afx_msg void OnMm();
	afx_msg void OnInches();
	//}}AFX_MSG
	DECLARE_MESSAGE_MAP()

public:
	afx_msg void OnBnClickedSnap();
};

/////////////////////////////////////////////////////////////////////////////
// COptionsAutosnap dialog

class COptionsAutosnap: public CPropertyPage
{
	DECLARE_DYNCREATE( COptionsAutosnap)

	// Construction
public:
	COptionsAutosnap();
	~COptionsAutosnap();

	CConCadDoc *GetDocument();

	// Dialog Data
	//{{AFX_DATA(COptionsAutosnap)
	enum
	{
		IDD = IDD_AUTOSNAP
	};
	CEdit m_Range_Ctrl;
	BOOL m_Autodrag_Enable;
	BOOL m_Autosnap_Enable;
	int m_Autosnap_Range;
	CString m_Units;
	BOOL m_Autojunc_Enable;
	//}}AFX_DATA

	int Units;

	// Overrides
	// ClassWizard generate virtual function overrides
	//{{AFX_VIRTUAL(COptionsAutosnap)
public:
	virtual BOOL OnApply();
	virtual BOOL OnSetActive();
protected:
	virtual void DoDataExchange(CDataExchange* pDX); // DDX/DDV support
	//}}AFX_VIRTUAL

	// Implementation
protected:
	// Generated message map functions
	//{{AFX_MSG(COptionsAutosnap)
	virtual BOOL OnInitDialog();
	afx_msg void OnAutosnapEnable();
	//}}AFX_MSG
	DECLARE_MESSAGE_MAP()

};
//=========================================================================


//*************************************************************************
//*                                                                       *
//*                                                                       *
//*                                                                       *
//*************************************************************************
class COptionsAutoSave: public CPropertyPage
{
	DECLARE_DYNCREATE( COptionsAutoSave)

	typedef CPropertyPage super;

	enum
	{
		IDD = IDD_AUTOSAVE
	};

	//-- Time in minutes between autosave events
private:
	int m_nDelay;

	//-- Indicates if autobackup is enabled
	BOOL m_bIsEnabled;

	//-- spinbutton for altering m_nDelay in the range
	//-- between 1 and 60 minutes
	CSpinButtonCtrl* m_spnDelay;

	//-- Checkbox control for changing m_bIsAutoSave
	CButton* m_btnSave;

	//-- Label control for displaying m_nDelay value
	CEdit* m_wndBuddy;

	//=====================================================================
	//== constructor/destructor/initializing                             ==
	//=====================================================================
public:
	COptionsAutoSave();
protected:
	virtual BOOL OnInitDialog();

	//=====================================================================
	//== Message handling                                                ==
	//=====================================================================
private:
	void OnChange();

	//-- Handels OK and APPLY button, but no Escape
public:
	virtual BOOL OnApply();

	DECLARE_MESSAGE_MAP()
};

/////////////////////////////////////////////////////////////////////////////
// COptionsDrawing dialog - drawing-default preferences (wire/cable widths,
// new-note defaults; colours/component font/grid added in later stages)

class COptionsDrawing: public CPropertyPage
{
	DECLARE_DYNCREATE( COptionsDrawing)

public:
	COptionsDrawing();
	~COptionsDrawing();

	CConCadDoc *GetDocument();

	enum
	{
		IDD = IDD_OPTIONS_DRAWING
	};

	int      m_wireWidth;
	int      m_cableWidth;
	BOOL     m_noteFill;
	int      m_noteBorder;     // CDrawNoteText::BorderStyle
	COLORREF m_noteFillColour; // Options -> Colours: Note fill
	COLORREF m_noteLineColour; // Options -> Colours: Note line
	LOGFONT  m_compFont;
	int      m_compSize;   // percent of the pin text
	BOOL     m_askTitleBlock;

	virtual BOOL OnApply();

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();
	void UpdateFontLabel();
	afx_msg void OnCompFont();
	afx_msg void OnNoteFill();
	afx_msg void OnNoteFillColour();
	afx_msg void OnNoteLineColour();
	afx_msg void OnNoteBorder();
	bool PickColour(COLORREF& c);
	afx_msg void OnDrawItem(int nIDCtl, LPDRAWITEMSTRUCT lpDrawItemStruct);
	DECLARE_MESSAGE_MAP()
};

// Options -> Settings -> File Names: default names of a new design and of
// the exported BoM (CHANGES.md §53)
class COptionsFileNames: public CPropertyPage
{
public:
	COptionsFileNames();

	enum
	{
		IDD = IDD_OPTIONS_FILENAMES
	};

	CString m_drawing;
	CString m_bom;

	virtual BOOL OnApply();

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();
	afx_msg void OnDefaults();
	DECLARE_MESSAGE_MAP()
};

#endif // __OPTIONSSHEETS_H__
