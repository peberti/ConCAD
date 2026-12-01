/*
 * Project:		TinyCAD program for schematic capture
 *				https://www.tinycad.net
 * Copyright:	� 1994-2019 Matt Pyne
 * License:		Lesser GNU Public License 2.1 (LGPL)
 *				http://www.opensource.org/licenses/lgpl-license.html
 */

#include "stdafx.h"
#include "ConCadRegistry.h"
#include "concad.h"
#include "BuildId.h"
#include <assert.h>

const CString CConCadRegistry::M_SKEY = "Software\\ConCAD\\ConCAD\\1x20";
const CString CConCadRegistry::M_BUILDID = "BuildID";
const CString CConCadRegistry::M_INSTALLED = "Installed";
const CString CConCadRegistry::M_SPAGESIZE = "PageSize";
const CString CConCadRegistry::M_SPRINTSCALE = "PrintScaleFactor";
const CString CConCadRegistry::M_SPRINTBANDW = "PrintBandW";
const CString CConCadRegistry::M_SCONSATTHEME = "ConsatTheme";
const CString CConCadRegistry::M_SMDIMAXIMIZE = "MdiMaximize";
const CString CConCadRegistry::M_SMAXIMIZE = "Maximize";
const CString CConCadRegistry::M_SLIBRARIES = "Libraries";
const CString CConCadRegistry::M_AUTOUDPATES = "AutomaticUpdates";
const CString CConCadRegistry::M_AUTOUDPATEVERSION = "AutomaticUpdateVersion";
const CString CConCadRegistry::M_SNEWTITLEBLOCK = "NewTitleBlock";
const CString CConCadRegistry::M_SASKNEWTITLEBLOCK = "AskNewTitleBlock";
const CString CConCadRegistry::M_SLASTREVISEDBY = "LastRevisedBy";
const CString CConCadRegistry::M_SMODULELIBRARY = "ModuleLibrary";
const CString CConCadRegistry::M_SMODULELIBRARIES = "ModuleLibraries";
const CString CConCadRegistry::M_SCONSATCOLOR = "ConsatColor";
const CString CConCadRegistry::M_SFACTORYCOLOR = "FactoryColor";

//=========================================================================
//== ctor/dtor/initializing                                              ==
//=========================================================================

//-------------------------------------------------------------------------
//-- Attach this object to the registry
CConCadRegistry::CConCadRegistry() :
	CRegistry()
{
	m_oKey.Create(HKEY_CURRENT_USER, M_SKEY);

	// Get the installer date
	CString installedAt = GetInstalledFileTime();

	// Do we need to copy the example files?
	if (super::GetString(M_BUILDID, "") != BUILD_UUID || super::GetString(M_INSTALLED, "") != installedAt)
	{
		CopyExampleFiles();
		if (!installedAt.IsEmpty())
		{
			super::Set(M_INSTALLED, installedAt);
		}
	}

	// Does the registry information exist - if not create it
	if (!keyExists(M_SPAGESIZE))
	{
		CreateDefaultEntries();
	}
}
//-------------------------------------------------------------------------
CConCadRegistry::~CConCadRegistry()
{
}

//-------------------------------------------------------------------------
//-- Try and determine when TinyCAD was installed, so we can see if it has
//	 changed/been re-installed.
CString CConCadRegistry::GetInstalledFileTime()
{
	CString app_installed_file = CConCadApp::GetAppDir("") + _T("installed.txt");
	auto hFile = CreateFile(app_installed_file, GENERIC_READ, FILE_SHARE_READ, NULL,
		OPEN_EXISTING, 0, NULL);

	if (hFile == INVALID_HANDLE_VALUE)
	{
		// File not found
		return "";
	}
	FILETIME ftCreate, ftAccess, ftWrite;
	SYSTEMTIME stUTC, stLocal;
	DWORD dwRet;

	// Retrieve the file times for the file.
	if (!GetFileTime(hFile, &ftCreate, &ftAccess, &ftWrite))
	{
		return "";
	}

	// Convert the last-write time to local time.
	FileTimeToSystemTime(&ftWrite, &stUTC);
	SystemTimeToTzSpecificLocalTime(NULL, &stUTC, &stLocal);

	// Build a string showing the date and time.
	CString r;
	r.Format(TEXT("%02d/%02d/%d  %02d:%02d"),
		stLocal.wMonth, stLocal.wDay, stLocal.wYear,
		stLocal.wHour, stLocal.wMinute);

	return r;
}

