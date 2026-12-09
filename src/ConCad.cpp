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
#include "Log.h"
#include "BugReport.h"
#include "ConCad.h"
#include "MainFrm.h"
#include "ChildFrm.h"
#include "ConCadView.h"
#include "ConCadRegistry.h"
#include "LibraryView.h"
#include "LibraryDoc.h"
#include "ConCadMultiSymbolDoc.h"
#include "ConCadMultiModuleDoc.h"
#include "ConCadMultiDoc.h"
#include "LibraryDb.h"
#include "LibrarySQLite.h"
#include "LibraryCollection.h"
#include "DlgLibraryBox.h"
#include "DlgAbout.h"
#include "AutoSave.h"
#include "TextEditDoc.h"
#include "TextEditView.h"
#include "DetailsPropertyPages.h"
#include "BuildID.h"
#include <stdio.h>
#include <fcntl.h>
#include <io.h>
#include <iostream>
#include <fstream>
#include <shlwapi.h>
#pragma comment(lib, "shlwapi.lib")
#include "ShortcutsDlg.h"
#include "StartDlg.h"
#pragma comment(lib, "shlwapi.lib")


// NOTE: This is never compiled in.  It is used to 
// make VS.NET recognise that this is an MFC project.
#ifdef _DUMMY_
static CWinAppEx theApp;
#endif

CConCadRegistry * g_pRegistry = NULL;

CConCadCommandLineInfo::CConCadCommandLineInfo()
{ //Constructor
	m_bGenerateXMLNetlistFile = FALSE;
	m_eLastFlag=TCFlag_Unknown;
	m_OutputDirectory = _T("");
	m_bConsoleIORequired = FALSE;
	m_bConsoleAcquired = FALSE;
}

CConCadCommandLineInfo::~CConCadCommandLineInfo()
{
}

BOOL CConCadCommandLineInfo::IsShellOpen()
{
	return m_nShellCommand == FileOpen; //This flag is parsed by the base class and is set to FileOpen solely if there is a file name on the command line and no other conflicting options.
}

BOOL CConCadCommandLineInfo::IsGenerateXMLNetlistFile()
{
	return m_bGenerateXMLNetlistFile;
}

BOOL CConCadCommandLineInfo::IsConsoleApp()
{
	return m_bConsoleIORequired;
}

CString CConCadCommandLineInfo::getOutputDirectory()
{
	return m_OutputDirectory;
}

// RedirectIOToConsole() is adapted from the information provided at http://dslweb.nwnexus.com/~ast/dload/guicon.htm
DWORD CConCadCommandLineInfo::RedirectIOToConsole()
{
	//This function is used to associate a console window with this process for command options that require a console
	int hConHandle=0;
	size_t lStdHandle=0;
	CONSOLE_SCREEN_BUFFER_INFO coninfo;
	FILE *fp=NULL;
	DWORD retCode=0;

	retCode = AttachConsole(ATTACH_PARENT_PROCESS);	//A Windows GUI app has already detached from the console, so it is necessary to reattach
	if (retCode == 0)
	{
		DWORD errorCode = GetLastError();
		//Note:  Error code==6 will be returned when running under the debugger because a parent console process already exists and you are not allowed to attach to it.  The code indicates an invalid handle was used.
		ATLTRACE2(_T("CConCadCommandLineInfo::RedirectIOToConsole():  AttachConsole failed and returned code=%d.  The GetLastError() function returned %u\n"), retCode, errorCode);
	}
	else
	{
		fprintf(stdout,"Console is now re-attached\n");
	}

	if (retCode == 0)	//Reattach to existing console was not successful, for whatever reason
	{
		ATLTRACE2("Unable to attach to an existing console (error code = %d) - allocating a new one instead\n", retCode);
		retCode = AllocConsole();
		if (retCode == 0)
		{
			DWORD errorCode = GetLastError();
			//errorCode == 5 is caused by trying to create a console while one already exists.
			ATLTRACE2("Unable to allocate a new console (error code = %d, GetLastError() reports error = %u.\nThis can supposedly only be caused if the process already has a console as it is only allowed to have one.\n", retCode, errorCode);
		}
		else
		{
			// set the screen buffer to be big enough to let us scroll text, but don't override the user's choice if it is already large enough
			GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &coninfo);
			short maxConsoleLines = 200;
			coninfo.dwSize.Y = maxConsoleLines;
			SetConsoleScreenBufferSize(GetStdHandle(STD_OUTPUT_HANDLE), coninfo.dwSize);
		}
	}

	//A non-zero return code at this point means that a valid console has either been re-attached to, or created.
	if (retCode != 0)
	{
		(void) freopen("CONIN$", "r", stdin);
		(void) freopen("CONOUT$", "w", stdout);
		(void) freopen("CONOUT$", "w", stderr);

		// make cout, wcout, cin, wcin, wcerr, cerr, wclog and clog 
		// point to console as well
		std::ios::sync_with_stdio();
	}
	return retCode;
}

