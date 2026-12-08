/*
 TinyCAD program for schematic capture
 Copyright 1994/1995/2002 Matt Pyne.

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

#if !defined(AFX_CONCADVIEW_H__A2D9E56B_4BF2_4F22_98DB_450C36940721__INCLUDED_)
#define AFX_CONCADVIEW_H__A2D9E56B_4BF2_4F22_98DB_450C36940721__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#include "resource.h"
#include "option.h"
#include "context.h"
#include "ruler.h"
#include "object.h"
#include "library.h"
#include "MultiSheetDoc.h"
#include "StreamMemory.h"
#include <memory>
#include "diag.h"
#include "EditToolBar.h"
#include "FolderFrame.h"
#include "drawhierarchicalsymbol.h"

#define STRLEN		2048		//TinyCAD limits strings to this length, including multi-line strings.  This could stand being improved to eliminate the length limit.  Prior to 2.80.04, this was 256.

class Centre;
class CDlgPositionBox;

// A module being placed from the library: its record and drawing data, kept
// so that copy after copy can be placed (CDrawBlockImport::m_module)
struct CModuleToPlace
{
	CSymbolRecord record;
	CStreamMemory data;
	CString source; // its library name "<Type> - <Name>": copies with {No} count per source
};

extern CEditToolbar g_EditToolBar;

class CConCadView: public CFolderView
{
	friend CMultiSheetDoc; //Needs access to centering the screen around ERC objects
protected:
	// create from serialization only
	CConCadView();
	DECLARE_DYNCREATE( CConCadView)

	// Have we captured the mouse control?
	int m_captured;

	// Are we panning with the middle mouse button
	int m_panning;

	// The previous zoom
	double m_old_zoom_factor;

	UINT ClipboardFormat; // The registered clipboard format

	/////////////////////////////////////////////////////////////////////////////
	//

	CStatusBar m_wndStatusBar; // The status bar associated with this window

	CDPoint MousePosition; // The last known mouse position (as a pair of doubles)
	CPoint StartPosition; // The start position of a mouse capture (as a pair of ints)

	// Change the current offset co-ords
	void SetScroll(double, double, bool first = false);

	// Set a new zoom value
	void ChangeZoomFactor(double);
	void SetZoomFactor(double);

	// The rulers
	Ruler *vRuler;
	Ruler *hRuler;

	BOOL m_Printing;
	Transform m_Printing_Transform; // The cache of the transform whilst printing...
	int current_Sheet; // The cache of the current sheet whilst printing...

	Transform &GetTransform();

	// The printing information
	int m_rows;
	int m_cols;
	BOOL m_PrintAllSheets;

	HCURSOR m_mouse_pointers[13];

	void SetTabsFromDocument();

	// Attributes
public:
	CMultiSheetDoc* GetDocument();
	CConCadDoc* GetCurrentDocument();

	// Is the design a write-protected version?  Only viewing and output
	// commands are available then (see OnCmdMsg).
	bool IsWriteProtected();

	// Edit -> Revision History: show/hide the table on the first sheet
	afx_msg void OnEditRevisionHistory();
	afx_msg void OnUpdateEditRevisionHistory(CCmdUI* pCmdUI);

	// Special -> Create Module: store the selection in the module library
	afx_msg void OnSpecialCreateModule();
	afx_msg void OnModuleEdit();
	afx_msg void OnModuleUngroup();
	afx_msg void OnModuleFinishEdit();
	afx_msg void OnObjectGroup();
	afx_msg void OnUpdateObjectGroup(CCmdUI* pCmdUI);
	afx_msg void OnUpdateModuleGroupSelected(CCmdUI* pCmdUI);
	afx_msg void OnUpdateModuleFinishEdit(CCmdUI* pCmdUI);
	afx_msg void OnColorConsat();
	afx_msg void OnColorFactory();
	afx_msg void OnColorCustom();
	afx_msg void OnColorDefault();
	afx_msg void OnUpdateColor(CCmdUI* pCmdUI);
	afx_msg void OnEditCopyText();
	afx_msg void OnEditReplaceText();
	afx_msg void OnEditCutText();
	afx_msg void OnEditDeleteText();
	afx_msg void OnUpdateEditText(CCmdUI* pCmdUI);
	void EditSelectedText(UINT message);
	afx_msg void OnOptionsShortcuts();
	// Insert a module from the library, following the mouse until placed
	void PlaceModule(CLibraryStoreSymbol* theModule);
	// One copy of the module, following the mouse (at: start there)
	static void PlaceModuleCopy(CConCadDoc* pDoc, const std::shared_ptr<CModuleToPlace>& module, const CDPoint* at);
	// {No}: one more than the highest No of the placed copies of source in
	// the whole design (all sheets); 1 for the first
	static int NextModuleNo(CConCadDoc* pDoc, const CString& source);
	virtual BOOL OnCmdMsg(UINT nID, int nCode, void* pExtra, AFX_CMDHANDLERINFO* pHandlerInfo);

protected:
	// Our own version of this function, so that we
	// can set portrait/landscape mode automatically
	BOOL DoPreparePrinting(CPrintInfo* pInfo);

	// The user has changed the current folder
	virtual void OnChangedFolder(int iPage);
	virtual void OnFolderContextMenu();

	// Operations
public:

	// Overrides
	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CConCadView)
public:
	virtual void OnDraw(CDC* pDC); // overridden to draw this view
	virtual BOOL PreCreateWindow(CREATESTRUCT& cs);
	virtual void OnPrepareDC(CDC* pDC, CPrintInfo* pInfo = NULL);
	virtual void OnInitialUpdate();
protected:
	virtual BOOL OnPreparePrinting(CPrintInfo* pInfo);
	virtual void OnBeginPrinting(CDC* pDC, CPrintInfo* pInfo);
	virtual void OnEndPrinting(CDC* pDC, CPrintInfo* pInfo);
	virtual void OnUpdate(CView* pSender, LPARAM lHint, CObject* pHint);
	virtual void OnActivateView(BOOL bActivate, CView* pActivateView, CView* pDeactiveView);
	//}}AFX_VIRTUAL

	// Implementation
public:
	virtual ~CConCadView();
#ifdef _DEBUG
	virtual void AssertValid() const;
	virtual void Dump(CDumpContext& dc) const;
#endif

protected:

	void SetScrollCentre(CDPoint);
	void SetScrollPoint(CDPoint, CPoint);

	// Read and write the	// Create a bitmap for off-screen drawing...
	bool CreateBitmap(CDC &dc, int width, int height);

	// The off-screen drawing bitmap...
	BOOL m_use_offscreen_drawing;
	static CBitmap m_bitmap;
	static int m_bitmap_width;
	static int m_bitmap_height;
	static int m_max_bitmap_size;
	// registry defaults
	void RegistryInit();
	void RegistryRead();

	// Get a symbol from the libraries
	void SetLibEdit(CLibraryStore *NewLibEdit);

	// Clipboard operators
	afx_msg void OnDestroyClipboard();
public:
	BOOL IsClipboardAvailable();
protected:

	// Generated message map functions
protected:
	//{{AFX_MSG(CConCadView)
	afx_msg void OnUpdateEditedit(CCmdUI* pCmdUI);
	afx_msg void OnUpdateBusback(CCmdUI* pCmdUI);
	afx_msg void OnUpdateBusslash(CCmdUI* pCmdUI);
	afx_msg void OnUpdateToolarc(CCmdUI* pCmdUI);
	afx_msg void OnUpdateToolbus(CCmdUI* pCmdUI);
	afx_msg void OnUpdateToolbusname(CCmdUI* pCmdUI);
	afx_msg void OnUpdateToolcircle(CCmdUI* pCmdUI);
	afx_msg void OnUpdateToolconnect(CCmdUI* pCmdUI);
	afx_msg void OnUpdateToolorigin(CCmdUI* pCmdUI);
	afx_msg void OnUpdateToolget(CCmdUI* pCmdUI);
	afx_msg void OnUpdateTooljunc(CCmdUI* pCmdUI);
	afx_msg void OnUpdateToollabel(CCmdUI* pCmdUI);
	afx_msg void OnUpdateToolHierarchical(CCmdUI* pCmdUI);
	afx_msg void OnUpdateToolpolygon(CCmdUI* pCmdUI);
	afx_msg void OnUpdateToolpower(CCmdUI* pCmdUI);
	afx_msg void OnUpdateToolsquare(CCmdUI* pCmdUI);
	afx_msg void OnUpdateNoteTextText(CCmdUI* pCmdUI);
	afx_msg void OnUpdateTooltext(CCmdUI* pCmdUI);
	afx_msg void OnUpdateToolwire(CCmdUI* pCmdUI);
	afx_msg void OnUpdateViewcentre(CCmdUI* pCmdUI);
	afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
	afx_msg void OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags);
	afx_msg void OnChar(UINT nChar, UINT nRepCnt, UINT nFlags);
	afx_msg void OnAlign(UINT nID);
	afx_msg void OnUpdateAlign(CCmdUI* pCmdUI);
	afx_msg void OnSysKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags);
	afx_msg void OnSysKeyUp(UINT nChar, UINT nRepCnt, UINT nFlags);
	afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnUpdateEditdrag(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditdup(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditrotate(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditmove(CCmdUI* pCmdUI);
	afx_msg void OnSnaptogrid();
	afx_msg void OnUpdateSnaptogrid(CCmdUI* pCmdUI);
	afx_msg void OnToggleGridSize();
	afx_msg void OnUpdateGridSize(CCmdUI* pCmdUI);
	afx_msg void OnGridSmaller();
	afx_msg void OnGridLarger();
	afx_msg void OnUpdateGridSmaller(CCmdUI* pCmdUI);
	afx_msg void OnUpdateGridLarger(CCmdUI* pCmdUI);
	double NextGridStep(bool larger);
	afx_msg void OnUpdateRepeatnamedown(CCmdUI* pCmdUI);
	afx_msg void OnUpdateRepeatnameup(CCmdUI* pCmdUI);
	afx_msg void OnUpdateRepeatpindown(CCmdUI* pCmdUI);
	afx_msg void OnUpdateRepeatpinup(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditpaste(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditcut(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditcopy(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditDelete(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditSelectAll(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditRotateLRF(CCmdUI* pCmdUI);
	afx_msg void OnDestroy();
	afx_msg BOOL OnMouseWheel(UINT nFlags, short zDelta, CPoint pt);
	afx_msg void OnRulerVert();
	afx_msg void OnUpdateRulerVert(CCmdUI* pCmdUI);
	afx_msg void OnRulerHoriz();
	afx_msg void OnUpdateRulerHoriz(CCmdUI* pCmdUI);
	afx_msg void OnLButtonDblClk(UINT nFlags, CPoint point);
	afx_msg void OnViewOptions();
	afx_msg void OnViewShowGrid();
	afx_msg void OnUpdateViewShowGrid(CCmdUI* pCmdUI);
	afx_msg void OnViewGridSettings();
	afx_msg void OnContextArcin();
	afx_msg void OnContextArcout();
	afx_msg void OnContextCurve();
	afx_msg void OnContextCanceldrawing();
	afx_msg void OnContextFinishdrawing();
	afx_msg void OnContextFreeline();
	afx_msg void OnContextAddhandle();
	afx_msg void OnContextDeletehandle();
	afx_msg void OnContextZorderBringtofront();
	afx_msg void OnContextZorderSendtoback();
	afx_msg void OnUpdateContextZorderBringtofront(CCmdUI* pCmdUI);
	afx_msg void OnUpdateContextZorderSendtoback(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditduplicate(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditCopyto(CCmdUI* pCmdUI);
	afx_msg void OnEditCopyto();
	afx_msg void OnContextMakehorizontal();
	afx_msg void OnContextMakevertical();
	afx_msg void OnFileSaveasbitmap();
	afx_msg void OnFileExportpdf();
	afx_msg void OnOptionsColours();
	afx_msg void OnContextReplacesymbol();
	afx_msg void OnEditInsertpicture();
	//}}AFX_MSG

	afx_msg int	 OnCreate( LPCREATESTRUCT );

	// The Help Menu
	afx_msg void OnAbout();

	// The File Menu
	afx_msg void OnFileDesign();
	afx_msg void OnFileImport();
	afx_msg void OnFilePageSet();


	// The Edit Menu
	afx_msg void OnEditUndo() { GetCurrentDocument()->SelectObject(new CDrawEditItem(GetCurrentDocument())); GetCurrentDocument()->Undo(); }
	afx_msg void OnEditRedo() { GetCurrentDocument()->SelectObject(new CDrawEditItem(GetCurrentDocument())); GetCurrentDocument()->Redo(); }
	afx_msg void OnEditLayer();
	afx_msg void OnEditEdit();
	afx_msg void OnEditDelete();
	afx_msg void OnEditMove() { GetCurrentDocument()->SelectObject(new CDrawBlockMove(GetCurrentDocument())); }
	afx_msg void OnEditDrag() { GetCurrentDocument()->SelectObject(new CDrawBlockDrag(GetCurrentDocument())); }
	afx_msg void OnEditDup() { GetCurrentDocument()->SelectObject(new CDrawBlockDup(GetCurrentDocument())); }
	afx_msg void OnEditRotate() { GetCurrentDocument()->SelectObject(new CDrawBlockRotate(GetCurrentDocument())); }
	afx_msg void OnFindFind();
	afx_msg void OnEditCopy();
	afx_msg void OnEditCut();
	afx_msg void OnEditPaste();
	afx_msg void OnEditCopyCmd();
	afx_msg void OnEditCutCmd();
	afx_msg void OnEditPasteCmd();
	afx_msg void OnUpdateEditCopyCmd(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditCutCmd(CCmdUI* pCmdUI);
	afx_msg void OnUpdateEditPasteCmd(CCmdUI* pCmdUI);
	afx_msg void OnEditSelectAll();
	afx_msg void OnEditDuplicate();
	afx_msg void OnEditRotateLeft();
	afx_msg void OnEditRotateRight();
	afx_msg void OnEditFlip();


	// The Keyboard operations
	afx_msg void OnViewZoomIn();
	afx_msg void OnViewZoomOut();
	afx_msg void OnViewCentreX() { SetScrollCentre(MousePosition); }

	// The scrollbar/sizing operations
	afx_msg void OnHScroll(UINT,UINT,CScrollBar *);
	afx_msg void OnVScroll(UINT,UINT,CScrollBar *);

   	// The Toolbar Menu
	// Wire / Cable tools: Consat colour (F2 / F3), Factory colour (Shift+)
	void SelectLineTool(ObjType type, BOOL use_color, COLORREF color);
	afx_msg void OnSelectWire();
	afx_msg void OnSelectCable();
	afx_msg void OnSelectWireFactory();
	afx_msg void OnSelectCableFactory();
	afx_msg void OnFileExportBom();
	afx_msg void OnUpdateFileExportBom(CCmdUI* pCmdUI);
	afx_msg void OnSelectBus() { GetCurrentDocument()->SelectObject(new CDrawLine(GetCurrentDocument(),xBus)); }
	afx_msg void OnSelectBusSlash() { GetCurrentDocument()->SelectObject(new CDrawBusSlash(GetCurrentDocument(),0)); }
	afx_msg void OnSelectBusBack() { GetCurrentDocument()->SelectObject(new CDrawBusSlash(GetCurrentDocument(),1)); }
	afx_msg void OnSelectBusName() { GetCurrentDocument()->SelectObject(new CDrawText(GetCurrentDocument(),xBusNameEx)); }
	afx_msg void OnSelectJunction();
	afx_msg void OnSelectPower() { GetCurrentDocument()->SelectObject(new CDrawPower(GetCurrentDocument())); }
	afx_msg void OnSelectLabel() { GetCurrentDocument()->SelectObject(new CDrawLabel(GetCurrentDocument())); }
	afx_msg void OnSelectHierarchical();
	afx_msg void OnSelectConnect() { GetCurrentDocument()->SelectObject(new CDrawNoConnect(GetCurrentDocument())); }
	afx_msg void OnSelectOrigin() { GetCurrentDocument()->SelectObject(new CDrawOrigin(GetCurrentDocument())); }
	afx_msg void OnSelectPolygon();
	afx_msg void OnSelectArc();
	afx_msg void OnSelectSquare() { GetCurrentDocument()->SelectObject(new CDrawSquare(GetCurrentDocument(),xSquareEx3)); }
	afx_msg void OnSelectCircle() { GetCurrentDocument()->SelectObject(new CDrawSquare(GetCurrentDocument(),xCircleEx3)); }
	afx_msg void OnSelectNoteText() { GetCurrentDocument()->SelectObject(new CDrawNoteText(GetCurrentDocument(),xNoteText)); }
	afx_msg void OnSelectText() { GetCurrentDocument()->SelectObject(new CDrawText(GetCurrentDocument(),xTextEx2)); }
	afx_msg void OnViewCentre() { GetCurrentDocument()->SelectObject(new CDrawCentre(GetCurrentDocument())); }
	afx_msg void OnSelectGet();

	// The Special Menu
public:
	afx_msg void OnSpecialAnnotate();
	afx_msg void OnSpecialCheckRefs();
	afx_msg void OnSpecialNet();
protected:
	afx_msg void OnSpecialBom();

	// The Repeat Menu
	afx_msg void OnRepeatNameUp();
	afx_msg void OnRepeatNameDown();
	afx_msg void OnRepeatPinUp();
	afx_msg void OnRepeatPinDown();


	// Tracking mouse movements
	afx_msg void OnMouseMove(UINT nFlags, CPoint p);
	afx_msg void OnLButtonDown(UINT nFlags, CPoint p);
	afx_msg void OnRButtonDown(UINT nFlags, CPoint p);
	afx_msg void OnRButtonUp(UINT nFlags, CPoint p);
	afx_msg void OnMButtonDown( UINT nFlags, CPoint point );
	afx_msg void OnMButtonUp( UINT nFlags, CPoint point );


	DECLARE_MESSAGE_MAP()
public:
	afx_msg void OnContextOpendesign();
	afx_msg void OnContextReloadsymbolfromdesign();
	void SelectSheet(int sheet);
	void ChangeDir(int dir);
};

inline CMultiSheetDoc* CConCadView::GetDocument()
{
	return (CMultiSheetDoc*) m_pDocument;
}

/////////////////////////////////////////////////////////////////////////////

//{{AFX_INSERT_LOCATION}}
// Microsoft Visual C++ will insert additional declarations immediately before the previous line.

#endif // !defined(AFX_CONCADVIEW_H__A2D9E56B_4BF2_4F22_98DB_450C36940721__INCLUDED_)