//-------------------------------------------------------------------------
//-- Copy the example files from the installation folder to the users
//   My Documents folder
void CConCadRegistry::CopyExampleFiles()
{
	// Make a copy of the examples and libraries
	const TCHAR* from_paths[] = { _T("library"), _T("examples") };
	for (int i = 0; i < 2; ++i)
	{
		CString app_dir = CConCadApp::GetAppDir(from_paths[i]);
		CString to_dir = CConCadApp::GetMyDocumentDir(from_paths[i]);

		// Create the folder
		SHCreateDirectoryEx(NULL,to_dir, NULL);

		// Now copy the files
		FindFile theFind(app_dir + _T("*.*"));
		if (theFind.Success())
		{
			do
			{
				if (theFind.IsFile())
				{
					CString from_file = app_dir + theFind.GetName();
					CString to_file = to_dir + theFind.GetName();
					// A module library the user still has as a .TCLib is
					// renamed to .CCMod on start (CConCadApp::ReadRegistry);
					// the bundled copy must not take its place.
					if (to_file.Right(6).CompareNoCase(_T(".CCMod")) == 0)
					{
						FindFile old(to_file.Left(to_file.GetLength() - 6) + _T(".TCLib"));
						if (old.Success())
						{
							continue;
						}
					}
					if (CopyFile(from_file, to_file, TRUE) && i == 0) // not copied over an existing file
					{
						AddBundledLibrary(to_file);
					}
				}
			} while (theFind.FindNext());
		}
	}

	// Set a flag in the registry
	super::Set(M_BUILDID, CString(BUILD_UUID));

}

//-------------------------------------------------------------------------
//-- A library the installer bundled (<exe dir>\library) was copied to the
//	 user's library folder: attach it, unless a library with the same file
//	 name is attached already.  A module library (.CCMod) becomes the
//	 preselected one in Store Module if none is set.  (On a machine without
//	 ConCAD settings CreateDefaultEntries attaches the folder's libraries
//	 too.)
void CConCadRegistry::AddBundledLibrary(const CString& file)
{
	const CString ext = file.Right(6);
	const bool modules = ext.CompareNoCase(_T(".CCMod")) == 0;
	if (!modules && ext.CompareNoCase(_T(".TCLib")) != 0)
	{
		return;
	}
	const CString name = file.Left(file.GetLength() - 6);
	const CString title = name.Mid(name.ReverseFind('\\') + 1);
	const CString key = modules ? M_SMODULELIBRARIES : M_SLIBRARIES;

	CString libraries = super::GetString(key, "");
	int pos = 0;
	CString entry = libraries.Tokenize(_T(","), pos);
	while (!entry.IsEmpty())
	{
		if (entry.Mid(entry.ReverseFind('\\') + 1).CompareNoCase(title) == 0)
		{
			return;
		}
		entry = libraries.Tokenize(_T(","), pos);
	}
	if (!libraries.IsEmpty())
	{
		libraries += _T(",");
	}
	super::Set(key, libraries + name);

	if (modules && GetModuleLibrary().IsEmpty())
	{
		SetModuleLibrary(name);
	}
}
//-------------------------------------------------------------------------
//-- Write the initial data to the registry
void CConCadRegistry::CreateDefaultEntries()
{
	TRACE("Virgin install detected:  CConCadRegistry::CreateDefaultEntries() is creating the very first registry entries for Tinycad\n");

	// Save the page size setup
	SetPageSize(CSize(297 * PIXELSPERMM, 210 * PIXELSPERMM));
	SetMaximize(false);

	// Search the default library directory for libraries
	for (int l = 0; l < 3; l++)
	{
		CString sSearch = CConCadApp::GetMyDocumentDir("library");

		if (l == 0)
		{
			sSearch += "*.idx";
		}
		else if (l == 1)
		{
			sSearch += "*.mdb";
		}
		else
		{
			sSearch += "*.TCLib";
		}

		FindFile theFind(sSearch);

		if (theFind.Success())
		{
			CString Libraries = "";

			do
			{
				if (theFind.IsFile())
				{
					// Add this library to the list of libraries in use
					if (Libraries != "") Libraries += ",";
					Libraries += CConCadApp::GetMyDocumentDir("library") /* + "library\\" */ + theFind.GetName();
					// Remove the extension (of .idx or .mdb or .TCLib)
					Libraries = Libraries.Left(Libraries.ReverseFind('.'));
				}
			} while (theFind.FindNext());

			super::Set("Libraries", Libraries);
		}
	}

	// ... and the module libraries
	CString sModuleLibs;
	FindFile theFind(CConCadApp::GetMyDocumentDir("library") + _T("*.CCMod"));
	if (theFind.Success())
	{
		do
		{
			if (theFind.IsFile())
			{
				CString name = CConCadApp::GetMyDocumentDir("library") + theFind.GetName();
				if (!sModuleLibs.IsEmpty()) sModuleLibs += ",";
				sModuleLibs += name.Left(name.ReverseFind('.'));
			}
		} while (theFind.FindNext());
		super::Set(M_SMODULELIBRARIES, sModuleLibs);
	}
}
//-------------------------------------------------------------------------