void CConCadCommandLineInfo::ParseParam(const TCHAR* pszParam, BOOL bFlag, BOOL bLast)
{
	if (bFlag)
	{ //This is a command line option (Windows calls them "flags")
		const CString strParam(pszParam);
		CString optionName, optionValue;

		//See if this option is of the form <option>=<string>
		int index = strParam.Find(_T('='));
		if (index >= 0)
		{
			optionName = strParam.Left(index);
			optionValue = strParam.Right(strParam.GetLength() - index - 1);
		}
		else
		{
			optionName = strParam;
			optionValue = _T("");
		}

		//Note that options have been stripped by Windows of the leading '/' or '-' that signifies that this is an option
		if ((optionName.CompareNoCase(_T("x")) == 0) || (optionName.CompareNoCase(_T("-gen_xml_netlist")) == 0))
		{
			m_bGenerateXMLNetlistFile = TRUE;
			m_eLastFlag = TCFlag_GenerateXMLNetListFile;
			m_bConsoleIORequired = TRUE;
			ATLTRACE2("CConCadCommandLineInfo::ParseParam():  Found command line option /x or --gen_xml_netlist\n");
		}
		else if (optionName.CompareNoCase(_T("-out_directory")) == 0)
		{
			m_bOutputDirectory = TRUE;
			m_OutputDirectory = optionValue;
			m_eLastFlag = TCFlag_OutputDirectory;
			m_bConsoleIORequired = TRUE;
			ATLTRACE2("CConCadCommandLineInfo::ParseParam():  Found command line option --output_dir=\"%S\"\n", pszParam);
		}
		else if ((optionName.CompareNoCase(_T("-help")) == 0) || (optionName.CompareNoCase(_T("h")) == 0) || (optionName.CompareNoCase(_T("?")) == 0))
		{
			m_bConsoleIORequired = TRUE;
			if (!m_bConsoleAcquired) {
				m_bConsoleAcquired = RedirectIOToConsole();
			}
			fwprintf(stderr, _T("\nConCAD (a fork of TinyCAD) Version %s copyright (c) 1994-2019 Matt Pyne.  Licensed under GNU LGPL 2.1 or newer\n"), (LPCTSTR) (CConCadApp::GetVersion()));
			fwprintf(stderr, _T("Correct usage is:\n"));
			fwprintf(stderr,_T("ConCAD <design file name with optional path and mandatory file type extension (.con for design files)> [options]\n"));
			fwprintf(stderr,_T("Optional command line options:\n"));
			fwprintf(stderr,_T("\t/x                         Generate XML netlist file with same base name as the design file\n"));
			fwprintf(stderr,_T("\t--gen_xml_netlist          Generate XML netlist file with same base name as the design file\n"));
			fwprintf(stderr,_T("\t--out_directory=<filepath> Specify a full or partial file path to use for generated netlist file(s)\n\t                           A trailing '\\' is optional\n"));
			//fwprintf(stderr,_T("\t/dde                       Used by Windows for Dynamic Data Exchange.  This is a Windows service\n"));
			//fwprintf(stderr,_T("\t/p                         Print the design file on the default printing device.  This is a Windows service\n"));
			//fwprintf(stderr,_T("\t/pt <printer name>         Print the design file to the specified printer name.  This is a Windows service\n"));
			fwprintf(stderr,_T("\t/h                         Display this help information\n"));
		}
		else
		{
			ATLTRACE2("CConCadCommandLineInfo::ParseParam():  Found non-TinyCAD command line option \"%S\"\n", pszParam);
			m_eLastFlag = TCFlag_Unknown;
			CStringA temp(pszParam);	//Convert TCHAR string to char string
			ParseParamFlag(temp.GetString()); //Not one of ConCad's - let the regular CCommandLineInfo object parse it.  This function expects a char string, not a TCHAR string.
		}
	}
	else
	{ 
		//This is a command line parameter, not an option flag.  However, it may "belong" to the last option flag parsed, or it may be a standalone parameter
		//For example, an optional output directory may be specified as "--out_directory=somewhere", or as "--out_directory somewhere"
		ATLTRACE2("CConCadCommandLineInfo::ParseParam():  Found command line parameter=\"%S\".\n", pszParam);
		switch(m_eLastFlag)
		{
			case TCFlag_OutputDirectory:
				if (m_OutputDirectory.IsEmpty()) m_OutputDirectory = pszParam;
				else 
				{
					ATLTRACE2("CConCadCommandLineInfo::ParseParam():  Found unexpected command line parameter \"%S\" following option --out_directory\n", pszParam);
				}
				break;
			case TCFlag_GenerateXMLNetListFile:
				ATLTRACE2("CConCadCommandLineInfo::ParseParam():  Found unexpected command line parameter \"%S\".  Discarding parameter and continuing.\n", pszParam);
				break;
			case TCFlag_Unknown:
			default:
				ParseParamNotFlag(pszParam); //Not one of ConCad's - let the regular Windows CCommandLineInfo object parse it.
				break;
		}
	}

	//If bLast is true, then there are no more parameters on the command line.  A missing, but required parameter could be detected here, if needed.
	if (bLast && m_bConsoleIORequired && !m_bConsoleAcquired)
	{
		m_bConsoleAcquired = RedirectIOToConsole();
	}
	ParseLast(bLast);
}

//*************************************************************************
//*                                                                       *
//*                  Main application class                               *
//*                                                                       *
//*************************************************************************

CConCadApp::CConCadApp()
{
}

CConCadApp::~CConCadApp()
{
	CLibraryCollection::Clear();
	delete g_pRegistry;
}

BEGIN_MESSAGE_MAP(CConCadApp, CWinAppEx)
//{{AFX_MSG_MAP(CConCadApp)
	ON_COMMAND(ID_APP_ABOUT, OnAppAbout)
	ON_COMMAND(IDM_LIBLIB, OnLibLib)
	ON_COMMAND(ID_HELP_HELP, OnHelpHelp)
	ON_COMMAND(IDM_HELP_REPORTBUG, OnHelpReportBug)

	// Standard file based document commands
	ON_COMMAND(ID_FILE_NEW, CConCadApp::OnFileNewDesign)
	ON_COMMAND(IDM_FILE_NEWFROMTEMPLATE, CConCadApp::OnFileNewFromTemplate)
//	ON_COMMAND(ID_FILE_OPEN, CWinAppEx::OnFileOpen)	//The standard OnFileOpen accesses buggy Microsoft MFC code that manifests only in Windows 8.1.  I replaced it with CConCadApp::OnMyFileOpen().  See http://yourprosoft.blogspot.com/2012/01/mfc-encountered-improper-argument.html
	ON_COMMAND(ID_FILE_OPEN, CConCadApp::OnMyFileOpen)

	// Standard print setup command
	ON_COMMAND(ID_FILE_PRINT_SETUP, CWinAppEx::OnFilePrintSetup)

	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

//=========================================================================
//== init class variables                                                ==
//=========================================================================
// base class ctor creates the one and only application object
CConCadApp CConCadApp::m_oInstance;
CMultiDocTemplate* CConCadApp::m_pDocTemplate = NULL;
CMultiDocTemplate* CConCadApp::m_pLibTemplate = NULL;
CMultiDocTemplate* CConCadApp::m_pTxtTemplate = NULL;
bool CConCadApp::m_LockOutSymbolRedraw = false;
bool CConCadApp::m_bStartupDone = false;
COLORREF CConCadApp::m_colours[16];

bool m_hiddenWindow = false;

#pragma comment(linker, "\"/manifestdependency:type='win32'\
name='Microsoft.Windows.Common-Controls' version='6.0.0.0' \
processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

//=========================================================================
//== ctor/dtor/initializing                                              ==
//=========================================================================
// The keyboard manager restores the shortcut table saved in the registry
// (Workspace\Keyboard-*), which includes the user's own shortcuts
// (Options > Keyboard Shortcuts) but not the defaults added by a newer
// build.  Each new default is applied once, replacing whatever used that
// key; a 'remove' entry instead drops that key from that command (a
// default that moved).  Add an entry (and raise 'latest') whenever the
// accelerator table in ConCad.rc changes.
static void ApplyNewDefaultShortcuts(CFrameWnd *pFrame)
{
	struct Change
	{
		int version;
		BYTE fVirt;
		WORD key;
		WORD cmd;
		bool remove;
	};
	static const Change changes[] =
	{
		{ 1, FVIRTKEY | FCONTROL, 'G', IDM_OBJECT_GROUP },
		{ 1, FVIRTKEY | FCONTROL | FSHIFT, 'G', IDM_MODULE_UNGROUP },
		{ 2, FVIRTKEY | FCONTROL, 'F', IDM_EDITFLIP },
		{ 3, FVIRTKEY | FCONTROL, 'M', IDM_SPECIAL_CREATEMODULE },
		{ 3, FVIRTKEY | FCONTROL | FSHIFT, 'C', IDM_EDIT_COPYTEXT },
		{ 3, FVIRTKEY | FCONTROL | FSHIFT, 'X', IDM_EDIT_CUTTEXT },
		{ 3, FVIRTKEY | FCONTROL | FSHIFT, VK_DELETE, IDM_EDIT_DELETETEXT },
		{ 4, FVIRTKEY | FSHIFT, VK_F2, IDM_TOOLCABLE, true },	// Cable moved from Shift+F2 ...
		{ 4, FVIRTKEY, VK_F3, IDM_TOOLCABLE },					// ... to F3 (was Junction)
		{ 5, FVIRTKEY | FSHIFT, VK_F2, IDM_TOOLWIRE_FACTORY },
		{ 5, FVIRTKEY | FSHIFT, VK_F3, IDM_TOOLCABLE_FACTORY },
		{ 6, FVIRTKEY | FCONTROL, 'H', IDM_EDIT_REPLACETEXT },
	};
	const int latest = 6;

	CWinApp *pApp = AfxGetApp();
	const int saved = pApp->GetProfileInt(_T("Keyboard"), _T("Version"), 0);
	if (saved >= latest)
	{
		return;
	}

	HACCEL h = pFrame->m_hAccelTable;
	int n = h != NULL ? ::CopyAcceleratorTable(h, NULL, 0) : 0;
	if (n > 0 && afxKeyboardManager != NULL)
	{
		std::vector<ACCEL> accels(n);
		::CopyAcceleratorTable(h, &accels[0], n);
		for (int c = 0; c < _countof(changes); c++)
		{
			if (changes[c].version <= saved)
			{
				continue;
			}
			ACCEL a;
			a.fVirt = (BYTE)(changes[c].fVirt | FNOINVERT);
			a.key = changes[c].key;
			a.cmd = changes[c].cmd;
			for (std::vector<ACCEL>::iterator it = accels.begin(); it != accels.end();)
			{
				if (CShortcutsDlg::SameKey(*it, a) && (!changes[c].remove || it->cmd == a.cmd))
				{
					it = accels.erase(it);
				}
				else
				{
					++it;
				}
			}
			if (!changes[c].remove)
			{
				accels.push_back(a);
			}
		}
		afxKeyboardManager->UpdateAccelTable(NULL, &accels[0], (int)accels.size(), pFrame);
	}
	pApp->WriteProfileInt(_T("Keyboard"), _T("Version"), latest);
}

