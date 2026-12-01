/*
 * Project:		TinyCAD program for schematic capture
 *				https://www.tinycad.net
 * Copyright:	� 1994-2019 Matt Pyne
 * License:		Lesser GNU Public License 2.1 (LGPL)
 *				http://www.opensource.org/licenses/lgpl-license.html
 */

#pragma once

#include "context.h"
#include "stream.h"
#include "xmlwriter.h"
#include <map>
#include <vector>

//=========================================================================
// Case-insensitive comparator for CString keys in the user-token map.
struct CDetailsTokenKeyLess
{
	bool operator()(const CString& a, const CString& b) const
	{
		return a.CompareNoCase(b) < 0;
	}
};

typedef std::map<CString, CString, CDetailsTokenKeyLess> CDetailsTokenMap;

// One revision-history record, added by File -> Create version.
struct SRevisionEntry
{
	CString rev;          // the version, e.g. "R7"
	CString date;         // issue date (YYYY-MM-DD)
	CString description;  // change description; may contain '\n'
	CString revisedBy;
};
typedef std::vector<SRevisionEntry> CRevisionHistory;

class CDetails
{
private:
	static const int M_NBOXWIDTH;
	static const int M_NLINEHEIGHT;
	static const int M_NRULERHEIGHT;
	//-- How many pixels in each milimetre
	static const int M_NPIXELSPERMM;
	//-- The default size of the page
public:
	static const CSize M_SZMAX;
	// The size of the page
	CSize m_szPage;
	//-- Do we display the details box?
	bool m_bIsVisible;
	//-- Do we show the rulers at the side of the page?
	bool m_bHasRulers;
	//-- How many divisions in the horizontal ruler?
	int m_iHorizRulerSize;
	//-- How many divisions in the vertical ruler?
	int m_iVertRulerSize;
	//-- The date when this design was last edited/saved
	CString m_szLastChange;
	//-- The title of this design
	CString m_sTitle;
	//-- The author of this design
	CString m_sAuthor;
	//-- The revision code of this design
	CString m_sRevision;
	//-- The document number of this design
	CString m_sDocNo;
	//-- The organisation which designed this design
	CString m_sOrg;
	//-- Free-text description of this design
	CString m_sDescription;
	//-- Revision history, oldest first (File -> Create version appends)
	CRevisionHistory m_oRevisionHistory;
	//-- Transient: number of revision-history rows the title-block SVG shows
	//-- (highest N of its {RevN...} tokens).  Set by ResolveTitleBlock().
	int m_nHistoryRows;
	//-- The number of sheets in this design
	CString m_sSheets;
	//-- User-defined name/value tokens, referenced as {name} in any field
	CDetailsTokenMap m_oUserTokens;
	//-- Custom title-block SVG.  Hybrid storage shared across all sheets:
	//--   m_sTitleBlockName  - name of a template in the title-block store, or
	//--                        empty for a one-off (Browse...) SVG. The named
	//--                        template wins on load so central edits propagate.
	//--   m_sTitleBlockSvg   - embedded fallback copy (base64 in the .dsn) used
	//--                        when the named template is absent — the guarantee
	//--                        that a shared .dsn always renders.
	//--   m_sEffectiveSvg    - transient resolved SVG actually rendered; not
	//--                        serialized. Set by ResolveTitleBlock().
	CString m_sTitleBlockName;
	CString m_sTitleBlockSvg;
	CString m_sEffectiveSvg;
	//-- Transient sheet context (this sheet's 1-based number / total sheets)
	//-- set by the owning CConCadDoc just before rendering or saving. Not serialized.
	int m_iSheetNum;
	int m_iSheetTotal;
	CDetails();
	~CDetails();

private:
	void Init();

public:
	void Reset();
	void Read(CStream& oArchive);
	void ReadEx(CStream& oArchive);
	void ReadXML(CXMLReader& xml, TransformSnap& oSnap);
	void WriteXML(CXMLWriter& xml) const;

	//-- Resolve the effective title-block SVG: prefer the named template from
	//-- the store (so installer/central updates take effect), else fall back to
	//-- the embedded copy.  Call after loading or after the picker changes the
	//-- selection; cheap enough to skip per-paint disk reads.
	void ResolveTitleBlock();