//=========================================================================
//== Accessor for application settings                                   ==
//=========================================================================

//-------------------------------------------------------------------------
//-- Returns the page size
CSize CConCadRegistry::GetPageSize()
{
	CSize szReturn = super::GetSize(M_SPAGESIZE, CSize());

	return szReturn;
}
//-------------------------------------------------------------------------
//-- Returns the print scale
double CConCadRegistry::GetPrintScale()
{
	double nReturn = super::GetDouble(M_SPRINTSCALE, 100);

	return nReturn;
}
//-------------------------------------------------------------------------
//-- Returns black and white print
bool CConCadRegistry::GetPrintBandW()
{
	bool bReturn = super::GetBool(M_SPRINTBANDW, false);

	return bReturn;
}
//-------------------------------------------------------------------------
//-- Returns true for the Consat design-system theme (default)
bool CConCadRegistry::GetConsatTheme()
{
	return super::GetBool(M_SCONSATTHEME, true);
}
//-------------------------------------------------------------------------
//-- Returns MDI child window state
bool CConCadRegistry::GetMDIMaximize()
{
	bool bReturn = super::GetBool(M_SMDIMAXIMIZE, false);

	return bReturn;
}
//-------------------------------------------------------------------------
//-- Returns main window state
bool CConCadRegistry::GetMaximize()
{
	bool bReturn = super::GetBool(M_SMAXIMIZE, false);

	return bReturn;
}
//-------------------------------------------------------------------------
//-- Returns list of libraries
CStringList* CConCadRegistry::GetLibraryNames()
{
	CStringList* colReturn = CRegistry::GetStringList(M_SLIBRARIES);

	return colReturn;
}
//-------------------------------------------------------------------------
//-- Returns list of module libraries
CStringList* CConCadRegistry::GetModuleLibraryNames()
{
	return CRegistry::GetStringList(M_SMODULELIBRARIES);
}
//-------------------------------------------------------------------------
//-- Are automatic updates on (1), off (0) or unconfigured (-1)?
int CConCadRegistry::GetAutomaticUpdatesOn()
{
	return CRegistry::GetInt(M_AUTOUDPATES,-1);
}
//-------------------------------------------------------------------------
//-- What was the last version of TinyCAD update the user was told about?
CString CConCadRegistry::GetLastAutomaticUpdateVersion()
{
	return CRegistry::GetString(M_AUTOUDPATEVERSION, "");
}
//-------------------------------------------------------------------------
//-- Title-block template for new designs (template name; empty = built-in)
CString CConCadRegistry::GetNewTitleBlock()
{
	return CRegistry::GetString(M_SNEWTITLEBLOCK, "");
}
//-------------------------------------------------------------------------
//-- Ask for the title block on File -> New?
bool CConCadRegistry::GetAskNewTitleBlock()
{
	return CRegistry::GetBool(M_SASKNEWTITLEBLOCK, true);
}
//-------------------------------------------------------------------------
//-- "Revised by" last entered in File -> Create version
CString CConCadRegistry::GetLastRevisedBy()
{
	return CRegistry::GetString(M_SLASTREVISEDBY, "");
}
//-------------------------------------------------------------------------
//-- Module library last chosen in the Store Module dialog
CString CConCadRegistry::GetModuleLibrary()
{
	return CRegistry::GetString(M_SMODULELIBRARY, "");
}
//-------------------------------------------------------------------------
//-- Colours of Object -> Colour -> Consat (blue) and Factory (red)
COLORREF CConCadRegistry::GetConsatColor()
{
	return (COLORREF)CRegistry::GetInt(M_SCONSATCOLOR, (int)RGB(0, 0, 255));
}
COLORREF CConCadRegistry::GetFactoryColor()
{
	return (COLORREF)CRegistry::GetInt(M_SFACTORYCOLOR, (int)RGB(255, 0, 0));
}
//-------------------------------------------------------------------------