//-------------------------------------------------------------------------
// The menu bar became an MFC pane (so the Consat theme can draw it).  A
// toolbar layout saved by an older build has no room for it and stacks the
// toolbars one per row, so the saved docking layout is forgotten once.
// Keyboard shortcuts and the window placement in the same key are kept.
static void ResetOldToolbarLayout(CWinApp* pApp)
{
	const int WORKSPACE_LAYOUT = 2;
	if (pApp->GetProfileInt(_T("Settings"), _T("WorkspaceLayout"), 0) >= WORKSPACE_LAYOUT)
	{
		return;
	}

	HKEY hApp = pApp->GetAppRegistryKey();
	if (hApp != NULL)
	{
		HKEY hWorkspace = NULL;
		if (RegOpenKeyEx(hApp, _T("Workspace"), 0, KEY_READ | KEY_WRITE, &hWorkspace) == ERROR_SUCCESS)
		{
			static const LPCTSTR prefixes[] = { _T("BasePane-"), _T("Pane-"), _T("DockingManager-"), _T("MFCToolBar-") };
			CStringArray doomed;
			TCHAR name[256];
			for (DWORD i = 0;; i++)
			{
				DWORD len = _countof(name);
				if (RegEnumKeyEx(hWorkspace, i, name, &len, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
				{
					break;
				}
				const CString key(name);
				bool bDelete = key == _T("ControlBars-Summary") || key == _T("ControlBarVersion");
				for (int p = 0; !bDelete && p < _countof(prefixes); p++)
				{
					bDelete = key.Left((int)_tcslen(prefixes[p])) == prefixes[p];
				}
				if (bDelete)
				{
					doomed.Add(key);
				}
			}
			for (int i = 0; i < doomed.GetSize(); i++)
			{
				SHDeleteKey(hWorkspace, doomed[i]);
			}
			RegCloseKey(hWorkspace);
			CLog::Write(_T("Workspace: reset %d saved toolbar layout keys for the menu bar"), (int)doomed.GetSize());
		}
		RegCloseKey(hApp);
	}
	pApp->WriteProfileInt(_T("Settings"), _T("WorkspaceLayout"), WORKSPACE_LAYOUT);
}

//-------------------------------------------------------------------------
// MFC keeps each toolbar's buttons in the registry (Workspace\MFCToolBar-*)
// and, when only the order in the resource changed, keeps the saved order.
// Bump TOOLBAR_BUTTONS when buttons are moved so the new order shows; the
// docking layout (Pane-*, BasePane-*, DockingManager-*) is kept.
//   1: Export BoM moved next to Export PDF
static void ResetOldToolbarButtons(CWinApp* pApp)
{
	const int TOOLBAR_BUTTONS = 3; // 2: grid - / + buttons on the position toolbar; 3: second grid buttons
	if (pApp->GetProfileInt(_T("Settings"), _T("ToolbarButtons"), 0) >= TOOLBAR_BUTTONS)
	{
		return;
	}

	HKEY hApp = pApp->GetAppRegistryKey();
	if (hApp != NULL)
	{
		HKEY hWorkspace = NULL;
		if (RegOpenKeyEx(hApp, _T("Workspace"), 0, KEY_READ | KEY_WRITE, &hWorkspace) == ERROR_SUCCESS)
		{
			CStringArray doomed;
			TCHAR name[256];
			for (DWORD i = 0;; i++)
			{
				DWORD len = _countof(name);
				if (RegEnumKeyEx(hWorkspace, i, name, &len, NULL, NULL, NULL, NULL) != ERROR_SUCCESS)
				{
					break;
				}
				if (CString(name).Left(11) == _T("MFCToolBar-"))
				{
					doomed.Add(name);
				}
			}
			for (int i = 0; i < doomed.GetSize(); i++)
			{
				SHDeleteKey(hWorkspace, doomed[i]);
			}
			RegCloseKey(hWorkspace);
			CLog::Write(_T("Workspace: reset %d saved toolbar button lists"), (int)doomed.GetSize());
		}
		RegCloseKey(hApp);
	}
	pApp->WriteProfileInt(_T("Settings"), _T("ToolbarButtons"), TOOLBAR_BUTTONS);
}

BOOL CConCadApp::InitInstance()
{

	// Debug builds: report leaks at exit.  (_CRTDBG_DELAY_FREE_MEM_DF is not
	// used: it never frees memory, so a Debug build ran out of memory after
	// some minutes of painting.)
	_CrtSetDbgFlag(_CrtSetDbgFlag(_CRTDBG_REPORT_FLAG) | _CRTDBG_LEAK_CHECK_DF);

	//djl - this next line doesn't work, presumably because this is not the console!
	_cwprintf(_T("CConCadApp::InitInstance():  This is displayed by _cwprintf() prior to InitCommonControls()\r\n"));
	

	// InitCommonControls() is required on Windows XP if an application
	// manifest specifies use of ComCtl32.dll version 6 or later to enable
	// visual styles.  Otherwise, any window creation will fail.
	//InitCommonControls();
	INITCOMMONCONTROLSEX CommonControls;
	CommonControls.dwSize = sizeof(INITCOMMONCONTROLSEX);
	// I could not see any effect of the specific value here
	CommonControls.dwICC = ICC_STANDARD_CLASSES;
	InitCommonControlsEx(&CommonControls);

	// The log file and the crash handlers, before anything else can fail
	CLog::Init();

	// Now run the standard CWinAppEx initInstance() function
	CWinAppEx::InitInstance();


	InitContextMenuManager();
	InitShellManager();
	InitKeyboardManager();
	InitTooltipManager();
	CMFCToolTipInfo ttParams;
	ttParams.m_bVislManagerTheme = TRUE;
	GetTooltipManager()->
		SetTooltipParams(AFX_TOOLTIP_TYPE_ALL,
		RUNTIME_CLASS(CMFCToolTipCtrl), &ttParams);

	//djl - this next line doesn't work, presumably because this is not the console!
	_cwprintf(_T("CConCadApp::InitInstance():  This is displayed by _cwprintf() after call to CWinAppEx::InitInstance()\r\n"));

	// Initialize OLE libraries
	if (!AfxOleInit())
	{
		AfxMessageBox(IDP_OLE_INIT_FAILED);
		return FALSE;
	}
	AfxEnableControlContainer();

	if (!AfxSocketInit())
	{
		AfxMessageBox(IDP_SOCKETS_INIT_FAILED);
		return FALSE;
	}

	// Change the registry key under which our settings are stored.
	SetRegistryKey(CConCadApp::GetName());

	// Read the registry
	ReadRegistry();

	// Load standard INI file options (including MRU)
	LoadStdProfileSettings(6);

	// Register the application's document templates.  Document templates
	//  serve as the connection between documents, frame windows and views.
	m_pDocTemplate = new CConCadDocTemplate(IDR_TCADTYPE, RUNTIME_CLASS(CConCadMultiDoc), RUNTIME_CLASS(CChildFrame), // custom MDI child frame
			RUNTIME_CLASS(CConCadView));
	AddDocTemplate(m_pDocTemplate);

	m_pLibTemplate = new CMultiDocTemplate(IDR_LIBTYPE, RUNTIME_CLASS(CLibraryDoc), RUNTIME_CLASS(CChildFrame), // custom MDI child frame
			RUNTIME_CLASS(CLibraryView));
	AddDocTemplate(m_pLibTemplate);

	m_pTxtTemplate = new CMultiDocTemplate(IDR_TXTTYPE, RUNTIME_CLASS(CTextEditDoc), RUNTIME_CLASS(CChildFrame), // custom MDI child frame
			RUNTIME_CLASS(CTextEditView));
	AddDocTemplate(m_pTxtTemplate);

	// Enable DDE Execute open
	EnableShellOpen();
	RegisterShellFileTypes(TRUE);

	// Parse command line for standard shell commands, DDE, file open, but don't process the commands until later in this function after the windows have been created and opened in hidden mode
	CConCadCommandLineInfo cmdInfo; //This is the TinyCAD overridden command line parser class
	ParseCommandLine(cmdInfo); //This parses all of the options on the command line

	// Started without a file: the start dialog instead of a blank design
	// (shown once the main window is up)
	bool bShowStart = false;
	if (!cmdInfo.IsConsoleApp() && cmdInfo.m_nShellCommand == CCommandLineInfo::FileNew)
	{
		cmdInfo.m_nShellCommand = CCommandLineInfo::FileNothing;
		bShowStart = true;
	}

	// The menu bar is now an MFC pane; forget toolbar layouts saved without it
	ResetOldToolbarLayout(this);
	ResetOldToolbarButtons(this);

	CPane::m_bHandleMinSize = true;

	// create main MDI Frame window
	CMainFrame* pMainFrame = new CMainFrame;
	pMainFrame->runAsConsoleApp = cmdInfo.IsConsoleApp(); //Check for all commands that need to run as a console app here
	pMainFrame->consoleAppRetCode = -1; //default value indicates failure - will be set to 0 or an exit code by any console app functions that are run.  Not used in GUI mode.

	if (pMainFrame->runAsConsoleApp)
	{ //This is a TinyCAD specific custom command line argument - hide all windows
		m_nCmdShow = SW_HIDE; //This flag will be explicitly checked by the NOTOOL window to see whether it should be shown or hidden
		m_hiddenWindow = true;
	}
	else if (CConCadRegistry::GetMaximize() && m_nCmdShow == 1)
	{
		m_nCmdShow = SW_SHOWMAXIMIZED;
	}

	if (!pMainFrame->LoadFrame(IDR_MAINFRAME)) return FALSE;

	// LoadFrame restored the saved shortcut table; add the new default
	// shortcuts of this build to it
	ApplyNewDefaultShortcuts(pMainFrame);

	m_pMainWnd = pMainFrame;

	//Set up the proper help file mode and strings
	free((void*) m_pszHelpFilePath);	//Free the string allocated by MFC at CWinAppEx startup to avoid a memory leak.  The string is allocated before InitInstance is called.
	//Change the name of the .HLP file.
	//The CWinAppEx destructor will free the memory.
	m_pszHelpFilePath = _tcsdup(GetMainDir() + _T("ConCAD.html"));	//Create the new help file path name
	SetHelpMode(afxHTMLHelp);

	// Enable drag/drop open
	m_pMainWnd->DragAcceptFiles();

	if (cmdInfo.IsShellOpen())
	{
		//Depending on Windows registry settings, Explorer or a command shell may choose to pass in an old fashioned DOS 8.3 filename.
		//Lookup the long version of this filename in the current working directory and then open the long version of the filename.
		ATLTRACE2("CConCad::InitInstance() received a file open command from the Windows Shell processor.  Filename=\"%S\"\n", cmdInfo.m_strFileName);
		CString longName = GetLongFileName(cmdInfo.m_strFileName); //Convert potential DOS 8.3 short file name into a long file name
		cmdInfo.m_strFileName = longName; //Replace the short filename with the long filename
		ATLTRACE2("CConCad::InitInstance():                                                          long file name=\"%S\"\n", longName);
	}

	// Started on a template (double-clicked in Explorer): a new design
	// from it, like Word does with a .dotx
	CString sStartTemplate;
	if (!cmdInfo.IsConsoleApp() && cmdInfo.m_nShellCommand == CCommandLineInfo::FileOpen
		&& CConCadMultiDoc::IsTemplatePath(cmdInfo.m_strFileName))
	{
		sStartTemplate = cmdInfo.m_strFileName;
		cmdInfo.m_nShellCommand = CCommandLineInfo::FileNothing;
	}

	// Now dispatch all TinyCAD custom commands specified on the command line, including the DDE commands such as FileOpen, FilePrint, etc.
	BOOL successful = ProcessShellCommand(cmdInfo);	//This executes all standard shell commands and ignores any custom flags
	m_bStartupDone = true;
	ATLTRACE2("CConCad::InitInstance() received %s Shell command (numeric command = %d).  Filename=\"%S\"\n", successful ? "successful" : "unsuccessful", (int) cmdInfo.m_nShellCommand, cmdInfo.m_strFileName);

	if (!successful)
	{
		if (cmdInfo.IsGenerateXMLNetlistFile())
		{
			if ((cmdInfo.m_nShellCommand == cmdInfo.FileNew) || (cmdInfo.m_nShellCommand == cmdInfo.FileOpen))
			{
				TCHAR workingDirectory[1024];
				workingDirectory[0] = _T('\0');
				GetCurrentDirectory(1024, workingDirectory);	//This may cause an error on systems older than WinXP

				fprintf(stderr,"Error #1:  ConCAD cannot find or navigate to the file named \"%s\" starting from location \"%s\"\n", (char *) cmdInfo.m_strFileName.GetBuffer(), (char *)workingDirectory);

				ATLTRACE2(_T("TinyCAD cannot find or navigate to the file named \"%s\" starting from location \"%s\"\n"), cmdInfo.m_strFileName, (char *) workingDirectory);
			}
		}
		return FALSE;
	}

	CConCadMultiDoc *pDesign = NULL; //This will be used to hold the FileOpen document, if running as a console app.  Not used otherwise.
	int retCode = pMainFrame->consoleAppRetCode; //Save the return code so it can be used for console mode after the mainframe document is destroyed.

	if (cmdInfo.IsConsoleApp())
	{
		if (cmdInfo.IsGenerateXMLNetlistFile())
		{ //This is a TinyCAD specific custom command line argument
			{ //Run XML netlister here!
				TRACE("CConCad::InitInstance() received ConCad command argument to run the XML netlister.\n");
				//retCode = pMainFrame->consoleAppRetCode; //Save the return code so it can be used for console mode after the mainframe document is destroyed.
			}
			//Now take an early exit
			ATLTRACE2("CConCad::InitInstance():  Console mode operation is completed.  Sending Quit message\n");

			//Close opened document(s) and anything else created here in InitInstance that needs closing
			//Note:  If due to some unanticipated error in the netlist, a dialog box does manage to pop up, not closing it here will cause memory leaks.
			//The only way to handle this properly is to either write a stand-alone command line program, or anticipate all of the possible errors, or simply accept that a memory leak will occur!
			if (pDesign)
				pDesign->OnCloseDocument();

		}
		//Send the WinApp::run() loop a message to quit and also transfer the desired error code back to Windows.  A batch file running a console mode TinyCAD command will receive this code.
		AfxPostQuitMessage(retCode);
	}
	else
	{ // The main window has been initialized, so show and update it.
		pMainFrame->ShowWindow(m_nCmdShow);
		pMainFrame->UpdateWindow();

		//Turn on the auto-save functionality
		CAutoSave::Start();

		CLog::WriteStartupInfo();

		// Offer untitled designs autosaved before an unexpected exit
		CConCadMultiDoc::RecoverUnsavedDesigns(m_pDocTemplate);

		// ... and a bug report if ConCAD crashed (or was ended) last time
		if (CLog::PreviousSessionEndedUnexpectedly()
			&& AfxMessageBox(_T("ConCAD did not close normally the last time (it crashed or was ended).\n\nDo you want to send a bug report, so the problem can be found?"), MB_YESNO | MB_ICONQUESTION) == IDYES)
		{
			CDlgBugReport::Run(true);
		}

		if (!sStartTemplate.IsEmpty())
		{
			NewDesignFromTemplate(sStartTemplate);
		}
		else if (bShowStart && m_pDocTemplate->GetFirstDocPosition() == NULL)
		{
			ShowStartDialog(true);
		}
	}

	return TRUE;
}

int CConCadApp::ExitInstance()
{
	const int result = CWinAppEx::ExitInstance();
	CLog::Shutdown();
	return result;
}

int CConCadApp::DoMessageBox(LPCTSTR lpszPrompt, UINT nType, UINT nIDPrompt)
{
	CLog::Write(_T("Message: %s"), lpszPrompt);
	const int answer = CWinAppEx::DoMessageBox(lpszPrompt, nType, nIDPrompt);
	if ((nType & MB_TYPEMASK) != MB_OK)
	{
		CLog::Write(_T("  answer: %d"), answer);
	}
	return answer;
}

LRESULT CConCadApp::ProcessWndProcException(CException* e, const MSG* pMsg)
{
	TCHAR text[512] = { 0 };
	if (e != NULL)
	{
		e->GetErrorMessage(text, 512);
	}
	CLog::Write(_T("Error (MFC exception) in message 0x%04X: %s"), pMsg != NULL ? pMsg->message : 0, text);
	if (e != NULL && e->IsKindOf(RUNTIME_CLASS(CMemoryException)))
	{
		CLog::OutOfMemory();
	}
	return CWinAppEx::ProcessWndProcException(e, pMsg);
}

void CConCadApp::OnHelpReportBug()
{
	CDlgBugReport::Run(false);
}
//-------------------------------------------------------------------------

//=========================================================================
//== accessor                                                            ==
//=========================================================================

//-------------------------------------------------------------------------
bool CConCadApp::IsLibInUse(CLibraryStore* pLib)
{
	POSITION p = m_pDocTemplate->GetFirstDocPosition();

	while (p != NULL)
	{
		CConCadMultiDoc *t = static_cast<CConCadMultiDoc*> (m_pDocTemplate->GetNextDoc(p));
		if (t->IsLibInUse(pLib))
		{
			return true;
		}
	}

	p = m_pLibTemplate->GetFirstDocPosition();

	while (p != NULL)
	{
		CLibraryDoc *t = static_cast<CLibraryDoc*> (m_pLibTemplate->GetNextDoc(p));
		if (t->IsLibInUse(pLib))
		{
			return true;
		}
	}

	return false;
}
//-------------------------------------------------------------------------
CString CConCadApp::GetVersion()
{
	// ConCAD versioning: 0.<release>.<git commit count>, emitted into
	// BuildId.h by gitbranch.bat at pre-build (release set by hand there).
	return CString(CONCAD_VERSION_STR);
}
//-------------------------------------------------------------------------
CString CConCadApp::GetReleaseType()
{
	// If we are building from "master" then assume it is a release build,
	// otherwise use the branch name
	if (strcmp(GIT_BRANCH, "master")==0)
	{
		return CONCAD_RELEASE_TYPE " Release";   // "Test Release" / "Production Release"
	}
	return GIT_BRANCH;
}

//-------------------------------------------------------------------------
CString CConCadApp::GetName()
{
	return "ConCAD";
}
//-------------------------------------------------------------------------
CString CConCadApp::GetMainDir()
{
	CString sReturn;
	TCHAR theBuffer[1024];
	DWORD theBytes = GetModuleFileName(NULL, theBuffer, (sizeof (theBuffer) - 1) / sizeof(TCHAR));
	TRACE("CConCadApp::GetModuleFileName() returned \"%S\"\n", theBuffer);
	if (theBytes != 0)
	{
		TCHAR* thePtr = theBuffer + theBytes;

		while (thePtr >= theBuffer && *thePtr != _TCHAR('\\'))
		{
			thePtr--;
		}
		*thePtr = _TCHAR('\0');

		sReturn = CString(theBuffer) + "\\";
	}

	return sReturn;
}

CString CConCadApp::GetMyDocumentDir(CString subfolder)
{
	/*
	 * Gets the default location of the TinyCAD libraries.
	 * So that we can install TinyCAD for "all users" on a PC, the examples and libraries are stored
	 * in the app's installation folder, we then copy them on first run in to My Documents so that they
	 * can be edited and genrally used.
	 * This also has the benefit that if a user uninstalls TinyCAD then the user's libraries are not
	 * also deleted.
	 * The My Documents path is found by concatenating the environment variable "USERPROFILE" contents with 
	 *		Windows XP:  "\My Documents\ConCAD\libraries"
	 *		Windows Vista/7/8:  "\documents\ConCAD\libraries"
	*/
	CString sReturn;
	TCHAR szPath[MAX_PATH];

	if(SUCCEEDED(SHGetFolderPath(NULL, 
								 CSIDL_PERSONAL|CSIDL_FLAG_CREATE, 
								 NULL, 
								 0, 
								 szPath))) 
	{
		TRACE("CConCadApp::GetLibraryDir() - SHGetFolderPath(CSIDL_PERSONAL) returned \"%S\"\n", szPath);
		PathAppend(szPath, TEXT("ConCAD"));
		PathAppend(szPath, subfolder);
		TRACE("CConCadApp::GetLibraryDir() - concatenated string = \"%S\"\n", szPath);
	}
	else {	//May be pre- Windows XP - use the old method
		TRACE("CConCadApp::GetLibraryDir() - SHGetFolderPath(CSIDL_PERSONAL) returned failure code\n");
		szPath[0]='\0';

		DWORD theBytes = GetModuleFileName(NULL, szPath, (sizeof (szPath) - 1) / sizeof(TCHAR));
		TRACE("CConCadApp::GetModuleFileName() returned \"%S\"\n", szPath);
		if (theBytes != 0)
		{
			PathRemoveFileSpec(szPath);
			PathAppend(szPath, TEXT("library"));
		}
	}
	sReturn = CString(szPath) + "\\";

	return sReturn;
}


CString CConCadApp::GetAppDir(CString subfolder)
{
	CString sReturn;
	TCHAR szPath[MAX_PATH];

	szPath[0] = '\0';

	DWORD theBytes = GetModuleFileName(NULL, szPath, (sizeof(szPath) - 1) / sizeof(TCHAR));
	TRACE("CConCadApp::GetModuleFileName() returned \"%S\"\n", szPath);
	if (theBytes != 0)
	{
		PathRemoveFileSpec(szPath);
		PathAppend(szPath, subfolder);
	}
	sReturn = CString(szPath) + "\\";

	return sReturn;
}

CString CConCadApp::GetLongFileName(const CString shortFilename)
{
	//This function returns the newer format long filename (i.e., non-DOS 8.3 format) from a short file name.
	//It should work ok with a normal long filename also, if all you are trying to do is retrieve the full path.
	//It looks in the current working directory, so this must be set appropriately.
	TCHAR longFilename[MAX_PATH];
	CString sTemp = shortFilename;
	DWORD count = GetLongPathName(sTemp, longFilename, (sizeof (longFilename) - 1) / sizeof(TCHAR));
	if (count == 0 || longFilename[0] == 0) return CString(shortFilename); //error during GetLongPathName() or long pathname is too long for buffer or simply not available due to file system historical creation
	else return CString(longFilename);
}
//-------------------------------------------------------------------------

//=========================================================================
//== mutator                                                             ==
//=========================================================================


void CConCadApp::SetLockOutSymbolRedraw(bool r)
{
	m_LockOutSymbolRedraw = r;

	if (!m_LockOutSymbolRedraw)
	{
		ResetAllSymbols();
	}
}


//-------------------------------------------------------------------------

//=========================================================================
//==    manage views                                                     ==
//=========================================================================
//-------------------------------------------------------------------------
// Read the registry
void CConCadApp::ReadRegistry()
{
	// create singleton registry
	g_pRegistry = new CConCadRegistry();

	LoadLibraries();
}

//-------------------------------------------------------------------------
// Read the library lists from the registry and attach the libraries
void CConCadApp::LoadLibraries()
{
	// Is there a list of libraries in the registry?
	CStringList* colLibs = CConCadRegistry::GetLibraryNames();
	bool bMigrated = false;

	// Iterate through the list in head-to-tail order.
	CString sSearch;
	for (POSITION pos = colLibs->GetHeadPosition(); pos != NULL;)
	{
		// One single library
		CString sLibName = colLibs->GetNext(pos); //This actually gets the current string that corresponds to *pos, and increments pos to point to the next string
		CLibraryStore* oLib = NULL;

		//TRACE("\nProcessing library:  sLibName=\"%S\"\n", sLibName);

		CString sSearch;

		//Library names are stored without type information.  Look for the newest library types first (.TCLib), then the older .mdb, then theh oldest .idx
		sSearch.Format(_T("%s.TCLib"), (LPCTSTR)sLibName);
		//TRACE("  1.  Looking to see if sSearch=\"%S\" can be opened\n",sSearch);
		FindFile theFind(sSearch);
		if (theFind.Success())
		{
			//the .TCLib file was found, so it must be a new SQLIte library file
			TRACE("    Found library file \"%S\".  This is an SQLite3 library.\n", sSearch);

			// A module library from before module libraries got their own
			// extension (only modules in it): rename it to .CCMod, so
			// TinyCAD never opens it, and attach it as a module library.
			int symbols = 0, modules = 0;
			bool bModules = false;
			if (CLibrarySQLite::CountRecords(sSearch, symbols, modules) && modules > 0 && symbols == 0)
			{
				const CString sTarget = sLibName + _T(".CCMod");
				if (MoveFile(sSearch, sTarget))
				{
					CLog::Write(_T("Module library %s renamed to %s"), (LPCTSTR)sSearch, (LPCTSTR)sTarget);
					bModules = true;
					bMigrated = true;
				}
				else
				{
					CLog::Write(_T("Module library %s could not be renamed to %s (error %u); kept as a symbol library"),
						(LPCTSTR)sSearch, (LPCTSTR)sTarget, GetLastError());
				}
			}
			oLib = new CLibrarySQLite(bModules);
		}
		else
		{
			sSearch.Format(_T("%s.mdb"), (LPCTSTR)sLibName);
			//TRACE("  2.  Looking to see if sSearch=\"%S\" can be opened\n",sSearch);
			FindFile theFind(sSearch);
			if (theFind.Success())
			{ //the .mdb file was found, so it must be one of the older JET/DAO library files
				TRACE("    Found library file \"%S\".  This is a Microsoft JET/DAO library.\n", sSearch);
				oLib = new CLibraryDb;
			}
			else
			{
				sSearch.Format(_T("%s.idx"), (LPCTSTR)sLibName);
				FindFile theFind(sSearch);
				//TRACE("  3.  Looking to see if sSearch=\"%S\" can be opened\n",sSearch);
				if (theFind.Success())
				{ //the .idx file was found, so it must be an old library file (i.e., non-database format)
					TRACE("    Found library file \"%S\".  This is the oldest library type.\n", sSearch);
					oLib = new CLibraryFile;
				}
				else if (FindFile(sLibName + _T(".CCMod")).Success())
				{ //renamed to a module library already (e.g. by hand)
					oLib = new CLibrarySQLite(true);
					bMigrated = true;
				}
				else
				{ //no known library format was found
					CString s;
					s.Format(_T("    Library not found in any format:\r\n\t\"%s\"\r\nwhile looking for this library with one of the following extensions:  [.TCLib, .mdb, .idx]"), (LPCTSTR)sLibName);
					AfxMessageBox(s);
				}
			}
		}

		if (oLib)
		{
			//TRACE("Adding opened library \"%S\" to CLibraryCollection\n",sSearch);
			oLib->Attach(sLibName);
			CLibraryCollection::Add(oLib);
		}
	}

	delete colLibs;

	// The module libraries (.CCMod)
	colLibs = CConCadRegistry::GetModuleLibraryNames();
	for (POSITION pos = colLibs->GetHeadPosition(); pos != NULL;)
	{
		CString sLibName = colLibs->GetNext(pos);
		FindFile theFind(sLibName + _T(".CCMod"));
		if (!theFind.Success())
		{
			CString s;
			s.Format(_T("    Module library not found:\r\n\t\"%s.CCMod\""), (LPCTSTR)sLibName);
			AfxMessageBox(s);
			continue;
		}
		CLibraryStore* oLib = new CLibrarySQLite(true);
		oLib->m_name = sLibName;
		if (CLibraryCollection::Contains(oLib))
		{
			delete oLib;
			continue;
		}
		oLib->Attach(sLibName);
		CLibraryCollection::Add(oLib);
	}
	delete colLibs;

	// Renamed module libraries move from "Libraries" to "ModuleLibraries"
	if (bMigrated)
	{
		CLibraryCollection::SaveToRegistry();
	}
}

//-------------------------------------------------------------------------
// Edit a library using the doc/view
void CConCadApp::EditSymbol(CLibraryStore* pLib, CLibraryStoreNameSet &symbol)
{
	CConCadMultiSymbolDoc *pMulti = new CConCadMultiSymbolDoc(pLib, symbol);

	CFrameWnd *pFrame = m_pDocTemplate->CreateNewFrame(pMulti, NULL);
	m_pDocTemplate->InitialUpdateFrame(pFrame, pMulti, TRUE);
}

//-------------------------------------------------------------------------
// Edit a library module (library window -> Edit): a design window whose
// Save stores the module back into the library
void CConCadApp::EditModule(CLibraryStore* pLib, CLibraryStoreNameSet &module)
{
	CConCadMultiModuleDoc *pDoc = new CConCadMultiModuleDoc(pLib, module);
	if (!pDoc->IsLoaded())
	{
		AfxMessageBox(_T("The module could not be read from the library."), MB_ICONEXCLAMATION);
		delete pDoc;
		return;
	}

	CFrameWnd *pFrame = m_pDocTemplate->CreateNewFrame(pDoc, NULL);
	m_pDocTemplate->InitialUpdateFrame(pFrame, pDoc, TRUE);
}

//-------------------------------------------------------------------------
// Edit a text file using the doc/view
void CConCadApp::EditTextFile(const TCHAR *filename)
{
	TRACE("CTinyCADApp::EditTextFile(\"%S\")\n", filename);
	CTextEditDoc *pDoc = static_cast<CTextEditDoc *> (m_pTxtTemplate->CreateNewDocument());
	if (pDoc != NULL)
	{
		if (!pDoc->LoadFile(filename, true))
		{
			delete pDoc;
			return;
		}

		CFrameWnd *pFrame = m_pTxtTemplate->CreateNewFrame(pDoc, NULL);
		m_pTxtTemplate->InitialUpdateFrame(pFrame, pDoc, TRUE);
	}
}

//-------------------------------------------------------------------------
// Edit a design file using the doc/view
//
void CConCadApp::EditDesign(const TCHAR *filename)
{
	TRACE("CTinyCADApp::EditDesign(\"%S\")\n", filename);
	AfxGetApp()->OpenDocumentFile(filename);
}

//-------------------------------------------------------------------------
// Edit a library using the doc/view
void CConCadApp::EditLibrary(CLibraryStore* pLib)
{
	// Is this library already being edited?
	POSITION p = m_pLibTemplate->GetFirstDocPosition();
	while (p != NULL)
	{
		CLibraryDoc *t = static_cast<CLibraryDoc*> (m_pLibTemplate->GetNextDoc(p));
		if (t->IsLibInUse(pLib))
		{
			POSITION v = t->GetFirstViewPosition();

			// Activate it's views
			while (v != NULL)
			{
				CView* pView = t->GetNextView(v);
				pView->GetParentFrame()->BringWindowToTop();
			}

			return;
		}
	}

	CLibraryDoc *pDoc = static_cast<CLibraryDoc *> (m_pLibTemplate->CreateNewDocument());

	if (pDoc != NULL)
	{
		pDoc->setLibrary(pLib);
		CFrameWnd *pFrame = m_pLibTemplate->CreateNewFrame(pDoc, NULL);
		m_pLibTemplate->InitialUpdateFrame(pFrame, pDoc, TRUE);
	}
}
//-------------------------------------------------------------------------
void CConCadApp::ResetAllSymbols()
{
	if (!m_LockOutSymbolRedraw)
	{
		static_cast<CMainFrame*> (AfxGetMainWnd())->ResetAllSymbols();
	}

	POSITION p = m_pLibTemplate->GetFirstDocPosition();

	while (p != NULL)
	{
		CLibraryDoc *t = static_cast<CLibraryDoc*> (m_pLibTemplate->GetNextDoc(p));
		t->ResetSymbols();
	}
}
//-------------------------------------------------------------------------
void CConCadApp::SaveAll()
{
	// Save a backup copy of all of the files so far
	POSITION p = m_pDocTemplate->GetFirstDocPosition();

	while (p != NULL)
	{
		CConCadMultiDoc *t = static_cast<CConCadMultiDoc*> (m_pDocTemplate->GetNextDoc(p));

		// Force an auto-save...
		t->AutoSave();
	}

}
//-------------------------------------------------------------------------

//=========================================================================
//== Message handler                                                     ==
//=========================================================================
//---------------------------------------------------------------------

void CConCadApp::OnMyFileOpen()
{
	//manual open using CFileDialog to get around buggy Microsoft MFC code that affects Windows 8.1
	//example code copied and modified taken from http://yourprosoft.blogspot.com/2012/01/mfc-encountered-improper-argument.html
	
	CFileDialog pDlg(TRUE, _T("*.con"), NULL, OFN_HIDEREADONLY | OFN_OVERWRITEPROMPT,
					_T("ConCAD files (*.con;*.dsn)|*.con;*.dsn|ConCAD templates (*.cct)|*.cct|All files (*.*)|*.*||"), AfxGetMainWnd());

	if(pDlg.DoModal()==IDOK)
	{
		CString strDocFileName = pDlg.GetPathName();

		//the next line is optained from the following mfc source file
		//C:\Program Files\Microsoft Visual Studio 9.0\VC\atlmfc\src\mfc\docmgr.cpp
		AfxGetApp()->OpenDocumentFile(strDocFileName);
	}
}

//-------------------------------------------------------------------------
static int CountDocuments(CDocTemplate* pTemplate)
{
	int count = 0;
	for (POSITION p = pTemplate->GetFirstDocPosition(); p != NULL; pTemplate->GetNextDoc(p))
	{
		++count;
	}
	return count;
}

//-------------------------------------------------------------------------
// File -> New: the start dialog (blank design, from a template, ...)
void CConCadApp::OnFileNewDesign()
{
	ShowStartDialog(false);
}

//-------------------------------------------------------------------------
void CConCadApp::ShowStartDialog(bool bStartup)
{
	CDlgStart dlg(m_pMainWnd);
	dlg.m_bStartup = bStartup;
	if (m_pRecentFileList != NULL)
	{
		for (int i = 0; i < m_pRecentFileList->GetSize(); ++i)
		{
			dlg.m_recent.Add((*m_pRecentFileList)[i]);
		}
	}
	if (dlg.DoModal() != IDOK)
	{
		return;
	}

	switch (dlg.m_choice)
	{
		case CDlgStart::chNew:
			NewBlankDesign();
			break;
		case CDlgStart::chTemplate:
			OnFileNewFromTemplate();
			break;
		case CDlgStart::chBrowse:
			OnMyFileOpen();
			break;
		case CDlgStart::chRecent:
			OpenDocumentFile(dlg.m_sFile);
			break;
	}
}

//-------------------------------------------------------------------------
// File -> New from Template: pick a .cct (Documents\ConCAD\Templates first)
void CConCadApp::OnFileNewFromTemplate()
{
	CString filter;
	filter.Format(_T("ConCAD templates (*%s)|*%s|All files (*.*)|*.*||"), CConCadMultiDoc::TEMPLATE_EXT, CConCadMultiDoc::TEMPLATE_EXT);
	CFileDialog dlg(TRUE, CConCadMultiDoc::TEMPLATE_EXT + 1, NULL, OFN_HIDEREADONLY | OFN_FILEMUSTEXIST, filter, AfxGetMainWnd());
	const CString dir = CConCadMultiDoc::GetTemplateDir();
	dlg.m_ofn.lpstrInitialDir = dir;
	dlg.m_ofn.lpstrTitle = _T("New from Template");
	if (dlg.DoModal() == IDOK)
	{
		NewDesignFromTemplate(dlg.GetPathName());
	}
}

void CConCadApp::NewDesignFromTemplate(const CString& path)
{
	if (CConCadMultiDoc::NewFromTemplate(m_pDocTemplate, path) != NULL)
	{
		ShowDesignDetailsLater();
	}
}

// Posted, so the new design's window is shown before the dialog opens
void CConCadApp::ShowDesignDetailsLater()
{
	if (m_pMainWnd != NULL)
	{
		m_pMainWnd->PostMessage(WM_COMMAND, IDM_FILEDESIGN);
	}
}

//-------------------------------------------------------------------------
// A new blank design: ask which title block it should use (when set to),
// remember the choice, then create it (CConCadMultiDoc::OnNewDocument
// applies it) and open Design Details.
void CConCadApp::NewBlankDesign()
{
	if (m_bStartupDone && CConCadRegistry::GetAskNewTitleBlock())
	{
		CPickTitleTemplateDlg dlg(AfxGetMainWnd());
		dlg.m_sName = CConCadRegistry::GetNewTitleBlock();
		if (dlg.DoModal() != IDOK)
		{
			return;
		}
		CConCadRegistry::SetNewTitleBlock(dlg.m_sName);
		if (dlg.m_bDontAsk)
		{
			CConCadRegistry::SetAskNewTitleBlock(false);
		}
	}

	const int before = CountDocuments(m_pDocTemplate);
	CWinAppEx::OnFileNew();
	if (CountDocuments(m_pDocTemplate) > before)
	{
		ShowDesignDetailsLater();
	}
}

//-------------------------------------------------------------------------
// This is the idle time processing
BOOL CConCadApp::OnIdle(LONG nCount)
{
	CWinAppEx::OnIdle(nCount);

	if (nCount == 0)
	{
		CLibraryCollection::DoIdle();
		CMainFrame* pFrame = DYNAMIC_DOWNCAST(CMainFrame, m_pMainWnd);
		if (pFrame != NULL)
		{
			pFrame->UpdateToolWindow();
		}
	}

	return FALSE;
}

//-------------------------------------------------------------------------
// Process the main window accelerator keys when a MFC dialog has the focus.
// This is an implementation suggested by Microsoft KB100770.
BOOL CConCadApp::ProcessMessageFilter(int code, LPMSG lpMsg)
{
	return CWinAppEx::ProcessMessageFilter(code, lpMsg);
}

//-------------------------------------------------------------------------
void CConCadApp::OnLibLib()
{
	if (CDlgLibraryBox(AfxGetMainWnd()).DoModal() == LIBRARYBOX_ORGANIZE)
	{
		OrganizeLibraries();
	}
}
//-------------------------------------------------------------------------
// Library Setup -> Organize: run the Library Organizer
// (tools/LibraryOrganizer, CHANGES.md §26). ConCAD waits with its window
// disabled while the organizer changes the library files and list, then
// reads all libraries again.
// Installed next to ConCAD.exe; in a build tree it is in tools\<toolDir>
// (ConCAD.exe is in Debug\ or Release\)
CString CConCadApp::FindTool(const TCHAR* exeName, const TCHAR* toolDir)
{
	TCHAR szModule[MAX_PATH];
	GetModuleFileName(NULL, szModule, MAX_PATH);
	CString dir(szModule);
	dir = dir.Left(dir.ReverseFind('\\') + 1);
	CString exe = dir + exeName;
	if (GetFileAttributes(exe) == INVALID_FILE_ATTRIBUTES)
	{
		exe = dir + _T("..\\tools\\") + toolDir + _T("\\") + exeName;
	}
	return GetFileAttributes(exe) == INVALID_FILE_ATTRIBUTES ? CString() : exe;
}

void CConCadApp::OrganizeLibraries()
{
	const CString exe = FindTool(_T("LibraryOrganizer.exe"), _T("LibraryOrganizer"));
	if (exe.IsEmpty())
	{
		AfxMessageBox(_T("The Library Organizer (LibraryOrganizer.exe) was not found next to ConCAD.exe."));
		return;
	}

	// The libraries are read again afterwards, so none may be open
	for (int i = 0; CLibraryCollection::GetLibraryByIndex(i) != NULL; ++i)
	{
		if (IsLibInUse(CLibraryCollection::GetLibraryByIndex(i)))
		{
			AfxMessageBox(_T("Close the library windows and the symbol and module editors first, then click Organize again."));
			return;
		}
	}

	// The organizer reads ConCAD's library list from the registry
	CLibraryCollection::SaveToRegistry();

	CString cmd;
	cmd.Format(_T("\"%s\" /concad"), (LPCTSTR)exe);
	STARTUPINFO si = { sizeof(si) };
	PROCESS_INFORMATION pi = {};
	BOOL started = CreateProcess(exe, cmd.GetBuffer(), NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
	cmd.ReleaseBuffer();
	if (!started)
	{
		DWORD err = GetLastError();
		CLog::Write(_T("Library Organizer %s could not be started (error %u)"), (LPCTSTR)exe, err);
		AfxMessageBox(_T("The Library Organizer could not be started."));
		return;
	}
	CloseHandle(pi.hThread);
	CLog::Write(_T("Library Organizer started: %s"), (LPCTSTR)exe);

	// Wait, keeping ConCAD painted but not usable
	CWnd* pMain = AfxGetMainWnd();
	pMain->EnableWindow(FALSE);
	bool quit = false;
	while (!quit && MsgWaitForMultipleObjects(1, &pi.hProcess, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0 + 1)
	{
		MSG msg;
		while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
		{
			if (msg.message == WM_QUIT)
			{
				PostQuitMessage((int) msg.wParam);
				quit = true;
				break;
			}
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
	}
	CloseHandle(pi.hProcess);
	pMain->EnableWindow(TRUE);
	if (quit)
	{
		return;
	}
	pMain->SetForegroundWindow();

	// Read the (possibly changed) library list and libraries again
	CLibraryCollection::Clear();
	LoadLibraries();
	ResetAllSymbols();
	CLog::Write(_T("Library Organizer closed; libraries read again"));
}
//-------------------------------------------------------------------------
void CConCadApp::OnAppAbout()
{
	CDlgAbout().DoModal();
}
//-------------------------------------------------------------------------
void CConCadApp::OnHelpHelp()
{
	CString url = "file://" + CString(m_pszHelpFilePath);
	ShellExecute(AfxGetMainWnd()->m_hWnd, _T("open"), url, NULL, NULL, SW_SHOWNORMAL);

}
//-------------------------------------------------------------------------
BOOL CConCadApp::ChooseColor(COLORREF &col)
{
	// Bring up the colour dialogue...
	CHOOSECOLOR c;
	c.lStructSize = sizeof (c);
	c.hwndOwner = AfxGetMainWnd()->m_hWnd;
	c.hInstance = NULL;
	c.rgbResult = col;
	c.Flags = CC_ANYCOLOR | CC_RGBINIT;
	c.lCustData = 0;
	c.lpfnHook = NULL;
	c.lpTemplateName = NULL;
	c.lpCustColors = &m_colours[0];

	if (::ChooseColor(&c))
	{
		col = c.rgbResult;
		return TRUE;
	}

	return FALSE;
}

BOOL CConCadApp::GetSavedWindowRect(CRect& rect)
{
	int flags = 0, show = 0;
	return CWinAppEx::LoadWindowPlacement(rect, flags, show);
}

BOOL CConCadApp::LoadWindowPlacement(CRect& rectNormalPosition, int& nFflags, int& nShowCmd)
{
	if (m_hiddenWindow)
	{	// Force window to be hidden
		nShowCmd = SW_HIDE;
		BOOL result = CWinAppEx::LoadWindowPlacement(rectNormalPosition, nFflags, nShowCmd);
		nShowCmd = SW_HIDE;
		m_nCmdShow = SW_HIDE;
		return result;
	}
	return CWinAppEx::LoadWindowPlacement(rectNormalPosition, nFflags, nShowCmd);
}
