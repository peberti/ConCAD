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

#if !defined(AFX_LIBRARYSQLITE_H__0CCD1C42_BFDF_4445_95C4_0C8B663414CB__INCLUDED_)
#define AFX_LIBRARYSQLITE_H__0CCD1C42_BFDF_4445_95C4_0C8B663414CB__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000
#include "Symbol.h"
#include "LibraryStore.h"
#include "SQLite/CppSQLite3U.h"

class CLibrarySQLite: public CLibraryStore
{
	// Write data (the drawing XML) and the name records; type 0 = symbol,
	// 1 = module.  Returns false (after reporting) on a database error.
	bool StoreData(CLibraryStoreNameSet *nwSymbol, CStreamMemory &data, int type);
protected:
	// Here is our connection to the library
	CppSQLite3DB m_database;

	// Delete a symbol from the database
	void DeleteSymbol(int SymbolID);

public:
	// modules: a module library (.CCMod) instead of a symbol library (.TCLib)
	explicit CLibrarySQLite(bool modules = false);
	virtual ~CLibrarySQLite();

	// The file: m_name + ".TCLib" or ".CCMod"
	CString GetFileName() const;

	// Number of symbols and modules in an SQLite library file (without
	// attaching it); false if it cannot be read
	static bool CountRecords(const CString& file, int& symbols, int& modules);

	// Attach this library to a file
	virtual BOOL Attach(const TCHAR *filename) OVERRIDE;

	// Write a symbol to this library
	virtual void Store(CLibraryStoreNameSet *nwSymbol, CConCadMultiSymbolDoc &document) OVERRIDE;
	virtual bool StoreModule(CLibraryStoreNameSet *nwSymbol, CStreamMemory &data) OVERRIDE;
	virtual void GetAttributeValues(std::vector<std::pair<CString, CString> >& values) OVERRIDE;

	// Delete a symbol from this library
	virtual void DeleteSymbol(CLibraryStoreNameSet &symbol) OVERRIDE;

	// Do any idle time tasks...
	virtual void OnIdle() OVERRIDE;

	// Get the Archive to load from
	virtual CStream *GetMethodArchive(CLibraryStoreNameSet *symbol) OVERRIDE;

	// All attributes in one query (for searching)
	virtual void LoadAllFields() OVERRIDE;

	// Create a new library database
	virtual bool Create(const TCHAR *filename) OVERRIDE;

	// Cleanup a library (runs VACUUM)
	virtual BOOL Cleanup() OVERRIDE;

	// Is an upgrade required before editing this library?
	virtual BOOL MustUpgrade() OVERRIDE;

	// Upgrade to the latest version of the library system
	virtual BOOL Upgrade(CLibraryStore *) OVERRIDE;
};

#endif // !defined(AFX_LIBRARYSQLITE_H__0CCD1C42_BFDF_4445_95C4_0C8B663414CB__INCLUDED_)