	//-- Draw the details box
private:
	void DisplayBox(CContext & dc, COption& oOption, CString sPathName) const;
	void DisplayRulers(CContext & dc, COption& oOption) const;

public:
	void Display(CContext & dc, COption& oOption, CString sPathName) const;
	bool IsVisible() const;
	bool HasRulers() const;
	bool IsPortrait() const;
	CString GetLastChange() const;
	CString GetTitle() const;
	CString GetAuthor() const;
	CString GetRevision() const;
	CString GetDocumentNumber() const;
	CString GetOrganisation() const;
	CString GetDescription() const;
	const CRevisionHistory& GetRevisionHistory() const;
	CString GetSheets() const;
	//-- The SVG text actually used to render the title block: the effective
	//-- resolved copy when available, else the embedded copy.  Empty when the
	//-- procedural (built-in) box is in use.  Used to discover {token} refs.
	CString GetTitleBlockSvg() const;
	CPoint GetPageBoundsAsPoint() const;
	CDPoint GetOverlap() const;
	CRect GetPageBoundsAsRect() const;
	void SetVisible(bool bIsVisible);
	void SetRulers(bool bHasRulers, int v, int h);
	void SetLastChange(const TCHAR* szLastChange);
	void SetTitle(CString sTitle);
	void SetAuthor(CString sAuthor);
	void SetRevision(CString sRevision);
	void SetDocumentNumber(CString sDocNo);
	void SetOrganisation(CString sOrganisation);
	void SetDescription(CString sDescription);
	void SetRevisionHistory(const CRevisionHistory& history);
	void SetSheets(CString sSheets);
	//-- User token accessors
	const CDetailsTokenMap& GetUserTokens() const;
	void SetUserTokens(const CDetailsTokenMap& tokens);

	//-- "Keep" in Design Details: fields and variables whose values new
	//-- designs start with.  Stored in the registry, not in the design.
	enum EKeepField { kfTitle, kfAuthor, kfOrganisation, kfDescription, kfRevision, kfDocument, kfCount };
	static bool IsFieldKept(int f);
	static void SetFieldKept(int f, bool bKeep);
	static CString GetKeptValue(int f);
	static void SetKeptValue(int f, const CString& sValue);
	static void GetKeptTokens(CDetailsTokenMap& tokens);
	static void SetKeptTokens(const CDetailsTokenMap& tokens);
	CString GetField(int f) const;
	void SetField(int f, const CString& sValue);
	//-- A new design: take the kept fields and variables
	void ApplyKeptValues();

	//-- File -> Save as Template / New from Template: empty every Design
	//-- Details field, the date and the revision history.  Variables keep
	//-- their names with empty values; page size and title block stay.
	void ClearDesignFields();
	//-- Resolve {token} references inside a string.  Built-in tokens map to the
	//-- fixed title-block fields; user-defined tokens override built-ins.
	CString Resolve(const CString& sInput) const;
	//-- Is sName a built-in token (Title, Author, ..., RevisedBy, Rev3Desc, ...)?
	static bool IsBuiltInToken(const CString& sName);
private:
	bool ResolveHistoryToken(const CString& sName, CString& sValue) const;
public:
	//-- Set the transient sheet context.  When num+total are both >0, m_sSheets
	//-- is rewritten as "<num> of <total>" so subsequent rendering and saving
	//-- pick up the auto-computed value.
	void SetSheetContext(int num, int total);
	//-- The Sheets field as it should be displayed (auto "N of M" when context
	//-- is set; otherwise the stored m_sSheets).
	CString GetSheetsDisplay() const;
	//-- Copy the fields that are considered design-wide (Title/Author/Revision/
	//-- DocNo/Organisation/Date, visibility, the user tokens and the SVG
	//-- title-block selection) from another CDetails.
	//-- Page size and rulers are NOT copied.
	void CopyDesignFields(const CDetails& src);
	//-- Set the page boundries from a CPoint
	void SetPageBounds(CPoint ptBounds);
	//-- Update the page boundries etc, using a printer device context
	void SetPageBounds(PRINTDLG& pd);
};
//=========================================================================