//=========================================================================
//== Mutator for application settings                                    ==
//=========================================================================

//-------------------------------------------------------------------------
//-- Changes the page size
void CConCadRegistry::SetPageSize(CSize szPage)
{
	super::Set(M_SPAGESIZE, szPage);
}
//-------------------------------------------------------------------------
//-- Changes the print scale
void CConCadRegistry::SetPrintScale(double nPrintScale)
{
	super::Set(M_SPRINTSCALE, nPrintScale);
}
//-------------------------------------------------------------------------
//-- Changes black and white print
void CConCadRegistry::SetPrintBandW(bool bPrintBandW)
{
	CConCadRegistry::Set(M_SPRINTBANDW, bPrintBandW);
}
//-------------------------------------------------------------------------
//-- Changes the application theme
void CConCadRegistry::SetConsatTheme(bool bConsat)
{
	CConCadRegistry::Set(M_SCONSATTHEME, bConsat);
}
//-------------------------------------------------------------------------
//-- Changes MDI child window state
void CConCadRegistry::SetMDIMaximize(bool bMDIMaximize)
{
	CConCadRegistry::Set(M_SMDIMAXIMIZE, bMDIMaximize);
}
//-------------------------------------------------------------------------
//-- Changes Changes main window state
void CConCadRegistry::SetMaximize(bool bMaximize)
{
	CConCadRegistry::Set(M_SMAXIMIZE, bMaximize);
}
//-------------------------------------------------------------------------
//-- Save auto-update preferences
void CConCadRegistry::SetAutomaticUpdatesOn(bool on)
{
	CConCadRegistry::Set(M_AUTOUDPATES, on ? 1 : 0);
}
//-------------------------------------------------------------------------
//-- What was the last version of TinyCAD update the user was told about
void CConCadRegistry::SetLastAutomaticUpdateVersion(CString version)
{
	CConCadRegistry::Set(M_AUTOUDPATEVERSION, version);
}
//-------------------------------------------------------------------------
//-- Changes the title-block template for new designs
void CConCadRegistry::SetNewTitleBlock(CString name)
{
	CConCadRegistry::Set(M_SNEWTITLEBLOCK, name);
}
//-------------------------------------------------------------------------
//-- Changes whether File -> New asks for the title block
void CConCadRegistry::SetAskNewTitleBlock(bool bAsk)
{
	CConCadRegistry::Set(M_SASKNEWTITLEBLOCK, bAsk);
}
//-------------------------------------------------------------------------
//-- Remembers the "Revised by" entered in File -> Create version
void CConCadRegistry::SetLastRevisedBy(CString name)
{
	CConCadRegistry::Set(M_SLASTREVISEDBY, name);
}
//-------------------------------------------------------------------------
//-- Changes the module library
void CConCadRegistry::SetModuleLibrary(CString name)
{
	CConCadRegistry::Set(M_SMODULELIBRARY, name);
}
//-------------------------------------------------------------------------
void CConCadRegistry::SetConsatColor(COLORREF c)
{
	CConCadRegistry::Set(M_SCONSATCOLOR, (int)c);
}
void CConCadRegistry::SetFactoryColor(COLORREF c)
{
	CConCadRegistry::Set(M_SFACTORYCOLOR, (int)c);
}
//-------------------------------------------------------------------------

