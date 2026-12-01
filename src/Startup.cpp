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

#include "stdafx.h"
#include "concad.h"
#include "startup.h"
#include "revision.h"
#include "ImagePng.h"

// The splash, a PNG resource (IDB_SPLASH = res/splash.png, exported from
// res/splash.svg; Consat design system "Splash - web applications").  NULL
// if it cannot be loaded.
static CImagePNG* LoadSplashImage(CSize& size)
{
	HINSTANCE hInst = AfxGetResourceHandle();
	HRSRC hRes = ::FindResource(hInst, MAKEINTRESOURCE(IDB_SPLASH), _T("PNG"));
	HGLOBAL hData = hRes != NULL ? ::LoadResource(hInst, hRes) : NULL;
	const void* pData = hData != NULL ? ::LockResource(hData) : NULL;
	if (pData == NULL)
	{
		return NULL;
	}
	const DWORD length = ::SizeofResource(hInst, hRes);
	unsigned char* copy = new unsigned char[length]; // owned by the image
	memcpy(copy, pData, length);

	CImagePNG* pImage = new CImagePNG();
	pImage->SetCompressedData(copy, length);
	CWindowDC screen(NULL);
	size = pImage->GetSize(screen);
	return pImage;
}

// The constructor (which loads the picture)
CDlgStartUpWindow::CDlgStartUpWindow(CWnd *Parent)
{
	theSize = CSize(520, 325);
	m_pImage = LoadSplashImage(theSize);

	// Centre it on the monitor ConCAD opens on: the main window is not at
	// its saved position yet, so use that position (primary monitor if none)
	CRect saved;
	CConCadApp *pApp = static_cast<CConCadApp*>(AfxGetApp());
	HMONITOR hMonitor = pApp != NULL && pApp->GetSavedWindowRect(saved)
		? ::MonitorFromRect(saved, MONITOR_DEFAULTTONEAREST)
		: ::MonitorFromPoint(CPoint(0, 0), MONITOR_DEFAULTTOPRIMARY);
	MONITORINFO mi;
	mi.cbSize = sizeof(mi);
	CRect pRect;
	if (::GetMonitorInfo(hMonitor, &mi))
	{
		pRect = mi.rcWork;
	}
	else
	{
		GetDesktopWindow()->GetWindowRect(pRect);
	}
	CPoint Centre = CPoint(pRect.left + pRect.Width() / 2 - theSize.cx / 2, pRect.top + pRect.Height() / 2 - theSize.cy / 2);
	CRect ClientRect = CRect(Centre.x, Centre.y, Centre.x + theSize.cx, Centre.y + theSize.cy);

	// Create our own Window's class for this window; the shadow lifts the
	// card off the desktop
	CString theClass = AfxRegisterWndClass(CS_DROPSHADOW);

	// Now create the window
	CreateEx(0, theClass, _T("ConCAD"), WS_POPUP, ClientRect.left, ClientRect.top, ClientRect.Width(), ClientRect.Height(), Parent->m_hWnd, NULL);

	// 10 px rounded corners (the splash's radius); the window owns the region
	HRGN hRgn = ::CreateRoundRectRgn(0, 0, theSize.cx + 1, theSize.cy + 1, 20, 20);
	SetWindowRgn(hRgn, FALSE);
	ShowWindow(SW_SHOWNA);

	// Set a timer to destroy this window in TIME_OUT miliseconds time
	timerID = (int) SetTimer(1, TIME_OUT, NULL);

	// ... and fill the progress bar over that time
	m_start = ::GetTickCount();
	m_animTimer = (int) SetTimer(2, 30, NULL);
}

// The destructor
CDlgStartUpWindow::~CDlgStartUpWindow()
{
	delete m_pImage;
}

BEGIN_MESSAGE_MAP( CDlgStartUpWindow, CWnd ) 
	ON_WM_PAINT()
	ON_WM_TIMER()
	ON_WM_DESTROY()
END_MESSAGE_MAP()

// The progress track in res/splash.svg: 240 x 5 px, centred, y 271
CRect CDlgStartUpWindow::BarRect() const
{
	const int left = (theSize.cx - 240) / 2;
	return CRect(left, 271, left + 240, 276);
}

// The picture, the progress fill (product-indigo #4B3C99 -> #6457A7, the
// lighter end of the family, like Fleet Studio's volt -> atom) and the
// version, small in the bottom-right corner.  Drawn off-screen so the
// animation does not flicker.
void CDlgStartUpWindow::OnPaint()
{
	CPaintDC paintDC(this);
	CRect rect;
	GetClientRect(rect);

	CDC dc;
	dc.CreateCompatibleDC(&paintDC);
	CBitmap bitmap;
	bitmap.CreateCompatibleBitmap(&paintDC, rect.Width(), rect.Height());
	CBitmap* oldBitmap = dc.SelectObject(&bitmap);

	dc.FillSolidRect(rect, RGB(0xE9, 0xEB, 0xEE)); // surface-splash
	if (m_pImage != NULL)
	{
		m_pImage->Paint(dc, rect, 0);
	}

	// Progress fill, rounded like the track
	const CRect bar = BarRect();
	const double done = min(1.0, (::GetTickCount() - m_start) / (double) TIME_OUT);
	const int width = (int) (bar.Width() * done + 0.5);
	if (width > 0)
	{
		CRgn clip;
		clip.CreateRoundRectRgn(bar.left, bar.top, bar.left + width + 1, bar.bottom + 1, 5, 5);
		dc.SelectClipRgn(&clip);
		const COLORREF from = RGB(0x4B, 0x3C, 0x99), to = RGB(0x64, 0x57, 0xA7);
		for (int x = 0; x < width; x++)
		{
			const double t = width > 1 ? x / (double) (width - 1) : 0.0;
			dc.FillSolidRect(bar.left + x, bar.top, 1, bar.Height(), RGB(
				GetRValue(from) + (int) ((GetRValue(to) - GetRValue(from)) * t),
				GetGValue(from) + (int) ((GetGValue(to) - GetGValue(from)) * t),
				GetBValue(from) + (int) ((GetBValue(to) - GetBValue(from)) * t)));
		}
		dc.SelectClipRgn(NULL);
	}

	// Version, Gray-500 like the loading label
	CFont font;
	font.CreateFont(-10, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
		ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
		CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, _T("Segoe UI"));
	CFont* oldFont = dc.SelectObject(&font);
	dc.SetBkMode(TRANSPARENT);
	dc.SetTextColor(RGB(0x7D, 0x81, 0x88));
	dc.SetTextAlign(TA_RIGHT | TA_BASELINE);
	CString version;
	version.Format(_T("v %s  %s"), (LPCTSTR) CConCadApp::GetVersion(), (LPCTSTR) CConCadApp::GetReleaseType());
	dc.TextOut(rect.right - 24, rect.bottom - 22, version);
	dc.SelectObject(oldFont);

	paintDC.BitBlt(0, 0, rect.Width(), rect.Height(), &dc, 0, 0, SRCCOPY);
	dc.SelectObject(oldBitmap);
}

// When this is called destroy the window
void CDlgStartUpWindow::OnTimer(UINT t)
{
	if (t == (UINT) m_animTimer)
	{
		InvalidateRect(BarRect(), FALSE);
		return;
	}
	KillTimer(m_animTimer);

	// Get rid of the timer
	KillTimer(timerID);

	// Get rid of the resources being used by this window
	// theBitmap.DeleteObject();

	// Now delete the window
	DestroyWindow();
}

// Called when the window is destroyed
void CDlgStartUpWindow::OnDestroy()
{
	delete this;
}
