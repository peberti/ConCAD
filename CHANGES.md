# ConCAD changes

This document describes the features added in this round of development,
how they work, and how to test them. All changes are in the `src/`
directory of the ConCAD project. The XML `.dsn` file format is the only
serialization format affected; the legacy binary format is unchanged.

Build with Visual Studio (Community 2019/2022 with the MFC component
installed). Open `ConCad.sln` at the repo root, then Build → Build
Solution (Ctrl+Shift+B).

---

## Release 3.01.00 (2026-06-14)

First numbered ConCAD release. It collects the schematic-documentation
features this fork adds over upstream TinyCAD, plus SQLite-library
robustness fixes and packaging changes. Each item below is documented in
full in the correspondingly numbered section.

**Schematic / title-block features**

- **User-defined title-block tokens** — `{TokenName}` substitution in
  title-block fields, free Text, and Note objects, edited under
  `Edit → Design Details…` (Ctrl+D). (§1)
- **Automatic "Sheets X of Y"** — the `{Sheets}` built-in token,
  recomputed on every paint and save. (§2)
- **Shared design details + tokens across all sheets** — title-block
  fields and tokens propagate to every sheet on Apply. (§3)
- **Cable tool** (F3, was Shift+F2 — see §30) — a wire-like object, electrically
  equivalent to a wire in the netlist. (§4)
- **Connector library type + per-instance color** — symbols flagged as
  connectors can carry a per-instance color override. (§5)
- **SVG title blocks** — pick an SVG title block per design, with bundled
  templates. (§7)
- **`Options → Settings` "Drawing" defaults page**. (§8)
- **Export as PDF** — export the active sheet to PDF, with toolbar
  button. (§9)

**Robustness**

- **SQLite library open/delete robustness** — no longer crashes or
  aborts when opening read-only or deleting SQLite-backed libraries. (§6)

**Packaging**

- Versioning unified at **3.01.00**: installer `PRODUCT_VERSION` and the
  EXE resource version (`3.1.0.0`) now match.
- Installer renamed to `installer/ConCAD.nsi`; it no longer bundles
  symbol libraries or example circuits — a fresh install starts with no
  libraries.

All schematic changes affect the XML `.dsn` format only; the legacy
binary format is unchanged, and older `.dsn` files still load.

---

## 1. Design Details: user-defined tokens

You can use named text variables (tokens) and reference them with
`{TokenName}` syntax. Tokens are substituted at render time in the
title-block fields, the SVG title block, **free Text objects, and Note
objects**. They are deliberately **not** substituted in electrical
labels or pin references, so the netlist is unaffected.

### Where it lives in the UI

`Edit → Design Details…` (Ctrl+D — moved from the File menu) has these
tabs:

- **Design** — the title-block fields (Title, Author, Revision,
  Document, Organisation, Date), the visibility checkbox, **and the
  Variables editor** (folded in from what used to be a separate tab).
- **Guides** — the rulers configuration.
- **Title Block** — the SVG title-block picker (see §7).

The Variables editor on the Design tab lists each referenced token as a
read-only **Name** label with an editable **Value** field (a scrollbar
appears when there are more tokens than fit). There is no Add/Remove —
a token appears automatically as soon as you type `{TokenName}`
somewhere it is substituted, and drops off when no longer referenced.

### How to use

1. Type `{ProjectCode}` into any title-block field, free Text, or Note.
2. Open `Edit → Design Details…` (Design tab). `ProjectCode` is listed
   under Variables; type its value (e.g. `PRJ-001`) and click OK.
3. Everywhere `{ProjectCode}` appears now renders `PRJ-001`.

A token whose value is **empty** is drawn as written — e.g. `{Organisation}`
or `{ProjectCode}` — so unfilled fields are visible in the drawing (and in
prints/PDFs) until they are filled in. This applies to the built-ins and
the user variables alike; only the revision-history row tokens
(`{Rev1Desc}` etc.) stay blank so unused table rows stay empty. The
classic built-in title box (no SVG) prints its fields directly and is
unchanged. (`src/Details.cpp`, `CDetails::Resolve`.)

Token names use letters, digits and underscores and cannot start with a
digit; reserved built-in names (below) are rejected.

### Built-in tokens

The following names work without defining anything (case-insensitive):

| Token            | Resolves to                |
|------------------|----------------------------|
| `{Title}`        | the Title field            |
| `{Author}`       | the Author field           |
| `{Revision}`     | the Revision field         |
| `{DocNo}`        | the Document Number field  |
| `{Document}`     | (alias of `{DocNo}`)       |
| `{Organisation}` | the Organisation field     |
| `{Org}`          | (alias of `{Organisation}`)|
| `{Sheets}`       | the auto "N of M" string   |
| `{Date}`         | the Date field             |

User-defined tokens override built-ins if you reuse a name (we block
exact-name collisions — the Add dialog refuses reserved names like
`Title`, `Author`, etc.).

### Notes

- Tokens can reference other tokens. Resolution runs up to 8 passes,
  which catches cycles safely. A token referenced only through another
  token's value still counts as "used" and stays listed.
- Unknown tokens are left as-is (literal `{XYZ}`).
- Tokens are stored inside each sheet's `<DETAILS>` block as
  `<USERTOKEN name="...">value</USERTOKEN>` entries and are shared across
  all sheets. Old `.dsn` files without tokens still load. Tokens that are
  no longer referenced anywhere are pruned on the next save.

### Files changed

- `src/Details.h`, `src/Details.cpp` (`GetTitleBlockSvg`, `Resolve`
  fast-path)
- `src/DetailsPropertyPages.h`, `src/DetailsPropertyPages.cpp` (Variables
  editor embedded on the Design page; reference discovery across all
  sheets' Text/Note objects; old `IDD_DETAILS_PAGE3` "Variables" tab no
  longer shown)
- `src/DetailsPropertySheet.cpp` (drops the separate Variables page)
- `src/DrawText.cpp`, `src/DrawNoteText.cpp`, `src/Object.h` (token
  substitution in free Text / Note objects)
- `src/ConCad.rc` (Design page hosts the Variables editor; Design
  Details moved to the Edit menu), `src/resource.h` (new control IDs)

---

## 2. Automatic "Sheets X of Y"

The Sheets cell of the title block is now computed automatically from
the current sheet's position within the multi-sheet design.

### Where it shows up

- **Title block (on the page)**: rendered as `1 of 3`, `2 of 3`, etc.
  for each sheet.
- **`File → Design Details…` → Design tab**: the Sheets field is
  labeled **"Sheets (auto)"** and shown read-only / grayed-out with
  the current value for reference.

### How it works

Before each paint and each save, the document computes:

- `current sheet index + 1` (1-based)
- `total sheet count`

and writes `<current> of <total>` into `CDetails::m_sSheets`. The same
value is what the `{Sheets}` built-in token resolves to.

### Behavior

- Add a new sheet → all sheets re-render with the updated total.
- Delete a sheet → same.
- Reorder sheets → the per-sheet number follows the new order.
- The value persists on disk (so a saved `.dsn` always has a sensible
  Sheets string), but the in-memory value is recomputed on every paint
  or save, so stale values are never displayed.

### Files changed

- `src/Details.h`, `src/Details.cpp` (new `SetSheetContext`,
  `GetSheetsDisplay`)
- `src/ConCadDoc.cpp` (compute index/total before
  `GetDetails().Display`)
- `src/Io.cpp` (compute index/total before `WriteXML`)
- `src/DetailsPropertyPages.cpp` (read-only field, no longer written
  on Apply)
- `src/ConCad.rc` (label change, `ES_READONLY` on the edit field)

---

## 3. Shared design details + tokens across all sheets

Design-level fields and user tokens are now mirrored across every
sheet in a multi-sheet design.

### What is shared

- Title
- Author
- Revision
- Document Number
- Organisation
- Date
- User tokens (the Variables tab)
- Title-block visibility checkbox
- Title-block SVG template selection

### What is **not** shared (still per-sheet)

- Page size
- Ruler / guides configuration
- Sheets X of Y (auto-computed per sheet)

### How the sync happens

When you click OK on `File → Design Details…`:

- The **Design** tab's OnApply writes the fields to the current sheet
  and then copies them to every other sheet.
- The **Variables** tab's OnApply writes the token map to every sheet
  (only if you actually touched the list — undirty pages don't trigger
  the propagation).

When you **add a new sheet**, the existing copy-on-add logic in
`CConCadMultiDoc` already initializes the new sheet's `CDetails` from
the current sheet's. So tokens and design fields are inherited.

### Files changed

- `src/Details.h`, `src/Details.cpp` (new `CopyDesignFields`)
- `src/DetailsPropertyPages.cpp` (propagation loops in OnApply for
  pages 1 and 3)

---

## 4. Cable tool

A new drawing tool that produces an electrically wire-equivalent line
that renders thicker. Useful for distinguishing cables/harnesses from
internal signal wires in a schematic.

### Where it lives in the UI

- **Keyboard shortcut: Shift+F2** (mirrors F2 for Wire). After
  pressing, click two points to place a cable segment. Right-click or
  Esc to exit the tool.
- **Toolbar button: not added** — the existing `IDR_DRAWING` toolbar
  bitmap is fully populated (15 of 15 slots used). To add a button
  later, open `res/toolbar1.bmp` in Visual Studio's resource editor,
  add a new 16×15 icon, then append `BUTTON IDM_TOOLCABLE` to the
  `IDR_DRAWING` toolbar in the .rc file. The command handler is
  already wired.

### Behavior

- Renders as a 3-pixel solid line (vs. 1 px for wire, 5 px for bus).
  Color is the same as Wire (in the Colours dialog).
- Snaps to component pins exactly like a wire.
- Forms junctions and splits like a wire when crossed.
- Drag/move of attached symbols brings the cable along.
- **Electrically a wire** — the netlist treats cables as part of the
  same net as wires they connect to. Two pins connected by a cable
  end up on one net, identical to connecting them with a wire.
- Serialized as `<CABLE a="..." b="..."/>` (vs. `<WIRE …/>`) so the
  type is preserved on round-trip and can be filtered separately
  later (e.g., for a wiring-table export).

### How to use

1. Press **F3** to activate the Cable tool.
2. Click the first endpoint (snaps to the nearest pin if you're near
   one).
3. Click the second endpoint.
4. Keep clicking to chain cable segments, or right-click/Esc to exit.

### Files changed

- `src/DrawingObject.h` (new `xCable = 143` enum value)
- `src/DrawLine.cpp` (constructor, GetXMLTag, GetName, getMenuID,
  Paint, SaveXML, LoadXML, snap/stick behavior all handle xCable)
- `src/Io.cpp` (factory dispatch on `<CABLE>` tag)
- `src/NetList.cpp` (cables routed through xWire net-tracing,
  junction-crossing, and label-binding logic)
- `src/DragUtils.cpp`, `src/JunctionUtils.cpp`, `src/ConCadDoc.cpp`
  (drag/junction/snap paths include xCable alongside xWire)
- `src/ConCadView.h`, `src/ConCadView.cpp` (new `OnSelectCable`
  handler, message-map entry)
- `src/resource.h` (new `IDM_TOOLCABLE = 32908`)
- `src/ConCad.rc` (Shift+F2 accelerator, status-bar string)

---

## 5. Connector library type + per-instance color

You can now mark a library symbol as a **connector**. Connector
instances on the schematic get an editable color override — click the
instance, pick a color, and just that instance renders in your chosen
color (other instances of the same library symbol are unaffected).

### Marking a library symbol as a connector

1. Open the Library that contains the symbol.
2. Edit the symbol (the symbol editor opens in a separate window).
3. Save/Store the symbol — the "Update Library Symbol" dialog
   (`IDD_UPDATE`) opens.
4. Tick **"This symbol is a connector (click on placed instances to
   change color)"** near the Description field.
5. Click **Store**.

### Recoloring a placed connector instance

1. Place the connector symbol on a schematic as usual.
2. Double-click the placed instance — the symbol-edit dialog opens.
3. The **Color…** button (top right of the dialog) is enabled because
   the library symbol is marked as a connector.
4. Click **Color…** → standard Windows color picker → OK.
5. The instance re-renders in the picked color.

### Behavior

- The Color button is **disabled** for non-connector symbols.
- Each placed instance has its own color — picking a color on one
  instance does not affect others.
- The override is stored on the placed instance, not on the library
  symbol, so the library can stay neutral while individual instances
  can be tinted (e.g., to distinguish power vs. ground vs. signal
  connectors of the same library part).
- Text labels (Ref, Name fields) on the instance are **not** tinted —
  they stay in the standard pin color. (If you want labels tinted too,
  it's a one-line change.)
- Serialized as `use_color="1" color="<integer>"` attributes on the
  placed `<SYMBOL>` tag in the .dsn file, only when an override is
  active.

### Reverting to the default color

There's currently no "remove override" button in the UI. To remove a
per-instance color override, you'd need to either:

- Delete and replace the symbol instance, or
- Edit the .dsn manually and remove the `use_color`/`color`
  attributes from the relevant `<SYMBOL>` tag.

If you want a "Default color" button added to the edit dialog, ask.

### Files changed

- `src/Symbol.h`, `src/Symbol.cpp` (`is_connector` field on
  `CSymbolRecord`, `<CONNECTOR>` XML tag)
- `src/DlgUpdateBox.h`, `src/DlgUpdateBox.cpp` ("Is connector"
  checkbox in `IDD_UPDATE`)
- `src/Object.h` (new fields and accessors on `CDrawMethod`)
- `src/DrawMethod.cpp` (constructor init, SaveXML, LoadXML,
  `IsConnector()`, color override in `Paint`)
- `src/Context.h`, `src/Context.cpp` (new `SetForcedColor`,
  `m_force_color`/`m_forced_color`, hook in `SelectPen`,
  `SelectBrush`, `SetTextColor`)
- `src/EditDlgMethodEdit.h`, `src/EditDlgMethodEdit.cpp` (new
  `OnPickColor` handler, Color button enable/disable logic)
- `src/ConCad.rc` (new "Co&lor…" button in `IDD_METHOD`, new
  "This symbol is a connector…" checkbox in `IDD_UPDATE`)
- `src/resource.h` (new `METHODBOX_COLOR = 40012`,
  `IDC_IS_CONNECTOR = 40011`)

---

## 6. SQLite library open/delete robustness

Fixes to the SQLite library backend (`CLibrarySQLite`, `CppSQLite3U`),
surfaced when bringing up the build on a clean machine with many
configured libraries — including read-only ones under `Program Files`.

- **Startup no longer crashes** on a library that fails to open. The
  catch handler in `CLibrarySQLite::Attach` called `close()`, which can
  itself throw (`SQLITE_BUSY`); that throw escaped the handler and went
  unhandled. It is now guarded.
- **The `IsConnector` migration (§5) is best-effort.** It probes with
  `PRAGMA table_info` and only runs `ALTER TABLE … ADD COLUMN` when the
  column is absent, inside a try/catch. A read-only or locked database
  (e.g. a library under `Program Files`) now loads normally instead of
  failing the whole library — the column read is skipped when the column
  is not present (`getIntField` throws on an unknown column rather than
  returning its default).
- **Deleting a library no longer aborts.** `~CppSQLite3DB` now wraps its
  `close()` in try/catch so a throwing `close()` cannot escape the
  destructor (which would call `std::terminate`/`abort` — the "abort()
  has been called" dialog). This matches the existing
  `~CppSQLite3Query` / `~CppSQLite3Statement` destructors.

### Build note: Visual Studio toolset

The solution targets PlatformToolset **v142** (Win32/x86). This is
required, not incidental: the vendored NuGet native libs
`libjpeg_static` and `libiconv.lib` (`packages/`) ship prebuilt `.lib`
files only for v140/v141/v142, so building with a newer toolset fails to
link (`_jpeg_*` / `_libiconv_*` unresolved externals). Install **C++ MFC
for the v142 build tools (x86 & x64)** in the Visual Studio installer
(an ATL-only install is not enough). Do not let Visual Studio
auto-retarget the project to a newer toolset.

### Files changed

- `src/LibrarySQLite.cpp`
- `src/SQLite/CppSQLite3U.cpp`

---

## 7. SVG title blocks

The title block can be drawn from an **SVG template** instead of the
built-in procedural box. `Edit → Design Details… → Title Block` lists
templates found in:

- `<exe-dir>/templates/title-blocks/` (installer-bundled),
- `<exe-dir>/../templates/title-blocks/` (dev-build fallback),
- `%APPDATA%/ConCAD/templates/title-blocks/` (per-user; files here get a
  ` (user)` suffix in the list).

Pick a template, **Import SVG…** to add a drawing as a template, or
**Use built-in** to revert. `{Token}` references inside the SVG (including
the built-ins and the user variables of §1) are substituted at paint time.

### Import SVG…

Draw the block in Inkscape (or any SVG editor) with `{Token}` texts, then
**Import SVG…** converts it and saves it as a user template
(`%APPDATA%\ConCAD\templates\title-blocks\<file name>.svg`), selected for
the design:

- the editor's data is dropped (`inkscape:` / `sodipodi:` elements and
  attributes, `<metadata>`, ids nothing refers to, `-inkscape-*` and
  default `font-variant`/`font-stretch` style properties, empty `<defs>`);
- a `<text>` whose position is only on its `<tspan>` gets it copied up
  (the renderer positions by the `<text>`);
- the page is cropped to the drawn content (shape bounds incl. stroke, text
  anchors): `viewBox` and `width`/`height` (unit kept) shrink, so the
  block sits flush in the page corner instead of carrying the empty page.

A message then lists the crop size, the `{fields}` found, and warnings for
what is not drawn (Inkscape 0.92 flowed text, embedded images, multi-line
text). The name is the file name; if a bundled template has that name,
`-2`, `-3`, … is appended (a bundled template would win the lookup by
name); an existing user template of that name may be replaced (Yes) or
kept (No → next free name). Layout is not changed — aligning panels etc.
stays a job for the drawing program. Previously the button was **Browse
SVG…**, which embedded the file unchanged and without a template name.
`CTitleBlockTemplateStore::ConvertImportedSvg` / `SaveUserTemplate`.

### On-disk format (hybrid, additive)

```xml
<TITLEBLOCK_SVG name="Simple-A4" enc="base64">PHN2Zy…</TITLEBLOCK_SVG>
```

- `name` — the template stem; re-resolved against the store on load so a
  re-shipped/edited bundled template propagates. Absent in designs that
  used the old Browse SVG… button.
- `enc="base64"` — child data is base64 of the SVG's UTF-8 bytes. Legacy
  files with no `enc` are read as raw and upgraded to base64 on next save.
- If the named template is missing on a machine, the embedded copy is
  used — so designs shared via SharePoint render everywhere.

### Title block for new designs (File → New)

`File → New` (Ctrl+N) first asks which title block the new design should
use: **(Built-in title block)** or any template from the store. The choice
is remembered (`HKCU\Software\ConCAD\ConCAD\1x20\NewTitleBlock`) and
preselected next time; it is also applied silently to the blank design
opened at startup. Cancel aborts the New.

Tick **Don't ask again** to skip the dialog and always use the remembered
choice; turn asking back on with `Options → Settings → Drawing → Ask for a
title block on File > New` (`AskNewTitleBlock`). If the remembered
template is no longer installed, the new design gets the built-in title
block. No file-format change — the choice is stored in the design exactly
as if it had been picked on the Title Block tab.

### Files changed

- `src/SvgTitleBlock.{h,cpp}` (NanoSVG-based renderer + template store),
  `src/nanosvg/nanosvg.h` (vendored)
- `src/Details.{h,cpp}` (`m_sTitleBlockName` / embedded copy /
  `m_sEffectiveSvg`, `ResolveTitleBlock`, `DisplayBox` SVG branch)
- `src/DetailsPropertyPages.*`, `src/ConCad.rc` (the Title Block tab and
  the File → New picker `CPickTitleTemplateDlg` / `IDD_PICK_TITLE_TEMPLATE`)
- `src/ConCad.{h,cpp}` (`OnFileNewDesign`), `src/ConCadMultiDoc.cpp`
  (applies the remembered template in `OnNewDocument`),
  `src/ConCadRegistry.*`, `src/OptionsSheets.*` (re-enable checkbox)

---

## 8. Options → Settings: "Drawing" defaults page

A new **Drawing** tab in `Options → Settings` collects drawing defaults
(stored in the registry, applied to the current document immediately):

- **Wire width** / **Cable width** (px) — applied live to all wires /
  cables.
- **Wire colour** / **Cable colour** — colour pickers. Cable now has its
  own colour (`COLOR_CABLE`) instead of sharing the wire colour; wire
  colour stays in sync with the `Options → Colours` dialog.
- **New note boxes**: default **Background fill** and **Rounded corners**
  for newly created Note objects.
- **Components → Label font…** — face / weight / italic for component
  reference/value labels (height kept at the pin-font scale).

### Files changed

- `src/OptionsSheets.{h,cpp}` (`COptionsDrawing` page),
  `src/OptionsPropertySheet.{h,cpp}` (page registered)
- `src/Option.{h,cpp}` (wire/cable width, note defaults, component-label
  font; registry-backed)
- `src/DrawLine.cpp` (wire/cable width + cable colour),
  `src/DrawNoteText.cpp` (note defaults), `src/DrawMethod.cpp` (label
  font)
- `src/UserColor.{h,cpp}` (`CABLE` colour),
  `src/ConCad.rc` + `src/resource.h` (`IDD_OPTIONS_DRAWING`)

---

## 9. Export as PDF

A new **File → Export as PDF…** command (`ID_FILE_EXPORTPDF`) writes the
whole design to a single PDF, **one page per sheet**.

### How it works

- Renders through the existing `CContext` pipeline onto a device context
  created for the built-in **"Microsoft Print to PDF"** printer driver, so
  the output is true vector graphics (lines and text stay crisp and
  selectable) with no third-party PDF library.
- Each PDF page is set to the **same physical size and orientation as the
  sheet's page setup** (e.g. A3 landscape). The sheet's mm dimensions are
  matched to a standard paper-size code (`DMPAPER_A4`/`A3`/`A2`/`Letter`/…)
  written into the print `DEVMODE` with `dmOrientation`, applied per sheet
  via `ResetDC`, so mixed-size designs export correctly. (The "Microsoft
  Print to PDF" v4 driver ignores *custom* `dmPaperWidth/Length` at print
  time and falls back to Letter, so standard codes are used; non-standard
  pages such as A1/A0 fall back to a best-effort custom size.)
- The drawing is scaled to fit that page (preserving aspect ratio, centred);
  because the page matches the sheet, it fills the sheet with only the
  driver's small unprintable margin around it.
- The output path is passed in `DOCINFO.lpszOutput`, so the driver writes
  straight to the chosen file instead of showing its own Save dialog.

### Requirements / fallback

- The "Microsoft Print to PDF" driver ships with **Windows 10 and later**
  (an optional feature, normally on). If it is missing, the command shows a
  message explaining how to enable it and does nothing else.

### Where it lives in the UI

- **File → Export as PDF…**
- A **PDF button on the main toolbar**, immediately to the right of Save.

### Files changed

- `src/ConCadView.{h,cpp}` (`OnFileExportpdf`, `SetDevModePageSize`,
  menu/toolbar/message-map wiring, `#include <winspool.h>`)
- `src/ConCadDoc.{h,cpp}` (`SavePDFPage` — fit-to-page render of one sheet)
- `src/ConCad.rc` + `src/resource.h` (`ID_FILE_EXPORTPDF`, menu item,
  `IDR_MAINFRAME` toolbar button + tooltip/status string)
- `src/res/Toolbar.bmp` (extended 112→128 px: a PDF tile inserted at
  index 3, after Save)

---

## 10. File → Create version / Edit file (write-protected versions)

Released versions of a design are frozen as separate, write-protected files.

- **File → Create Version…** asks for a version (pre-filled with the current
  Revision; the dialog shows the resulting file name). It sets **Revision**
  to the version and **Date** to today (`YYYY-MM-DD`) on every sheet — this
  is the only place Date is set; it is read-only in Design Details — and
  saves the design as `Name_<version>.con` next to the current file. That
  file becomes the open document, write-protected: the title bar shows
  `[Write protected]`. An existing version file is never overwritten.
- The same dialog requires **Revised by** (remembered from last time; the
  Windows user name the first time) and a **Change description** (may span
  several lines). Each version adds a record — Rev, Issue date, Change
  description, Revised by — to the design's **revision history**, stored in
  every sheet's `<DETAILS>`. It can be corrected afterwards on the
  **Revisions** tab (see below).
- **File → Edit File** (only on a write-protected version) saves a copy as
  `Name-working.con` — the `_<version>` suffix is dropped, e.g.
  `Board_P2.con` → `Board-working.con` (only when the suffix matches the
  design's Revision; otherwise the whole name is kept) — clears the
  protection, and continues with that copy. If the working copy already
  exists you can open it or replace it with a fresh copy.
- Creating the next version from `Name-working.con` saves `Name_1.1.con`
  (the `-working` suffix is dropped from the base name). Working copies
  from older builds, `Name_1.0_working.con`, likewise give `Name_1.1.con`.
  From a file not named `…-working` / `…_working`, the whole file name is
  the base.
- Once the version is saved, the **working copy it was made from is moved
  to the Recycle Bin** (its autosave goes too): the version holds
  everything it had, and File → Edit File makes a fresh one. Only working
  copies (`…-working.con` / `…_working.con`) are removed; creating a
  version from any other file keeps that file. If it cannot be removed
  (e.g. open elsewhere), a message says so; the version is saved anyway.

On a write-protected version only viewing and output work: zoom/pan, Find,
Select All + Copy, print, export (image/PDF), netlist/BOM/SPICE/VHDL, Save
As, Close, and Edit File. Every other command of the drawing view and the
design (tools, edit, undo, delete, paste, sheets, Design Details, Page Setup,
Import, Save, …) is greyed out, and clicks on the drawing do nothing (a
double-click explains how to get a working copy). The version file is never
saved over; in-memory side-effects such as ERC markers are discarded on close.

### Editing the revision history (Design Details → Revisions)

**File → Design Details… → Revisions** lists the revision history (oldest
first: Version, Issue date, Revised by, Change description).

- **Edit…** (or double-click) changes the version name, issue date, revised
  by and change description of one entry. The same rules as Create Version
  apply: a version is required, cannot contain `\ / : * ? " < > | _`, and must
  differ from the other entries; the other fields are required.
- **Delete** removes an entry (after confirmation), e.g. one created by
  mistake.
- If the design's **Revision** / **Date** still show the newest entry, they
  follow it: renaming or re-dating the newest entry updates them, deleting it
  falls back to the entry before (deleting the only entry leaves them as they
  are).
- Changes are applied to every sheet on OK / Apply and save as before; the
  revision table and `{RevN…}` tokens update at once.
- Only the history inside the design changes — a version file already saved
  (`Name_R7.con`) is not renamed or deleted. Like Design Details itself, the
  tab is not available on write-protected versions; use File → Edit File.

### Drawing-Details title block

`templates/title-blocks/Drawing-Details.svg` (bundled, 69 × 51 mm, the
user's design) is a Drawing Details panel filled automatically:

| Panel field | Token |
|---|---|
| Drawing number / title | `{DocNo} — {Title}` |
| Description | `{Description}` — new field on the Design Details → Design tab |
| Company | `{Organisation}` |
| Original author | `{Author}` |
| Revised by | `{RevisedBy}` — reviser of the latest version |
| Current revision / Revision issue date / Sheet | `{Revision}` / `{Date}` / `{Sheets}` |

Revision-history tokens for table row *N*: `{RevN}`, `{RevNDate}`,
`{RevNDesc}`, `{RevNBy}`. A fixed table shows as many rows as the highest *N*
the SVG uses (the newest that many versions, oldest at the top; empty rows
stay blank); a growing table is described below. Multi-line change
descriptions render as multiple lines (SVG text containing a line break is
now drawn line by line). These names are built-ins, so they never appear as
user variables.

### Revision history table (Edit → Revision History)

A revision-history table drawn on the **first sheet**, separate from the
title block:

- **Edit → Revision History** shows or hides it (checked = shown); the
  first time, it is placed at the bottom-left of the first sheet. Select and
  drag it like any other object. Showing/hiding switches to sheet 1 and can
  be undone; it is greyed out on write-protected versions.
- It is drawn from the **linked template `templates/revision.svg`** (layout
  from the user's *Revision history.svg*): column labels once at the top,
  then one value row per version — newest five, oldest at the top. It
  grows upwards from where it is placed. First match wins:
  `%APPDATA%\ConCAD\templates\revision.svg` (per-user),
  `<exe-dir>\templates\revision.svg` (installed),
  `<exe-dir>\..\templates\revision.svg` (dev build). Edit the file and
  open designs pick up the change (it is re-read when its timestamp
  changes). Each design also saves a copy of the template, used on machines
  without the file.

The growth comes from markers in the SVG, so the template can be redesigned
freely. Mark one row element (normally a `<g>` holding the row's lines and
its `{Rev1}` `{Rev1Date}` `{Rev1Desc}` `{Rev1By}` texts) and the elements
that must grow with it:

```xml
<g data-repeat="revisions" data-row-height="4.6" data-max-rows="5">
  <line data-stretch="row" … />                      <!-- column divider -->
  <text data-wrap-width="47.2" …>{Rev1Desc}</text>
  …
</g>
<rect data-stretch="rows" … />
```

**Bold / italic:** SVG text honours `font-weight` (`bold`, `bolder`,
`normal`, `lighter`, or 100–900) and `font-style` (`italic`, `oblique`),
whether given as an attribute, in a `<style>` class rule or inline
`style="…"`; word-wrap measurement uses the same font. (Previously all
template text rendered in normal weight.)

**Word wrap:** a `<text>` with `data-wrap-width="<w>"` (its local units)
is word-wrapped to that width; explicit line breaks always break. In the
revision table the change description wraps at its column (47.2 mm), and
its row grows by one line height (1.2 em) per extra line; the row's lines
marked `data-stretch="row"` (`<line>` `y2`, or a `height`) lengthen with
it, and everything below moves down.

The row is repeated once per history entry (at least once, at most
`data-max-rows`, default 5). Each copy is moved down `data-row-height`
(root viewBox units; the row's ancestors may only translate) and renumbered
to `Rev2`, `Rev3`, …. Elements marked `data-stretch="rows"` and the root
`height`/`viewBox` grow by the added rows. Inkscape keeps these `data-*`
attributes when you edit the file. (`CTitleBlockTemplateStore::
ExpandRevisionRows`; it works in title-block templates too.)

### On-disk format (additive)

```xml
<TinyCADSheets write_protected="1">
  <TinyCAD>  <!-- first sheet -->
    <REVISION_TABLE pos="10,1040" visible="1">PHN2Zy…</REVISION_TABLE>  <!-- base64 template copy -->
  ...
  <DETAILS>
    <DESCRIPTION>New Volvo buses for Bergkvara</DESCRIPTION>
    <REVISION_HISTORY>
      <ENTRY rev="R7" date="2026-06-30" by="Per Bertilsson">Updated connectors</ENTRY>
    </REVISION_HISTORY>
```

Each element is emitted only when in use (protected version / non-empty
description / at least one history entry / table placed). `REVISION_TABLE`
is a new drawing object (`ObjType` `xRevisionHistory = 144`); older builds
skip the unknown tag. `write_protected` is emitted only on write-protected versions. Older ConCAD/TinyCAD builds ignore
the attribute and open the file as editable. The protection guards against
accidental edits; it does not secure the file.

### Files changed

- `src/ConCadMultiDoc.{h,cpp}` (`m_bWriteProtected`, Create version / Edit
  file handlers, `CDlgCreateVersion`, `SetPathName` title suffix,
  `SaveModified`, `write_protected` load/save)
- `src/MultiSheetDoc.h` (`IsWriteProtected`)
- `src/Details.{h,cpp}` (`m_sDescription`, `m_oRevisionHistory`, history /
  `Description` / `RevisedBy` tokens, `IsBuiltInToken`, row count in
  `ResolveTitleBlock`), `src/DetailsPropertyPages.*` (Description field;
  reserved names = `CDetails::IsBuiltInToken`)
- `src/SvgTitleBlock.{h,cpp}` (multi-line text, `ExpandRevisionRows`),
  `src/ConCadRegistry.*` (`LastRevisedBy`),
  `templates/title-blocks/Drawing-Details.svg`, `templates/revision.svg`,
  `installer/ConCAD.nsi`
- `src/DrawRevisionHistory.cpp` (new), `src/Object.h`
  (`CDrawRevisionHistory`), `src/DrawingObject.h` (`xRevisionHistory`),
  `src/Io.cpp` (factory), `src/ConCadView.{h,cpp}` (Edit → Revision
  History), `src/ConCad.vcxproj{,.filters}`
- `src/ConCadView.{h,cpp}` (`OnCmdMsg` command gate, mouse/key gate)
- `src/ConCad.rc`, `src/resource.h` (menu items, status strings,
  `IDD_CREATE_VERSION`)
- `src/DetailsPropertyPages.{h,cpp}` (`CDetailsPropertyPage5` Revisions tab,
  `CEditRevisionDlg`), `src/DetailsPropertySheet.{h,cpp}`, `src/ConCad.rc` +
  `src/resource.h` (`IDD_DETAILS_PAGE5`, `IDD_EDIT_REVISION`, `IDC_REV_*`)

---

## 11. Module library and groups (Object → Create Module)

A **module** is a reusable piece of schematic — wires, placed symbols,
labels, text, … — stored in a library and inserted into a design like a
paste.

- **Module libraries** are separate from symbol libraries: `.CCMod`
  files, listed on their own tab in Library → Libraries (§24). The Store
  Module dialog has a *Library* list to choose which one a new module goes
  into.
- **Create:** select the objects, then **Object → Create Module…** (also on
  the right-click menu of a selection). The
  usual store dialog opens (titled *Store Module*, without the Connector
  box): give the module a name, description and fields, then *Store*. The
  definitions of the symbols the module uses are stored with it, so it can
  be placed in any design. No title-block details or sheet options are
  stored, so placing a module never changes the target sheet.
- **Place:** a module appears in the library panel like a symbol (with a
  preview). Double-click it: its objects follow the mouse; click to drop
  them (right-click cancels), exactly like Edit → Paste. Symbol references
  are kept as stored (re-annotate if needed).
- **A placed module is a group.** Any selection can also be made a group
  with **Object → Create Group** (Ctrl+G, or right-click a selected
  object). Create Group only groups objects on the sheet; Create Module
  stores the selection in the module library. Clicking any object of a group (or touching one with a
  selection box) selects the whole group, shown with a dotted frame; it
  moves, rotates, copies and deletes as one block. Its objects are still
  ordinary sheet objects, so wires, junctions and the netlist treat them
  as usual. The **Object** menu and the right-click menu offer:
  - **Edit Group** (or double-click the group) opens it (dashed orange
    frame): its objects can now be selected and changed one by one, and
    anything drawn, placed or pasted meanwhile joins the group. It closes
    again with **Esc** (in the select tool), a click on an object outside
    it, a double-click outside it, or **Finish Editing Group**.
  - **Ungroup** (Ctrl+Shift+G) dissolves the group for good (undoable);
    the objects become ordinary objects.
  - Creating a group from a selection that contains groups merges them.
  Copy/paste or duplicate of a group gives a new, separate group.
  Ctrl+G used to toggle the grid size; that is now only on its toolbar
  button.
- **Library window:** **Edit** (or double-click) on a module opens it in
  a design window titled *Module: name* — one sheet, no title block. Change
  it like any design (draw, place symbols, add `{Reference}`-style texts).
  **File → Save** (Ctrl+S) opens the Store Module dialog (name, reference,
  description, fields) and stores it back into the library; closing with
  changes asks first. Sheets, hierarchical symbols and Create Version are
  disabled there. *Duplicate*, *Send to library* and *Properties* copy
  the module data unchanged.
- **Library XML export / import** include modules: **Export** writes a
  `<MODULE>` element per module (the same `PPP`/`ORIENTATION`/`DETAILS`
  as a `<SYMBOL>`, then a `<TinyCAD>` document with the objects and the
  symbols, fonts and styles they use); **Import** stores them as modules
  again (SQLite libraries only — others report them as skipped). *Export
  symbol* on a single module works too. Both report how many symbols and
  modules were exported/imported, and a file that cannot be created is
  reported. Older builds ignore `<MODULE>` on import.
  (`ConCadMultiModuleDoc.{h,cpp}` is the module window and also reads and
  writes the module data for the export/import.)
- Replace Symbol refuses a module.

**Storage:** a module is a normal library record whose `[Type]` column is
`1` (symbols are `0`; the column already existed and was always 0). Its
`[Symbol].[Data]` is a `<TinyCAD>` XML document with the selected objects
plus the FONT/STYLE/FILL/IMAGE/SYMBOLDEF resources they use. Older
ConCAD/TinyCAD builds only read `[Type]=0`, so they ignore modules.

**Grouping on the sheet:** each object carries a module group id
(`CDrawingObject::m_group`, 0 = none). It is saved as an empty
`<GROUP id="n"/>` element written just before each grouped object;
older builds skip the unknown tag and load the objects as ordinary ones.
The id only has to be unique within the sheet (pasted modules get fresh
ids).

Also fixed: `CLibrarySQLite::GetMethodArchive` now reports database errors
instead of letting the exception escape.

### Files changed

- `src/Symbol.{h,cpp}` (`CSymbolRecord::is_module`), `src/LibraryStore.h`
  (`StoreModule`), `src/LibrarySQLite.{h,cpp}` (`StoreData` shared by
  symbols and modules, `[Type]` read/write, `GetMethodArchive` try/catch)
- `src/Io.cpp`, `src/ConCadDoc.h` (`SaveModuleXML`)
- `src/ConCadView.{h,cpp}`, `src/Menu.cpp` (Create Module, `PlaceModule`)
- `src/DlgUpdateBox.{h,cpp}` (module mode), `src/LibraryDoc.cpp`,
  `src/LibraryStore.cpp`, `src/DrawMethod.cpp` (module guards)
- `src/OptionsSheets.{h,cpp}`, `src/ConCadRegistry.*` (`ModuleLibrary`),
  `src/ConCad.rc`, `src/resource.h`
- Grouping: `src/DrawingObject.{h,cpp}` (`m_group`), `src/ConCadDoc.{h,cpp}`
  (group selection, open/close, ungroup, frames, `Import(stream, group)`),
  `src/Io.cpp` (`<GROUP>`), `src/Item.cpp` (click/box selection, context
  menu, double-click), `src/Paint.cpp`, `src/ConCadView.{h,cpp}`
  (Create Group/Edit/Ungroup/Finish, Esc), `src/DrawingObject.cpp`
  (`operator==` compares the group, so Undo of a group change works),
  `src/ConCad.rc` (Object menu, Ctrl+G / Ctrl+Shift+G)
- `src/Object.h` / `src/DrawHierarchicalSymbol.cpp`: the hand-written
  `operator=` of `CDrawLine` and `CDrawHierarchicalSymbol` now copy
  `m_group` (without it wires dropped out of their group on Undo, on a
  move that split a wire, etc.)
- Double click: the view's window class has no `CS_DBLCLKS`, so
  `CDrawEditItem::LButtonDown` detects double clicks itself (system
  double-click time and distance) — the drawing tools are unaffected.
- New default shortcuts reaching existing users: see §13.

### Module parameters (Tool Options)

(Reference removed from modules later, see §27.)
A placed module has parameters like a component: **Name**, **Reference**
and the fields given in the Store Module dialog (e.g. *Package*). Clicking
the module shows them in **Tool Options** (*Module Tool Options*): click a
value to change it, **Add** / **Delete** the module's own fields (Name and
Reference stay). A text or note **inside the module** shows a value by
its name in braces — `{Reference}`, `{Name}`, `{Package}` — and updates as
soon as the value changes. Names are case-insensitive; a `{token}` that is
not a module parameter is still a design variable (§1). Module
parameters do not appear as design variables in Design Details.

- Placing a module from the library fills the parameters from the
  library record (its name, reference and fields).
- Create Module on a placed module pre-fills the Store Module dialog with
  its current parameters; the texts keep their `{tokens}`.
- Undo: all changes made in the panel while the module stays selected are
  one undo step.
- **Ungroup** or **Create Group** on a module writes the current values
  into its texts (the `{tokens}` are replaced) and drops the parameters.
- Copy/paste and duplicate copy the parameters with the module.

**Storage:** a `<MODULEINFO>` element in the module's group (after its
`<GROUP id>` tag) with one `<FIELD name="..." value="..."/>` per
parameter. It is a new drawing object, `CDrawModuleInfo` (`ObjType`
`xModuleInfo = 145`): never drawn, not clickable, a "construction" object
(so it is not printed and not stored in library modules). Older builds
skip the tag: the texts then show the raw `{tokens}`.

Files: `src/DrawModuleInfo.{h,cpp}`, `src/EditDlgModuleEdit.{h,cpp}`
(new), `src/EditToolBar.{h,cpp}`, `src/Item.cpp`
(`UpdateModulePanel`), `src/ConCadDoc.{h,cpp}` (`GetModuleInfo`,
`ResolveText`, baking on Ungroup), `src/DrawText.cpp`,
`src/DrawNoteText.cpp`, `src/DetailsPropertyPages.cpp`, `src/Io.cpp`,
`src/ConCadView.cpp`, `src/ConCad.rc` (`IDD_MODULE_EDIT`).

---

## 12. Object colours (Object → Colour)

Components, wires, cables, buses, lines, polygons and rectangles/ellipses
can be given their own colour: select them (one or many), then
**Object → Colour** or right-click → **Colour**:

- **Consat** (blue) and **Factory** (red). The two shades are set under
  Options → Settings → Drawing → *Object colours*; the default is pure
  blue / red. The chosen RGB value is stored in the object, so changing
  the setting later affects only objects coloured afterwards.
- **Custom…** — any colour (colour dialog).
- **Default Colour** — back to the normal colours.

Undoable. Polygons and rectangles change their outline only; fills keep
their colour. Components are tinted completely (as the old connector
colour did). Any component can now be coloured — also from its
properties panel; the library *Connector* flag is no longer needed for
this (it is still stored). Hierarchical-design symbols cannot be
coloured.

**Storage:** the `use_color="1" color="<COLORREF>"` attributes that
`<SYMBOL>` already had (§5) are now also written on `<WIRE>`, `<CABLE>`,
`<BUS>`, `<LINE>`, `<POLYGON>`, `<RECTANGLE>`/`<ELLIPSE>` — only when set.
Older builds ignore them and show the normal colour.

**Code:** `CDrawingObject::m_use_color` / `m_color` (replaces
`CDrawMethod::m_use_connector_color` / `m_connector_color`),
`CanColor()`, `SaveColorXML` / `LoadColorXML`; `CForcedColorScope` and a
fills-too flag on `CContext::SetForcedColor`; `CConCadDoc::SetSelectionColor`;
Consat/Factory shades in `CConCadRegistry` (`ConsatColor`, `FactoryColor`).

---

## 13. Keyboard shortcuts (Options → Keyboard Shortcuts…)

- **Ctrl+F is Flip** now. Find has no shortcut (Edit → Find…).
- **Options → Keyboard Shortcuts…** lists every command — the menus
  (in menu order), the toolbar buttons (drawing tools etc.) and anything
  else that has a shortcut — with its shortcuts. Select a command, click
  in *New shortcut*, press the keys, **Assign**. A key already in use asks
  before it is moved. **Remove** deletes the command's shortcuts, **Reset
  All** goes back to the defaults in `ConCad.rc`. OK applies and saves.
- The menus (including right-click menus) show the current shortcuts,
  not the text written in the menu resources (`CMainFrame::OnInitMenuPopup`).

**Storage:** MFC's keyboard manager keeps the table under
`HKCU\Software\ConCAD\ConCAD\Workspace\Keyboard-0` and restores it at
start-up — so a newer build's new default shortcuts would never appear.
`ApplyNewDefaultShortcuts` (`src/ConCad.cpp`) therefore applies each new
default once (profile value `Keyboard\Version`), replacing whatever used
that key and keeping the user's other shortcuts. **When you change the
accelerator table in `ConCad.rc`, add the change to that list and raise
`latest`.** (The previous build deleted the saved table once instead.)

Files: `src/ShortcutsDlg.{h,cpp}` (new), `src/MainFrm.{h,cpp}`,
`src/ConCad.cpp`, `src/ConCad.rc`, `src/resource.h`.

---

## 14. SPICE prologue/epilogue priorities removed

The `$$SPICE_PROLOG_PRIORITY` / `$$SPICE_EPILOG_PRIORITY` fields are gone:
the Store Symbol dialog no longer has the two priority boxes and no longer
writes these fields into every symbol. The SPICE netlist writes
prologues and epilogues in drawing order, each once; those of symbols
without a SPICE model (the RUN node) come first / last, which is what the
priority 0 was used for. Empty prologues no longer add blank lines.
Existing symbols keep the old fields until they are stored again (the
dialog drops them); they are ignored. Files: `src/Net.h`,
`src/NetList.cpp`, `src/DlgUpdateBox.{h,cpp}`, `src/ConCad.rc`,
`src/resource.h`, `manual/ConCAD.html`.

---

## 15. Autosave and crash recovery

The TinyCAD autosave (Options → Settings → Backup, every N minutes,
default 10) is extended:

- It writes only designs with **unsaved changes**, and never a
  write-protected version.
- A saved design backs up to `<name>.con.autosave` next to it, as before.
  An **untitled** design now backs up too, to
  `%APPDATA%\ConCAD\Recovery\Untitled-<pid>-<n>.con`.
- The backup is **deleted** after a Save (not Save a Copy As) and when the
  design is closed, so one is only left behind by a crash.
- **Opening** a design whose `.autosave` is newer than the file asks
  whether to open the autosaved changes (the design is then marked
  changed — Save to keep them) or the file as last saved (the autosave is
  deleted). An older `.autosave` is deleted silently.
- **At start-up**, recovery files of untitled designs whose ConCAD is no
  longer running are offered: Yes opens each as an untitled *Recovered N*
  design; No deletes them. The process id in the name keeps a second
  running ConCAD from offering another one's live files.

Files: `src/ConCadMultiDoc.{h,cpp}`, `src/ConCad.cpp`.

---

## 16. Copy/cut of a selected text; Design Details toolbar button

- Selecting a text, label, pin etc. puts the keyboard focus in its text
  field in Tool Options, so Ctrl+C / Ctrl+X used to copy/cut the field's
  text. The Tool Options dialogs now pass the Copy and Cut shortcuts
  (whatever keys they are assigned to in Options → Keyboard Shortcuts) to
  the drawing, so they copy/cut the selected objects. Paste goes to the
  drawing too when the clipboard holds ConCAD objects; plain text is still
  pasted into the field. To copy part of a field's text, use the field's
  right-click menu.
- **Delete** likewise deletes the selected text, label, pin or power
  symbol while its name field still has all its text selected (as right
  after clicking the object). Once you click into the field to place the
  caret, Delete edits the text again; Backspace always edits the text.
  Fields in the component/module parameter lists are not affected.
- A **Design Details** button on the main toolbar, after Print.
- New bundled title block `templates/title-blocks/Design-Details.svg`:
  like Drawing-Details plus a Customer row, titled
  `{Project_prefix}_{Project_number} — {Title}` (design variables).
  Later extended (143 × 59 mm): a VEHICLE DETAILS panel to the left of the
  DESIGN DETAILS panel, on the same row grid and bottom-aligned —
  Manufacturer `{Vehicle_Manufacturer}`, Model `{Vehicle_Model}`, Quantity
  `{QTY}`, Length `{Vehicle_Length}`, Number of doors `{No_of_Doors}` (all
  design variables). Value text is 10 pt in both panels. The old
  Drawing-Details.svg template was removed.

Files: `src/EditDlg.cpp`, `src/Diag.h` (`CEditDlg::PreTranslateMessage`),
`src/ConCad.rc` (`IDR_MAINFRAME` toolbar), `src/res/Toolbar.bmp`
(extended 128→144 px: Design Details tile appended),
`templates/title-blocks/Design-Details.svg`, `installer/ConCAD.nsi`.

---

## 17. One version number: 0.<release>.<git commit count>

The About box, the splash, the `.exe` file properties and the installer
now all show the same version, `0.<release>.<number of commits>` (e.g.
0.1.715) and the release type, "Test Release" or "Production Release".
The release number and type are set by hand at the top of
`src/gitbranch.bat` (`RELEASE`, `RELEASE_TYPE`), which writes them with
`CONCAD_BUILD` and `CONCAD_VERSION_STR` into
`src/BuildId.h` before every build; the version resource moved from
`ConCad.rc` to `res/ConCad.rc2` (so the resource editor cannot rewrite
it) and reads them from there; `installer/ConCAD.nsi` reads
`CONCAD_VERSION_STR` from the same file (`!searchparse`), so build ConCAD
(Release) before running NSIS. The installer is named
`ConCAD_0.<release>.<n>_<Test|Production>_Release.exe`. The number only changes when a
commit is made; uncommitted builds repeat the last number.

Also fixed: the Variables list on the Design tab missed a token that
followed an unclosed `{Name` (e.g. `{Vehicle_Length` on one line and
`{No_of_Doors}` on the next — the scan read them as one invalid name).
Now the scan restarts at the next brace. (`src/DetailsPropertyPages.cpp`)

## 18. New Store Module dialog

Storing a module (Object → Create Module, Save in a module window,
Properties in the library window) uses its own, simpler dialog
(`IDD_STORE_MODULE`, laid out from the user's *Store-Module-dialog-updated.svg*)
instead of the Store Symbol dialog: no parts-per-package, orientation,
names list or SPICE tab.

- **Name** field, and a parameter list whose first rows are fixed:
  **Reference**, **Partnumber**, **Type** (Reference removed in §27; new modules start with them
  empty); Add / Delete for the module's own parameters.
- The library record gets **name = Type** and **description = Name**, so
  the library panel shows **`<Type> - <Name>`** (the panel always shows
  "name - description"; without a Type: just the Name). The line at the
  top of the dialog shows that text as you type; the module window title
  is *Module: <Type> - <Name>*. A name is required.
- Name, Partnumber and Type are also stored as fields of the record;
  placing the module uses them for `{Name}`, `{Partnumber}`, `{Type}`.
  Modules stored before have no such fields: their library name is read
  as the Type and their description as the Name (the convention already
  used, e.g. `Harness` / `CVC01 Audio harness`).
- Fields that older modules got from the symbol dialog — `$$SPICE_…` and
  the automatic `Package` = "package name for PCB layout" — are not shown
  and are dropped when the module is stored again (a Package with a real
  value is kept). The panel no longer shows a trailing " - " for items
  without a description.
- Partnumber and Type are standard module parameters: Module Tool
  Options lists them after Reference (added empty to modules that lack
  them) and, like Name and Reference, they cannot be renamed or deleted.
  Texts in the module can show `{Partnumber}` and `{Type}`.
- Duplicate in the library window gives `<Type> - Copy of <Name>`.

Files: `src/DlgUpdateBox.{h,cpp}` (module mode), `src/ConCad.rc` /
`src/resource.h` (`IDD_STORE_MODULE`, `IDC_MODULE_LIBNAME`,
`IDC_LIBFILE_LABEL`), `src/DrawModuleInfo.{h,cpp}` (`IsStandardField`,
`EnsureStandardFields`), `src/EditDlgModuleEdit.cpp`, `src/ConCadView.cpp`
(`PlaceModule`), `src/LibraryDoc.cpp`.

## 19. PCB, design-rule, SPICE and VHDL features removed

ConCAD is used for wiring/system schematics, not PCB design or
simulation, so these TinyCAD features are gone:

- **Special → Check Design Rules** (the ERC dialog and its checks). The
  *Design Markers* window that listed the errors is now only used by
  **Edit → Find…** and is titled *Find Results* (Close only — no
  Re-check / Generate buttons).
- **SPICE:** the SPICE netlist, the `/s` (`--gen_spice_netlist`) command
  line option and the **SPICE tab** of the Store Symbol dialog (now a
  plain *Attributes* frame). SPICE data already in library symbols is
  not shown but kept unchanged when a symbol is stored again.
- **PCB netlist formats** PADS-PCB, PADS-PCB-with-value, Eagle SCR,
  Protel and gEDA PCB.
- **VHDL** netlist and VHDL design check.
- The **Package** field ("package name for PCB layout") is no longer
  added automatically to symbols in the Store Symbol dialog (existing
  Package fields stay).

Kept: **Special → Generate Symbol References…**, **Special → Create
Parts List…**, and the netlist — now on the menu as **Special → Create
Netlist…** (before, it was only reachable from the design-rule window),
in the **TinyCAD** (text: components, then each net with its ref/pins)
and **XML** formats, with *Prefix symbol references with sheet number*.
The format choice is a new registry value `NetlistFormat` (0 TinyCAD, 1
XML). Pin electrical types (input/output/power…) stay in the pin editor
but are no longer checked. No file-format change. §14 (SPICE
priorities) is obsolete.

Files: `src/Net.cpp` (only `OnSpecialNet` left), `src/NetList.cpp`,
`src/Net.h`, `src/DlgPCBExport.cpp`, `src/DlgERCListBox.cpp`, `src/Diag.h`,
`src/ConCadView.{h,cpp}`, `src/ConCad.{h,cpp}` (command line),
`src/DlgUpdateBox.{h,cpp}`, `src/ConCad.rc`, `manual/ConCAD.html` (pages
*Exporting to PCB programs*, *Using SPICE*, *Using VHDL*, the Package
attribute, Check Design Rules and FAQ 1 removed; Special → Create Netlist
rewritten; stray PCB/SPICE/ERC sentences reworded).

## 20. Bundled libraries, splash in the icon colours, About credits

- **Libraries in the installer:** `Libraries\*.TCLib` (e.g.
  `modules.TCLib`, `sample_library.TCLib`) are installed to
  `<install dir>\library\`; all title blocks
  (`templates\title-blocks\*.svg`) and `templates\revision.svg` as
  before. On the first start after an install ConCAD copies the
  libraries to `Documents\ConCAD\library\` (never over an existing
  file — the user's edits are kept) and **attaches** each newly copied
  one, unless a library with the same file name is attached already;
  `modules` becomes the module library if none is set
  (`CConCadRegistry::AddBundledLibrary`).
- **No TinyCAD settings import:** ConCAD no longer copies
  `HKCU\Software\TinyCAD\TinyCAD` into its own registry key on first
  start, so a fresh install does not inherit TinyCAD's library list,
  recent files or preferences.
- **No TinyCAD web links:** Help → Support Forum and Help → Tutorials and
  Documentation (both on tinycad.net) and the installer's "Users Group"
  Start-menu shortcut were removed; Help → User Manual opens the bundled
  `ConCAD.html`.
- **Splash** is now a picture: `src/res/splash.svg` (the user's design,
  in the icon's colours) exported to `src/res/splash.png`, built in as the
  `IDB_SPLASH` PNG resource; the window takes the picture's size. Only the
  version ("Version 0.1.n  (Test Release)") is drawn on top by
  `src/Startup.cpp`, at the place of the SVG's hidden *Version* layer
  (x 207, baseline 139, Segoe UI 18 px, `#EEEEEE`). The old TinyCAD
  `STARTUP.BMP` is removed. The splash is centred on the monitor of the
  main window's saved position (the primary monitor on a first start), so
  it appears on the same screen as ConCAD. To change the splash: edit `splash.svg` in
  Inkscape, File → Export → PNG, Page, 96 dpi, to `src/res/splash.png`
  (Version layer hidden), rebuild.
- **Help → About:** "Development Team for Current Release" and its names
  removed; "Developer for Current Release: Per Bertilsson" added; the
  open-source list moved up and the dialog made shorter.

Files: `installer/ConCAD.nsi`, `src/ConCadRegistry.{h,cpp}`,
`src/Startup.cpp`, `src/ConCad.rc`.

## 21. Log file, crash reports and Help → Report a Bug

- **Log file:** `%LOCALAPPDATA%\ConCAD\Logs\ConCAD-<date>.log`, one per
  day, kept 14 days (UTF-8, each line flushed so a crash loses nothing).
  It records the start (version, build, Windows version, screens and DPI,
  libraries, module library), every command from a menu, toolbar or
  shortcut by name (`Command: Object > Create Module`), files opened,
  saved, autosaved and closed, every message box shown (and the answer),
  and MFC exceptions. (`src/Log.{h,cpp}`; commands are logged in
  `CMainFrame::OnCommand`, message boxes in `CConCadApp::DoMessageBox`.)
- **Crashes:** an unhandled exception, invalid CRT parameter, pure
  virtual call, abort or `std::terminate` writes `CRASH: exception … at
  <module> + <offset>` to the log and a crash dump `crash-<time>.dmp`
  next to it. Each ConCAD keeps a `session-<pid>.running` marker while it
  runs; if one is left from a process that is gone, the next start says
  ConCAD did not close normally and offers a bug report.
- **Help → Report a Bug…** (all menus): describe what happened; tick the
  logs (last 3 days), the newest crash dump (last 7 days) and the open
  design (a copy with unsaved changes; on by default). ConCAD packs them
  with a `report.txt` (description, version, user, computer) into
  `Logs\BugReport-<time>.zip` and opens an email to
  per.bertilsson@consat.se with the zip attached in the mail program
  (Simple MAPI — classic Outlook). If there is none, the zip is copied to
  the Desktop and a plain email (mailto) opens, asking to attach it. The
  address can be changed in `HKCU\Software\ConCAD\ConCAD\BugReport`,
  value `Address`.
- **Reading crash dumps:** the Release build now writes debug symbols
  (`Release\ConCAD.pdb`), and every NSIS build keeps a copy as
  `installer\symbols\ConCAD_<version>.pdb` (not in git). Open the `.dmp`
  in Visual Studio with that `.pdb` (and the source of that version's
  tag) to see where it crashed.

Files: `src/Log.{h,cpp}`, `src/BugReport.{h,cpp}` (new), `src/ConCad.{h,cpp}`,
`src/MainFrm.{h,cpp}`, `src/ConCadMultiDoc.{h,cpp}` (`SaveCopyTo`, log
lines), `src/ConCad.rc`, `src/resource.h`, `src/ConCad.vcxproj{,.filters}`,
`installer/ConCAD.nsi`, `.gitignore`.

---

## 22. SVG pictures (Edit → Insert picture…)

- **Edit → Insert picture…** also accepts `.svg` files (in *Image files*
  and its own *Scalable vector graphic* filter).
- The SVG file is embedded in the design like a PNG/JPEG: an `<IMAGE
  type='SVG'>` resource holding the file's bytes uuencoded, referenced by
  the usual `<METAFILE>` object. The original file is not needed later.
- It is drawn as vectors with the SVG title-block renderer (§7), so it
  stays sharp at any zoom and in print/PDF, and `{tokens}` in its
  `<text>` resolve against the sheet's Design Details.
- Inserted at its natural size (96 dpi pixels as drawing units, capped at
  500 like other pictures); resize it with its handles. The aspect ratio
  is kept (letterboxed in the frame).
- Limits: rotating/flipping the picture only changes its frame, the
  content stays upright; gradients, patterns and embedded bitmaps inside
  the SVG are not drawn (solid fills and strokes only). A file that is
  not valid SVG is refused with a message.
- Older builds open such a design but show the picture as invalid.

Files: `src/ImageSvg.{h,cpp}` (new), `src/DrawMetafile.cpp`,
`src/ListOfMetaFiles.cpp`, `src/ConCadView.cpp`,
`src/ConCad.vcxproj{,.filters}`.

---

## 23. Library import reports broken symbols/modules

- **File → Import symbols** used to skip a hand-edited symbol or module
  with mismatched XML tags silently ("Imported 0 module(s)"). The message
  now lists what was not imported and why, e.g.
  `Module "Vehicle computer - CVC01 LTE": line 213: <TinyCAD> is closed
  by </SYMBOLDEF>`. At a mismatched tag the import stops (nothing after
  it can be trusted); a module with no `<DETAILS>` or no drawing objects
  is listed and the import continues.
- `CXMLReader` now records the first closing tag that does not match its
  opening tag (`GetError()`); its old check compared the tag with itself
  and never fired. Parsing is unchanged, so opening designs behaves as
  before.
- `tools/mod2sym.py <module.xml> <symbol.xml>` turns a one-module library
  XML export into a symbol export (the module's embedded symbol), to edit
  the symbol in the library.

Files: `src/XMLReader.{h,cpp}`, `src/LibraryStore.cpp`,
`tools/mod2sym.py` (new).

## 24. Module libraries are separate files (.CCMod)

A module library is not a valid TinyCAD library, so it no longer uses
the `.TCLib` extension.

- **Two kinds of library.** Symbol libraries keep `.TCLib` (and the old
  `.mdb` / `.idx`) and hold symbols only. Module libraries are
  `.CCMod` and hold modules only. The file format is the same SQLite
  database; only the extension differs, so TinyCAD never opens a module
  library.
- **Library → Libraries** has two tabs, *Symbol libraries* and *Module
  libraries*. Add, Remove, New, Edit and Cleanup act on the open tab;
  New on the Module libraries tab creates a `.CCMod`. Add decides by the
  file extension and switches to the matching tab. Upgrade is only on
  the Symbol libraries tab.
- **Store Module** (Object → Create Module) has a *Library* list of the
  attached module libraries, replacing the *Library File* line. The one
  chosen last is preselected (else the first one). When a module is
  stored again (Save in a module window, Properties in the library
  window) the list only shows its own library. Without any module
  library, Create Module says to create or add one.
- **Options → Settings → Drawing → Module library is removed** (the
  dialog remembers the last choice instead; it is still the registry
  value `ModuleLibrary`).
- **Kept apart:** storing a symbol in a module library and a module in a
  symbol library are refused with a message; Copy to in the library
  window lists only libraries of the same kind; Import into a module
  library skips symbols and into a symbol library skips modules, and
  says how many were skipped.
- **Registry:** symbol libraries stay in `Libraries` (as TinyCAD); module
  libraries are in the new `ModuleLibraries` value.
- **Migration on start:** an attached `.TCLib` with modules and no
  symbols is renamed to `.CCMod` and moved to the Module libraries tab
  (logged; if the rename fails it stays a symbol library and its modules
  can still be placed). A `Libraries` entry whose `.TCLib` is gone but
  whose `.CCMod` exists is also loaded as a module library. A bundled
  `X.CCMod` is not copied to `Documents\ConCAD\library` when an
  `X.TCLib` is still there, so a user's own module library is migrated
  rather than replaced. A `.TCLib` holding both symbols and
  modules (none are known) is left as it is.
- **Repo / installer:** `Libraries/modules.TCLib` is now
  `Libraries/modules.CCMod` (with updated modules); the installer bundles
  `*.TCLib` and `*.CCMod`. A bundled `.CCMod` becomes the preselected
  module library when none is set. A user who already has `modules`
  keeps their own copy (renamed to `.CCMod`); the updated bundled one
  only reaches new users.

Files: `src/LibraryStore.{h,cpp}` (`m_modules`, import),
`src/LibrarySQLite.{h,cpp}` (`GetFileName`, `CountRecords`, store
guards), `src/LibraryCollection.{h,cpp}`, `src/ConCad.cpp`
(`ReadRegistry`), `src/ConCadRegistry.{h,cpp}`,
`src/DlgLibraryBox.{h,cpp}`, `src/DlgUpdateBox.{h,cpp}`,
`src/ConCadView.cpp`, `src/LibraryDoc.cpp`, `src/LibraryView.cpp`,
`src/OptionsSheets.{h,cpp}`, `src/ConCad.rc`, `src/resource.h`
(`IDC_LIBRARY_TABS`, `IDC_MODULE_LIBRARY`), `installer/ConCAD.nsi`,
`Libraries/modules.CCMod`.

## 25. Uninstall can remove the user's data

The uninstaller removes the program files, shortcuts, the `.con`
association and its registry entries, but keeps what ConCAD created for
the user. It now asks at the end (default **No**; a silent uninstall
keeps everything): *Also remove your ConCAD libraries and settings?*
Yes deletes, for the user running the uninstaller:

- `Documents\ConCAD\library` and `\examples` (the `Documents\ConCAD`
  folder itself only if it is then empty — designs saved there stay)
- `%APPDATA%\ConCAD` (autosave recovery, own title-block templates)
- `%LOCALAPPDATA%\ConCAD` (logs, crash dumps)
- `HKCU\Software\ConCAD` (settings, library lists, shortcuts)

Still kept: the VC++ runtime (shared with other programs, has its own
uninstaller), bug-report zips saved on the Desktop, and the data of
other Windows users after an "all users" install.

Files: `installer/ConCAD.nsi`.

---

## 26. Library Organizer (stand-alone tool)

`tools/LibraryOrganizer` is a small separate program for tidying the
libraries without opening ConCAD. Build it with `build.bat` in that folder.
It uses the C# compiler and SQLite that come with Windows 10/11, so no
Visual Studio is needed.

- Two libraries side by side (ConCAD's library lists - the files in
  `Documents\ConCAD\library` only while ConCAD has no list yet, see �76;
  *Open...* for others, *New...* creates an
  empty `.TCLib` or `.CCMod` and can add it to ConCAD's list).
- **Move / Copy** the selected symbols or modules with the buttons in the
  middle, or drag them (Ctrl+drag copies). Modules only go into `.CCMod`,
  symbols only into `.TCLib`. **Delete** (or the Delete key) removes them.
- **Properties** of the selected item: symbols — Name, Reference,
  Description, Connector and the fields with their visibility; modules —
  Name, Type and the fields (Partnumber, ...), stored the same way as
  ConCAD's module dialog (library name "Type - Name", no Reference, new
  fields "Never shown" — see §27). The drawings
  are copied byte for byte and never changed.
- The first change to a library in a session keeps the old file as
  `<library>.TCLib.bak` / `.CCMod.bak`.
- A yellow bar warns while ConCAD is running: ConCAD reads libraries at
  start-up, so close it first and restart it afterwards.

Files: `tools/LibraryOrganizer/LibraryOrganizer.cs`, `build.bat`.

---

## 27. Modules have no Reference; new fields "Never Show"

Modules are not numbered like components, so the Reference is gone:

- **Store Module dialog:** a plain two-column table, **Parameter** and
  **Value**, without the Display Method column. The fixed rows are
  **Partnumber** and **Type**; *Add* adds a row and starts editing its
  name. **Tab / Shift+Tab** move cell by cell like a table (the fixed
  names are skipped); Tab from the Name box starts in the first value,
  past the last cell the focus goes on to *Add*. Esc in a cell undoes its
  typing (a second Esc closes the dialog). All module fields are stored
  as **Never Show** — they are never drawn as symbol fields; texts in the
  module show them through `{tokens}`. The module's library record is
  stored with an empty Reference.
- **Module Tool Options:** Name, Partnumber, Type and the module's own
  fields; no Reference. `{Reference}` in a module text is no longer a
  module parameter. In designs saved before, an empty Reference is
  dropped on load; one with a value is kept as an ordinary field (it can
  be deleted), so its texts still show it. Create Module from a placed
  module stores its fields as Never Show.
- **Library Organizer:** no Reference box or column for modules; saving
  a module clears its Reference, and new fields (and Partnumber/Type if
  missing) are stored as "Never shown".

- **Symbols too:** a field added with *Add* in the Store Symbol dialog,
  or in a new row of the Library Organizer's field list, starts as
  *Never Show*. Symbols keep their Reference, and existing fields keep
  their setting. (Fields added to a placed symbol in Tool Options are
  unchanged: Never Show would hide them from that list.)

Files: `src/DlgUpdateBox.{h,cpp}`,
`src/DrawModuleInfo.{h,cpp}`, `src/ConCadView.cpp`,
`src/EditDlgModuleEdit.cpp`, `tools/LibraryOrganizer/LibraryOrganizer.cs`.

---

## 28. Ctrl+M Create Module; Copy/Cut/Delete Text; shortcut search

- **Ctrl+M** = Object → Create Module.
- **Edit → Copy Text (Ctrl+Shift+C), Cut Text (Ctrl+Shift+X), Delete
  Text (Ctrl+Shift+Del)** — the text-level counterparts of Ctrl+C/X/Del,
  which act on whole objects (§16):
  - In the text field of Tool Options (text, label, note, bus name, pin
    name, power name) they act on the selected part of the text, or on
    all of it when nothing is selected — like the field's own Ctrl+C/X/Del
    did before §16.
  - Otherwise Copy Text copies the text of all selected texts, bus names,
    labels and notes as plain text, one per line; Cut / Delete Text work
    on the one selected text object (its Tool Options field).
- **Options → Keyboard Shortcuts…** has a **Search** box (focused when the
  dialog opens): the list shows only commands whose name or shortcut
  contains the typed text (e.g. `module`, `ctrl+m`); a single match is
  selected. Enter in the box moves to the list instead of closing.
- New default shortcuts reach existing users through
  `ApplyNewDefaultShortcuts` (version 3).

Files: `src/ConCad.rc`, `src/resource.h`, `src/ConCad.cpp`,
`src/ConCadView.{h,cpp}`, `src/ConCadDoc.{h,cpp}` (`GetSelectedText`),
`src/DrawingObject.h`, `src/Object.h` (`GetText`), `src/EditDlg.cpp`,
`src/ShortcutsDlg.{h,cpp}`.

---

## 29. Library Setup → Organize

**Library → Libraries…** has an **Organize** button under *Edit*. It
closes the dialog and starts the Library Organizer (§26), installed next to
`ConCAD.exe` (in a build tree ConCAD falls back to
`tools\LibraryOrganizer\LibraryOrganizer.exe`).

- ConCAD first saves its library list to the registry (the organizer reads
  it there), then waits with its window disabled until the organizer is
  closed, and then reads all libraries and the library list again and
  rebuilds the symbol panel — moved, copied, deleted or edited symbols
  and modules, and new libraries the organizer added to ConCAD's list,
  show up without a restart.
- Not while a library window or a symbol/module editor is open (they hold
  the libraries that would be re-read): a message asks to close them.
- Started this way (argument `/concad`) the organizer does not count the
  waiting ConCAD as running: no yellow warning bar, and *New...* offers to
  add the new library to ConCAD's list. Another ConCAD still counts.
- The installer builds the organizer (`build.bat`) and installs
  `LibraryOrganizer.exe` next to `ConCAD.exe`; the uninstaller removes it.
- Fix: the symbol panel's *(recent)* list kept pointers to symbols of
  libraries that were removed (Library Setup → Remove) and dereferenced
  them on the next rebuild; it now checks the pointer against the attached
  libraries first (`CLibraryCollection::ContainsRecord`).

Files: `src/DlgLibraryBox.{h,cpp}`, `src/ConCad.{h,cpp}` (`LoadLibraries`,
`OrganizeLibraries`), `src/LibraryCollection.{h,cpp}`,
`src/DlgGetFindBox.cpp`, `src/ConCad.rc`, `src/resource.h`,
`tools/LibraryOrganizer/LibraryOrganizer.cs`, `installer/ConCAD.nsi`,
`manual/ConCAD.html`.

---

## 30. Cable tool: F3, button shows as active, tooltip

- **F3** selects the Cable tool (was Shift+F2, which is now free).
  F3 used to select *Junction*, which now has no default shortcut (one can
  be given in Options → Keyboard Shortcuts). Existing users get the change
  once through `ApplyNewDefaultShortcuts` (version 4, which can now also
  remove a moved default key).
- The **Cable** toolbar button is shown pressed while the Cable tool is
  active, like Wire (`ON_UPDATE_COMMAND_UI(IDM_TOOLCABLE, ...)`).
- Its tooltip/description follows Wire's: **Cable (F3)** with the
  description *Cable connections (thick wire)*.

Files: `src/ConCad.rc`, `src/ConCad.cpp`, `src/ConCadView.cpp`.

---

## 31. Net highlight

**Double-clicking** any member of a net — a **wire, cable, label, power
symbol, junction or no-connect** — highlights the complete net on the
sheet (a single click only selects; earlier builds highlighted on a single
click): all wires and cables of the net get a light
amber glow underneath, its labels an amber box, and its pins, junctions,
power symbols and no-connects an amber dot. Nets joined by label names (also across sheets) count
as one net, as in the netlist. Nothing changes in the file or on prints /
exports; the highlight stays while that object is the only one selected
and goes away when the selection changes. Double-clicking a module (closed
group) still opens it for editing instead.

- The net is made with the normal netlist code (`CNetList::MakeNet`, this
  design's sheets only, no hierarchical imports) when the object is selected
  and cached until something in a design changes (undo actions, undo,
  redo). While the mouse button is down (dragging) it is not rebuilt; it
  comes back when the button is released.
- Fix: `CNetList::WriteWires` now also gives cables their net number, so
  the Line Tool Options "entire net" style change also reaches cables.

Files: `src/ConCadDoc.{h,cpp}` (`PaintNetHighlight`, `BuildNetHighlight`,
`HighlightSelectedNet`), `src/Item.cpp` (double-click in
`CDrawEditItem::LButtonDown`), `src/Paint.cpp`, `src/ConCadView.cpp`
(`OnLButtonUp`), `src/NetList.cpp`,
`src/colour.h` (`cNETHIGHLIGHT`).

---

## 32. Wire / Cable in the Consat or Factory colour

The Wire and Cable tools place their objects with an own colour (the
Object → Colour override, §12):

| Key | Tool | Colour |
|---|---|---|
| **F2** (or the Wire button) | Wire | Consat |
| **F3** (or the Cable button) | Cable | Consat |
| **Shift+F2** | Wire | Factory |
| **Shift+F3** | Cable | Factory |

The colours are the ones of Options → Settings → Drawing (*Consat colour…*
/ *Factory colour…*, default blue / red), taken when the tool starts. The
placed objects are ordinary wires/cables with `use_color`/`color`
attributes, so Object → Colour → Default removes the colour again; a line
split by a junction keeps it. Shift+F2 / Shift+F3 are new commands
(`IDM_TOOLWIRE_FACTORY`, `IDM_TOOLCABLE_FACTORY`, listed in Options →
Keyboard Shortcuts); existing users get the keys through
`ApplyNewDefaultShortcuts` version 5.

Files: `src/ConCadView.{h,cpp}` (`SelectLineTool`), `src/ConCad.rc`,
`src/resource.h`, `src/ConCad.cpp`.

---

## 33. Export BoM to Excel

**File → Export BoM to Excel…** (also a toolbar button after *Design
Details*) writes the bill of materials of the design to an `.xlsx` file
made from an Excel template.

- **What is listed:** the **Partnumber** of every placed module on all
  sheets (Module Tool Options), one row per part number with the number of
  modules that have it, sorted by part number (CON-2 before CON-10). Type
  and Name come from the first such module. Modules without a Partnumber
  are left out (the dialog says how many). Nothing else is scanned.
- **Dialog:** template (the bundled ones, the user's, or *Browse…*), file
  name pattern with design variables (default `BOM_{Title}_{Revision}`;
  a preview shows the result; empty variables drop out, characters Windows
  does not allow become `_`), folder (default: the design's folder),
  *Open the file in Excel when it is ready*. Template, pattern and the
  check box are remembered. An existing file is replaced only after a
  question.
- **Templates:** `templates\bom\*.xlsx` next to `ConCAD.exe` (bundled:
  `ConCAD-BOM.xlsx`) and `%APPDATA%\ConCAD\templates\bom\*.xlsx`
  (*(user)*). A template is an ordinary workbook with formatting, texts
  and formulas:
  - `{Name}` in a cell or in the page header/footer is replaced by the
    design variable (Design Details: `{Title}`, `{Revision}`, `{DocNo}`,
    `{Author}`, `{Organisation}`, `{Date}`, `{Description}`,
    `{RevisedBy}`, every user variable such as `{Customer}`, `{QTY}`,
    `{Vehicle_Model}`; plus `{Today}` and `{FileName}`). Unknown or empty
    variables give an empty text; a cell that holds just one variable whose
    value is a whole number becomes a number (so formulas can use `{QTY}`);
    decimals and leading zeros stay text as written, so Revision `0.1` is
    not shown as `0,1` (§53).
  - The first row with a `{BOM_…}` token is the **item row**, repeated
    once per part number: `{BOM_Pos}`, `{BOM_Partnumber}`, `{BOM_Type}`,
    `{BOM_Name}`, `{BOM_Qty}`. Its formulas follow their row
    (`=E13*$B$10` → `=E14*$B$10` …). Rows below move down with their
    formulas, merged cells and print area; a range that ends on the item
    row grows over all item rows (`SUM(E13:E13)` → `SUM(E13:E20)`).
  - Excel recalculates the file when it is opened.
- **How:** ConCAD collects the rows and variables and runs
  `BomExport.exe` (installed next to `ConCAD.exe`; source
  `tools/BomExport/BomExport.cs`, built by `build.bat` with the C#
  compiler of Windows, like the Library Organizer). Excel is not needed
  to make the file. Errors (template missing, the file open in Excel, no
  item row) are shown in ConCAD and logged.
- Special → Create Parts List is unchanged.

Files: `src/ExportBom.{h,cpp}`, `src/ConCadView.{h,cpp}`,
`src/ConCad.{h,cpp}` (`FindTool`), `src/ConCad.rc`, `src/resource.h`,
`src/res/Toolbar.bmp`, `tools/BomExport/`, `templates/bom/ConCAD-BOM.xlsx`,
`installer/ConCAD.nsi`.

---

## 34. Copy / Cut / Paste of text selected in Tool Options

Refines §16: when you have **selected text in a Tool Options field**
(text, label, note, pin or power name, module parameters, line width, …),
**Copy, Cut and Paste act on that text**: Ctrl+C / Ctrl+X / Ctrl+V
(whatever keys they are assigned to), the Edit menu and the toolbar
buttons alike. Paste replaces the selection with the clipboard's text
(disabled when the clipboard holds no text).

Otherwise they work on the drawing as before: with no text selected (just
a caret), and when the **whole** name of a text, label, pin or power
symbol is selected, as it is right after the object was clicked, Ctrl+C
still copies the object.

Files: `src/EditDlg.cpp`, `src/Diag.h` (`CEditDlg::GetSelectedTextField`),
`src/ConCadView.{h,cpp}` (`OnEditCopyCmd` / `OnEditCutCmd` /
`OnEditPasteCmd` and their update handlers).

---

## 35. Find Symbol: Symbols and Modules apart

The **Find Symbol** panel lists the libraries in two groups, **Symbols**
(symbol libraries, `.TCLib`) and **Modules** (module libraries, `.CCMod`),
each with its number of matches, e.g. `Symbols (120)` / `Modules (8)`.
The groups are always open, so their libraries show; a group with no
matches for the filter is left out. **(recent)** stays on top and still
mixes both. Placing works as before (double-click or Place Symbol).

Files: `src/DlgGetFindBox.cpp` (`BuildTree`, `GetNextTreeItem` now walks
any depth), `src/LibraryCollection.{h,cpp}` (`FillMatchingSymbols`
per kind, under a parent node).

---

## 36. Design Details: Keep values, resizable, Tab through variables

**Keep.** On the Design tab, Title, Author, Organisation, Description,
Revision, Document and every variable have a **Keep** tick box. A new
design (File → New) starts with the kept values. Author and Organisation
are ticked from the start, and Organisation is **Consat Telematics AB**
until you change it. A value is stored when you press OK/Apply after
editing it or newly ticking it. Opening someone else's design and pressing
OK without changes leaves your stored values alone. Unticking stops the
field or variable being kept. Kept variables are added to a new design's
variables, so a title-block template that uses them shows the values at
once. Existing files keep what they contain.

Stored in the registry, not in the design: `KeepDesign<Field>` (bool),
`DesignDefault<Field>` (text), and `KeptDesignVariables` (name/value pairs
separated by 0x1F/0x1E).

**Resizable.** The dialog is taller (the Design page is 290 instead of
246 dialog units) and can be resized, but never smaller than it opens.
The text fields grow with the width. On the Design page the variable list
fills the height and shows more rows. The Title Block and Revisions lists
grow too.

**Tab.** Tab from the last visible variable scrolls the next one into view
and selects it, so Tab walks through all variables. Shift+Tab works
backwards. The mouse wheel scrolls the variables. The Keep boxes are not
Tab stops.

Files: `src/Details.{h,cpp}` (`IsFieldKept`, `GetKeptValue`,
`GetKeptTokens`, `ApplyKeptValues`), `src/ConCadMultiDoc.cpp`
(`OnNewDocument`), `src/DetailsPropertyPages.{h,cpp}` (`CAnchorLayout`,
variable rows created at run time, Tab handling), `src/DetailsPropertySheet.{h,cpp}`
(resizable frame), `src/ConCad.rc`, `src/resource.h`.

---

## 37. Find Symbol: right-click to edit

Right-click an entry in the **Find Symbol** panel: **Edit Module** (for a
module) or **Edit Symbol** opens it for editing, the same as Edit in the
library window. **Edit Library** opens its library window. Right-clicking
a library title offers **Edit Library**.

Files: `src/DlgGetFindBox.{h,cpp}` (`OnRclickTree`).

---

## 38. Colour a whole wire / cable

Object → Colour (Consat, Factory, Custom…, Default), from the menu or the
right-click menu, colours the **whole length** of a selected wire or
cable, not just the clicked segment. The run follows segments of the same
kind (wire or cable) joined end to end, through bends. Where the line
branches (a junction dot, more than one other line end, or a line passing
through), it only goes straight on, so branches keep their colour. Undo
restores all segments in one step.

Files: `src/ConCadDoc.{h,cpp}` (`SetSelectionColor`, `CollectLineRun`).

---

## 39. Wires and cables in the default colour; colours in Options → Colours

**F2 / F3** (and the Wire / Cable buttons) place wires and cables in the
**default colour** of Options → Colours. They no longer get the Consat
colour as their own colour. **Shift+F2 / Shift+F3** still place them in the
Factory colour. Object → Colour works as before (§12, §38). Wires already
placed with a colour keep it, and Object → Colour → Default removes it.

All the colour settings are now in **Options → Colours**. Next to Wire,
Bus, etc. there is **Cable**, and a new group *Object colours* has
**Consat** and **Factory**. *Defaults* also resets Consat to blue and
Factory to red. Options → Settings → Drawing no longer has the Wire
colour, Cable colour, Consat colour and Factory colour buttons (it keeps
the widths). This supersedes the colour part of §32.

Files: `src/ConCadView.{h,cpp}` (`SelectLineTool`), `src/DlgColours.{h,cpp}`,
`src/OptionsSheets.{h,cpp}`, `src/ConCad.rc`, `src/resource.h`.

---

## 40. Shortcuts work after a text was selected

Fix: after selecting a text, label, pin or power symbol, its Tool Options
field has the keyboard focus. Clicking a wire or cable afterwards left the
focus there, so shortcuts (e.g. Ctrl+D assigned to Object → Colour →
Default Colour, F2, Shift+F3) were swallowed by the Tool Options dialog
and nothing happened. The right-click menu was not affected. Now:

- A click in the drawing (left or right) gives it the keyboard focus.
  Selecting a text still puts the focus in its name field.
- While a Tool Options field has the focus, any Ctrl, Alt or function-key
  shortcut is passed on to the drawing. The field keeps its own editing
  keys: Ctrl+A, Ctrl+Z, Ctrl+Y, Ctrl with the arrow keys, Home, End,
  Backspace, Delete and Insert. Copy, cut, paste and delete are handled
  as before (§34).

Files: `src/ConCadView.cpp` (`OnLButtonDown`, `OnRButtonDown`),
`src/EditDlg.cpp` (`IsDrawingShortcut`).

---

## 41. Edit → Replace Text (Ctrl+H)

A find-and-replace window for text. It stays open while you work, and
acts on the design in the active drawing window.

- **Find** / **Replace with** boxes.
- **Where:** *Current sheet* or *All sheets*. All sheets starts with the
  current sheet, then goes through the others in order.
- **Search in:** tick boxes for Free text, Notes, Labels, Bus names,
  Power names, Component references and Component fields (all fields
  except the reference, e.g. name and value). A reference is matched
  without its part letter (`U1`, not `U1A`).
- **Options:** *Whole word* and *Match case*.
- **Find Next** selects the next match, switches to its sheet and centres
  it. The status line shows the object, the component's field and the
  sheet. The search wraps around.
- **Replace** replaces the current match (if it is still there) and goes
  to the next one. Each Replace is one undo step.
- **Replace All** replaces every match in the scope and reports how many.
  It is **one undo step per sheet**: Ctrl+Z on a sheet restores all of
  that sheet's replacements. With *All sheets*, each changed sheet needs
  its own Ctrl+Z, because ConCAD keeps a separate undo history for each
  sheet.
- Replacing keeps each object's font, position and style. Only the text
  changes.
- The settings and the last Find / Replace strings are remembered
  (registry `ReplaceText`). Ctrl+H is added to existing users' shortcuts
  (`ApplyNewDefaultShortcuts` version 6).

Files: `src/ReplaceTextDlg.{h,cpp}` (new), `src/Object.h` (`SetText` on
text, label, power and note; `Get/SetFieldValue` on components),
`src/ConCadView.{h,cpp}`, `src/ConCad.cpp`, `src/ConCad.rc`,
`src/resource.h`, project files.

---

## 42. Generate Symbol References: sheet number prefix

Special → Generate Symbol References has a new tick box, **Sheet number
prefix (P1-1, P1-2 ...)**. When ticked, each sheet is numbered
separately, and the number starts with the sheet number and a `-`:

| Sheet | References |
|---|---|
| 1 | P1-1, P1-2, … P1-12, P1-13 … |
| 2 | P2-1, P2-2, … |
| 11 | P11-1, P11-2, … |

The separator keeps the references distinct, also from sheet 10 on.

- It works with the other choices. *All References* renumbers
  everything. *Un-numbered References* only numbers the `?` ones and
  continues after the highest existing number on that sheet. *Start at
  value* is the number after the separator (start 5 gives P1-5,
  P1-6 …). *All Sheets* numbers every sheet, each with its own prefix.
- A reference that doesn't carry its sheet's prefix (e.g. `P5` or `P2-3`
  on sheet 1, after a component was copied from another sheet) is
  renumbered, even when *Start at value* would otherwise keep it.
- Multi-part symbols get parts as before (U1-1A, U1-1B …).
- **Reference painter**: with the box ticked, *Use reference painter*
  numbers the clicked symbols the same way, with the prefix of the sheet
  they are on. It takes the next free number on that sheet, starting at
  *Start at value*.
- The tick box is remembered (registry `Annotate.sheetprefix`).

Files: `src/DrawMethod.cpp` / `src/Object.h` (`AddReference` with
`pagePrefix`, `GetPagedRefVal`, `SetRefVal(value, prefix)`),
`src/Special.{h,cpp}` (`AnnotatePagePrefix`), `src/DrawRefPainter.cpp`,
`src/DlgAnnotateBox.cpp`, `src/ConCad.rc`, `src/resource.h`.

---

## 43. Component field texts Right or Up

The component's Tool Options has **Ref text: Right / Up** next to the
Ref box. *Up* draws the reference rotated 90°, reading from bottom to
top, like a text with direction Up. *Right* is the normal horizontal
text. Per placed component; the default is Right.

The other fields (name, value and any added parameter) have the same
choice in the field list of the Tool Options: a new **Text** column
between *Show?* and *Value* shows *Right* or *Up*. Click it to switch,
like *Show?*.

- The text keeps its anchor point. Up text lies to the left of and above
  it, so you may want to drag it into place (dragging, selecting and
  redrawing use the rotated area).
- Rotating or mirroring the component does not change it.
- Saved as `text_up="1"` on that `<FIELD>` of the component, only when
  Up (older versions ignore it and show the text horizontally).
- Hierarchical symbols too.

Files: `src/Object.h` (`CField::m_up`, `GetFieldRect`), `src/DrawMethod.cpp`
(paint, hit-test, redraw area, XML), `src/DrawHierarchicalSymbol.cpp`,
`src/EditDlgMethodEdit.cpp`, `src/ConCad.rc`, `src/resource.h`.

---

## 44. Size of component reference and parameter texts

Options → Settings → Drawing → *Components (reference and parameter
texts)* has a new **Size (% of pin text)** box next to *Label font…*.
100 % is the size used so far. The allowed range is 25–400 %, so 150 %
draws them half again as high. It applies to the references, names,
values and other parameters of all placed components (Right and Up
alike, §43). Pin names and numbers and free texts are unchanged.

- Like the label font, it is a setting of this PC (registry
  `CompFontSize`), not of the design.
- The label font and size now apply to **every open design and sheet**
  as soon as you press OK. Before, only the current sheet changed until
  the design was reopened.
- Clicking, dragging, selecting and redrawing a component text now use
  the label font and size. Before, they used the pin font, so a larger
  or wider label font had a smaller clickable area than its text.
- The texts grow from their anchor point (up and to the right, or up and
  to the left for Up texts), so larger texts may need moving where they
  get close to the symbol.

Files: `src/Option.{h,cpp}` (`GetComponentLabelFont` built on use,
`Get/SetComponentLabelSize`), `src/ConCadDoc.{h,cpp}` (`GetTextExtent`
with a LOGFONT), `src/DrawMethod.cpp` (`GetFieldRect`),
`src/OptionsSheets.{h,cpp}`, `src/ConCad.rc`, `src/resource.h`.

## 45. Fix: crash in Create Module when clicking in the parameter list

In the Create Module dialog, a parameter's value is edited in a text box.
Clicking somewhere else in the list during that edit made the click
handler look for the symbol editor's *Display method* drop-down instead
of the text box. That control does not exist in module mode. Debug
builds stopped on an MFC assertion (`afxwin2.inl` line 84,
`GetWindowRect`) and aborted. The handler now picks the same control
that was opened for the edit and checks that it exists.

Files: `src/DlgUpdateBox.cpp` (`OnClickUpdateList`).

## 46. Create Version shows the revision history table

File → Create Version now makes the revision history table on the first
sheet visible in the saved version. A hidden table is shown. A design
without one gets it at the bottom-left of the page, like Edit → Revision
History does the first time. If the template `templates\revision.svg`
is missing, the version is still created without a table (noted in the
log). If saving the version fails, the table goes back to how it was.

Files: `src/ConCadMultiDoc.cpp` (`OnFileCreateVersion`), `src/Object.h`,
`src/DrawRevisionHistory.cpp` (`CDrawRevisionHistory::Find` / `Place`),
`src/ConCadView.cpp`.

## 47. New designs start at version 0.1; Edit File steps the version

- A new design gets Revision **0.1** (it was 1.0). If Revision is ticked
  *Keep* in Design Details, the kept value is used instead.
- File → Edit File (the working copy of a write-protected version) raises
  the Revision one step, so the working copy and the next Create Version
  default to the next number. The last number in the text goes up by one
  (`0.1` → `0.2`, `0.9` → `0.10`, `1.09` → `1.10`, `R3` → `R4`). Without
  a number, a last letter goes up (`A` → `B`). Opening an existing
  working copy (Yes in the question) does not step it again.

Files: `src/ConCadMultiDoc.{h,cpp}` (`OnNewDocument`, `OnFileEditFile`,
`NextRevision`, `SetRevisionAllSheets`).

## 48. Module parameters: drop-downs, choice lists, Exclude from BoM

- **Store Module** (Object → Create Module, or File → Save of a module
  being edited): the separate Name box is gone. **Name** is now the first
  fixed row of the parameter table, followed by Partnumber and Type, so
  Name gets a drop-down and choices like any other parameter. The dialog
  opens with the Name value being edited, and the line at the top shows
  the library name `<Type> - <Name>` as you type.
- The Parameter and Value cells are editable drop-downs.
  You can type any text, or pick from the list. The Value list shows the
  row's own choices first, then (sorted) every value the attached module
  libraries already hold for a parameter of that name. The Parameter list
  shows the parameter names those libraries use that this module does not
  have yet.
- A new **Choices** column gives a parameter a choice list, written
  `a; b; c`. Entries are trimmed, and empty or duplicate entries are
  dropped. In the library the list is stored as a hidden attribute
  `$$CHOICES:<parameter>`, so the library schema is unchanged. Older
  builds already hide `$$` attributes, but they drop them if they store
  the module again.
- **Several values in a Value cell**: typing `a; b; c` keeps **`a`** as
  the value (the default) and adds `a`, `b`, `c` to the row's choices,
  merged in front of any choices it already had. For Name and Type the
  first value is also what the module is called in the library.
- **Placed module** (Tool Options → Module): clicking a value that has a
  choice list opens an editable drop-down with the choices, already open.
  Any other value can still be typed. The list goes with the placed
  module as an optional `choices` attribute on `<MODULEINFO>`'s
  `<FIELD>`, written only when the list is not empty. Storing a placed
  module again (Create Module on it) keeps its choice lists.
- **Exclude from BoM** (Tool Options → Module): directly after Partnumber
  there is a row *Exclude from BoM* with a tick box. Clicking the tick
  box, or anywhere on that row, toggles it. A ticked module is left out of
  File → Export BoM, and the summary counts the modules it left out. This
  is per placed module, saved as `bom="exclude"` on `<MODULEINFO>`, and
  only written when ticked.

- **Copy / Paste in a parameter cell** (Tool Options → Module): while a
  parameter name or value is being edited, Ctrl+C / Ctrl+X / Ctrl+V (and
  Edit → Copy / Cut / Paste, toolbar) always act on the cell's text. Before,
  Ctrl+V with just a caret in the cell (no text selected) pasted into the
  drawing instead of into the cell
  (`CEditDlg::IsCellEditor`, `src/Diag.h`, `src/EditDlg.cpp`).

Files: `src/DlgUpdateBox.{h,cpp}` (Choices column, `FillSuggestions`,
in-place combo), `src/DrawModuleInfo.{h,cpp}` (`Field::choices`,
`SplitChoices`, `NormalizeChoices`, `IsChoicesAttribute`, `SetChoices`),
`src/EditDlgModuleEdit.{h,cpp}` (value combo, BoM row),
`src/ExportBom.cpp`, `src/ConCad.rc` (`IDD_STORE_MODULE`), `src/ConCadView.cpp`
(`OnSpecialCreateModule`, `PlaceModule`), `src/LibraryStore.h` /
`src/LibrarySQLite.{h,cpp}` (`GetAttributeValues`).

## 49. Default border style, border colour and fill colour of new notes

Options → Settings → Drawing → *New note boxes*:

- **Border style** list: Rectangle, Rounded rectangle or No border. It
  replaces the *Rounded corners* tick box. The setting is kept in the
  registry as `NoteDefaultBorder`. Without it, the old `NoteDefaultRounded`
  setting decides, so existing preferences carry over. Saving also writes
  `NoteDefaultRounded`, so older builds keep a rounded or square default.
  A colour button after the list sets the **border colour** (greyed with
  *No border*). It is the same colour as Options → Colours → Note line.
- **Background fill** tick box with a colour button next to it (greyed
  while fill is off). It is the same colour as Options → Colours → Note
  fill: changing it in either place changes both.

Only notes placed afterwards use the new defaults; existing notes keep
their own border and fill.

Files: `src/Option.{h,cpp}` (`NoteDefaultBorder`), `src/OptionsSheets.{h,cpp}`
(`COptionsDrawing`), `src/DrawNoteText.cpp`, `src/ConCad.rc`
(`IDD_OPTIONS_DRAWING`), `src/resource.h` (`IDC_OPT_NOTE_BORDER`,
`IDC_OPT_NOTE_FILL_COLOUR`, `IDC_OPT_NOTE_LINE_COLOUR`).

## 50. "Show Value when present" shows only the value

The symbol parameter Display Method *Show Value when present* showed
`Name=Value` when the value was not empty, the same as *Show Name=Value
when present*. It now shows the value only (`10k`); an empty value still
shows nothing. Placed symbols that use it change on screen at once,
because the text is built at paint time. Nothing in the file format
changes.

Files: `src/DrawMethod.cpp` (field text, `default_show_value_only_if_value_not_empty`).

## 51. View menu

A new **View** menu between Edit and Object collects the display commands:

- Zoom In (Pg Up), Zoom Out (Pg Dn): moved from Edit.
- **Show Grid** (new, ticked while shown): the same setting as Options →
  Settings → Grid → *Show the grid*, remembered for the next start.
- Snap to Grid (Ctrl+Shift+N): moved from Options.
- Next Grid Size: steps Normal → Fine → ½ → ¼ → 1/10 fine → Normal, like
  the toolbar button.
- **Grid Settings…** (new): Options → Settings, opened on the Grid page.
- Design Details… (Ctrl+D) and Revision History: moved from Edit.
- Toolbars ▸ File, Annotation, Block, Drawing, Position: moved from
  Options. *Position* is the old Options → Show Position.
- Find Symbol Panel (was Options → Toolbars → Symbol) and **Status Bar**
  (new).

Options keeps Settings, Keyboard Shortcuts, Colours and Repeat Directions.
Keyboard shortcuts are unchanged.

Files: `src/ConCad.rc` (`IDR_TCADTYPE`), `src/resource.h`
(`IDM_VIEW_SHOWGRID`; the unused `IDM_VIEWGRID` now opens Grid Settings),
`src/ConCadView.{h,cpp}` (`OnViewShowGrid`, `OnViewGridSettings`).

---

## 52. Write-protected versions: BoM export, read-only Tool Options, copying text

On a version made with File → Create Version (write-protected):

- **File → Export BoM to Excel** is available.
- Objects can be **selected** — click, Ctrl+click or drag a box — but not
  moved or resized. Double-click still highlights a net.
- **Tool Options opens read-only** (title "… Tool Options (read-only)"):
  every text field can be clicked, selected and copied (Ctrl+C) but not
  changed; buttons, tick boxes, radio buttons and drop-downs do nothing.
  In the field lists of components, hierarchical symbols and modules a
  click on a name or value opens it read-only to select and copy from;
  Show / Up columns, the Exclude-from-BoM tick box, Add and Delete do
  nothing. The same dialogs are editable again for an editable design.
- **Edit → Copy Text** (Ctrl+Shift+C) copies the text of the selected
  texts, labels and notes as plain text, for pasting into other programs.
  Ctrl+C copies the objects, as before.

Files: `src/ConCadView.cpp` (`IsAllowedWhenWriteProtected`, `OnLButtonDown`),
`src/Item.cpp` (`IsReadOnlyDesign`: `CDrawEditItem` selects only),
`src/EditDlg.cpp` / `src/Diag.h` / `src/editbar.cpp` (`CEditDlg::IsReadOnly`,
`ApplyReadOnly`, `BlockReadOnlyInput`), `src/EditToolBar.cpp` (title),
`src/EditDlg{Method,Hierarchical,Module}Edit.cpp` (read-only cell editors).

---

## 53. Export BoM: variable list; default file names in Settings

- The File → Export BoM to Excel dialog is titled **Export BoM** and lists
  every design variable with its value (Design Details fields, the user
  variables, `{Today}`, `{FileName}`). Double-click one to insert it into
  the file name at the caret.
- New page **Options → Settings → File Names** with the default file names
  (Restore Defaults puts these back; an empty field means the default):
  - **Drawing**: `{Project_prefix}_{Document_Type}-{Project_number}` — the
    name Save suggests when a new design is saved for the first time. When
    all of its variables are empty the window title (e.g. `Design1`) is
    suggested as before.
  - **BoM**: `{Project_prefix}_BoM-{Project_number}_{Revision}` — the file
    name the Export BoM dialog starts with. Changing it in the dialog is
    for that export only (it is no longer remembered there).
- Stored in the registry under `FileNames` (`Drawing`, `BoM`).
- Excel fix: only whole numbers become numbers in the BoM; Revision `0.1`
  used to arrive as the number 0.1 and showed as `0,1` with a Swedish
  decimal comma (`1.10` as `1,1`). Decimals and leading zeros stay text.

Files: `src/ExportBom.{h,cpp}` (`GetDesignTokens`, `ResolvePattern`,
`Get/SetFileNamePatterns`, `FillVariables`), `src/OptionsSheets.{h,cpp}`
(`COptionsFileNames`), `src/OptionsPropertySheet.{h,cpp}`,
`src/MultiSheetDoc.{h,cpp}` / `src/ConCadMultiDoc.{h,cpp}`
(`GetDefaultFileName`), `src/ConCad.rc`, `src/resource.h`
(`IDD_OPTIONS_FILENAMES`, `IDC_BOM_VARIABLES`, `IDC_FN_*`),
`tools/BomExport/BomExport.cs` (`TryNumber`).

---

## 54. Special -> Check Symbol References

- New command under Special, after Generate Symbol References. It goes
  through every sheet of the design and lists, in a message box:
  - symbols without a reference (still `U?`, or empty), with symbol name
    and sheet;
  - references used by more than one symbol, with the sheets they are on.
    Comparison ignores case; for multi-part packages the part letter
    counts, so `U1A` + `U1B` is fine and two `U1A` are a duplicate.
- Up to 25 lines per list are shown, then "... and N more". When all is
  well it says so and gives the symbol count. Nothing in the design is
  changed; the command also works on write-protected versions.

Files: `src/Special.cpp` (`OnSpecialCheckRefs`), `src/ConCadView.{h,cpp}`,
`src/ConCad.rc`, `src/resource.h` (`IDM_SPECIAL_CHECKREFS` = 32932).

---

## 55. Consat design-system theme

The application follows the Consat Telematics Design System (v1.5.0,
colours from `colors_and_type.css`). **View → Consat Theme** (checked by
default) switches between it and the classic look; the choice is kept in
the registry (`ConsatTheme`, default on) and applies immediately.

- **Chrome** (`CConsatVisualManager`, a flat Office XP visual manager):
  Ocean `#016984` menu bar with white text, Turquoise `#94FFF7` hover and
  Mörkblå `#093C4C` while a menu is open; toolbars, panes and the status
  bar on Gray-050 `#F6F7F8`; toolbar and menu hover Himmelsblå `#DEF1F5`
  with a Mellanblå border, pressed Ljusblå `#ABD5E0`; light-blue pane and
  floating-toolbar captions; Gray-300 separators and borders. High-contrast
  mode keeps the system colours. The classic theme is the earlier VS2005
  visual manager.
- **Menu bar**: now an MFC menu bar (`CConCadMenuBar`) in both themes so it
  can be themed. Its menus are always built from the resources and never
  saved in the registry, so menu items added by later builds always show.
  Because a toolbar layout saved by older builds has no room for the menu
  bar (the toolbars ended up one per row), the saved docking layout under
  `Workspace` is reset once (`Settings\WorkspaceLayout` = 2); keyboard
  shortcuts and the window placement are kept.
- **Canvas, display only**: selection Orange `#E07A1F` (status-attention,
  "selection"), net highlight Turquoise, off-page area Gray-300.
- **Default colours of new designs** (Consat theme): wire Ocean, cable
  Mörkblå, bus Red `#C0392B`, label Green `#1F8A4D`, pin Brown `#64301E`,
  hidden pin Gray-500, junction / no-connect / power `#292929`, note fill
  Himmelsblå with Ocean border and Mörkblå text, background white. Every
  design stores its own colours, so existing designs look as before;
  colours saved as defaults in Options → Colours still win.
- **Splash screen** (both themes): the design system's web-application
  splash, a 520 × 325 card with 10 px rounded corners and a drop shadow.
  Neutral grey surface `#E9EBEE`, a 96 px internal-product icon (indigo
  `#4B3C99` tile with a schematic glyph), "ConCAD" 38 px bold,
  "Schematic capture", "Loading…" over a 240 px progress bar that fills
  in indigo over the splash's 2.5 s, and the black Consat Telematics
  wordmark bottom centre. Version and release type are drawn small in the
  bottom-right corner. Source `res/splash.svg` (exported with Inkscape to
  `res/splash.png`, see the comment in the file).
- Not done: the Inter / Manrope fonts (not installed on Windows; Segoe UI
  stays), dialogs (system look) and the OS window caption.

Files: `src/ConsatTheme.{h,cpp}` (new), `src/MainFrm.{h,cpp}`,
`src/Startup.cpp`, `src/res/splash.{svg,png}`,
`src/ConCad.cpp` (`ResetOldToolbarLayout`), `src/UserColor.cpp`,
`src/colour.h`, `src/ConCadRegistry.{h,cpp}`, `src/ConCad.rc`,
`src/resource.h` (`IDM_VIEW_CONSATTHEME` = 32933), project files.

---

## 56. Design templates and the start dialog

Like Word's .dotx: a design can be saved as a **template** (`.cct`), and
new designs can be started from one.

- **File → Save as Template…** saves a copy of the open design as
  `<name>.cct`, by default in `Documents\ConCAD\Templates` (created on
  first use). Everything is kept - sheets, modules, symbols, wires/cables,
  text, page size, title block, variable *names* - but every Design Details
  field (Title, Author, Organisation, Description, Revision, Document), the
  date, the variable values and the revision history are cleared, and the
  copy is not write-protected. The open design itself is not changed.
- **New from a template**: File → New from Template…, the start dialog, or
  double-clicking a `.cct` in Explorer. The design opens untitled, with
  the same title as a new blank design (the next "ConCAD<n>", one counter
  for both; `CConCadDocTemplate`), and page setup and all content from
  the template. Like File → New it gets Revision 0.1 and the Design Details
  values ticked "Keep" (kept variables fill in or add to the template's
  variables). Save asks for a file name (the File Names pattern, `.con`).
  The template's Design Details fields are cleared again on the way in, so
  a template edited by hand still gives a clean design.
- **Editing a template**: File → Open (file type "ConCAD templates") opens
  the `.cct` itself; Save writes back to it.
- **Start dialog** (`CDlgStart`): ConCAD started without a file no longer
  creates an empty design but shows *New blank design*, *New from
  template…*, *Browse for existing…* and the *Recent designs* list (name +
  folder; files that no longer exist are left out; double-click, Open or
  Enter in the list opens one). Close leaves ConCAD without a design. It is
  not shown when crash recovery has already opened designs. **File → New**
  (Ctrl+N, toolbar) shows the same dialog, titled "New Design".
- **Design Details opens for every new design** (blank or from a template),
  after the title-block choice when that is asked.
- Installer: `.cct` is registered as "ConCAD Template" (open = new design
  from it); the uninstaller removes the association. Templates in
  Documents are user data and are never removed.

File format: a `.cct` is an ordinary ConCAD XML design; nothing new is
written.

Files: `src/StartDlg.{h,cpp}` (new), `src/ConCad.{h,cpp}`
(`ShowStartDialog`, `NewBlankDesign`, `OnFileNewFromTemplate`, start-up),
`src/ConCadMultiDoc.{h,cpp}` (`OnFileSaveAsTemplate`, `NewFromTemplate`,
`TEMPLATE_EXT`), `src/Details.{h,cpp}` (`ClearDesignFields`),
`src/ConCad.rc`, `src/resource.h` (`IDD_START` = 1550,
`IDM_FILE_SAVEASTEMPLATE` = 32934, `IDM_FILE_NEWFROMTEMPLATE` = 32935,
`IDC_START_*` = 40441-40445), `installer/ConCAD.nsi`, project files.

---

## 57. BoM export progress window

File → Export BoM to Excel used to freeze ConCAD behind a wait cursor
while `BomExport.exe` filled the template. Now a small **Exporting BoM**
window shows what the helper is doing (reading the parts list, copying
the template, filling in the variables, each sheet, saving) with a
progress bar, and ConCAD keeps repainting meanwhile (the main window is
disabled until the export ends). **Cancel** stops the helper and deletes
the half-written workbook; nothing else happens (no message box).

The helper writes `PROGRESS <percent> <text>` lines to standard output;
ConCAD reads them through a pipe. An older `BomExport.exe` that prints
nothing still works - the bar just keeps moving (marquee) until it is
done. The 2-minute time-out is unchanged.

Files: `src/ExportBom.cpp` (`CBomProgress`, `RunHelper`),
`tools/BomExport/BomExport.cs` (`Progress`; build.bat / the installer rebuild the exe),
`src/ConCad.rc`, `src/resource.h` (`IDD_BOM_PROGRESS` = 201,
`IDC_BOM_PROGRESS_TEXT` = 40446, `IDC_BOM_PROGRESS_BAR` = 40447).

---

## 58. Toolbar: Export BoM next to Export PDF

The **Export BoM to Excel** button on the File toolbar moved from the end
(after Design Details) to right after **Export as PDF**. The images in
`res/Toolbar.bmp` were reordered to match. MFC remembers each toolbar's
buttons in the registry and would keep the old order, so the saved button
lists (`Workspace\MFCToolBar-*`) are cleared once on the first start
(`Settings\ToolbarButtons` = 1); toolbar positions are kept.

Files: `src/ConCad.rc` (`IDR_MAINFRAME` toolbar), `src/res/Toolbar.bmp`,
`src/ConCad.cpp` (`ResetOldToolbarButtons`).

---

## 59. Find searches module fields and variable values

**Find** (Ctrl+F) used to look only at the raw text of symbols' fields,
labels, pins, power symbols and text. Now it also finds:

- **Module fields** - Name, Partnumber, Type and the module's own
  parameters of every placed module, as shown (tokens resolved). The hit
  reads `Module: <name>, Partnumber: <value>`; the marker sits on one of
  the module's drawn objects (the field record itself has no position).
- **Text showing variables** - free text and note text that contain
  `{Name}` tokens are matched on what is shown (module parameters, then
  design variables), as well as on the raw `{Name}` text. Labels/bus names
  are not token-resolved, so they are matched as typed, as before.

The result list no longer goes through a fixed-size buffer (a very long
hit could overflow it).

Files: `src/Menu.cpp` (`OnFindFind`), `src/DrawModuleInfo.{h,cpp}`
(`Find`), `src/DrawText.cpp`, `src/DrawNoteText.cpp`.

---

## 60. Tool Options for images: size in mm and aspect lock

Clicking a placed image (Insert Image / pasted picture / SVG) with the
edit tool now opens a Tool Options panel, like components, wires and
boxes have:

- **Width (mm)** / **Height (mm)** - the image's size. A typed value
  (decimal point or comma) is applied on Enter or when the field loses
  focus; the top-left corner stays put. Each change is one undo step.
- **Lock aspect ratio** - with the tick on, typing one dimension changes
  the other in proportion, and dragging a handle keeps the shape: a
  corner handle scales about the opposite corner, a side handle about the
  middle of the opposite side. With it off, handles stretch freely as
  before (Ctrl still fixes the ratio for a corner drag).
- The fields follow along while the image is resized with the mouse.

New images start **locked**; images in existing files start unlocked
(their behaviour is unchanged). The flag is saved as `lock="1"` on
`<METAFILE>`, only when locked.

**SVG pictures** are always drawn uniformly scaled and centred, so they
are always aspect-locked (the tick is shown on and greyed out) and their
box is shrunk to the drawn area - on load, after a handle drag and after
a typed size. Before, an SVG whose box had another aspect ratio (e.g.
stretched before the lock existed) left empty margins inside the box, and
clicking there selected the picture. Fitting the box on load does not move
the drawing, so pins placed against it stay aligned.

Files: `src/EditDlgImageEdit.{h,cpp}` (new), `src/DrawMetafile.cpp`,
`src/Object.h` (`CDrawMetaFile`), `src/EditToolBar.{h,cpp}`,
`src/ConCad.rc` / `src/resource.h` (`IDD_IMAGE_EDIT`).

## 61. Fix: wire ends left behind when dragging a selection

Dragging a selection of components and wires sometimes left wire ends
where they were - even with everything fully inside the selection box.

- **Wires between a module and the rest:** grabbing a box selection by
  clicking on an object of a module replaced the selection box with the
  module's extent. A wire from the module to a component or label outside
  it then had only its module end "inside", so its outside end stayed
  behind. The module extent is now used only when the module is all that
  is selected (`CDrawEditItem::ClickSelection`, `src/Item.cpp`).
- **Tied wire ends:** a selected wire whose end sits on another dragged wire
  (corners, T-joins, several wires meeting at a point) has that end
  tied to the other wire. Tied ends were recomputed as soon as *one* end
  of the wire they sit on had moved, and then marked done - so when that
  wire's other end moved later in the same step, they stayed behind.
  Whether it happened depended on the internal order of the wires, hence
  "sometimes". Now all directly moved ends move first, then the tied
  ends are placed, repeated until nothing changes
  (`CDragUtils::UpdateAttachedEnds`).
- A selected wire also moves an end that sits on a pin (label, power
  symbol...) of another selected object, even when that end lies outside
  the selection box (a left-to-right box also selects objects it only
  touches, and those move entirely), and a wire of a module moves with
  both ends (modules move as a block).

Wires with an end inside the box and the other end free outside it still
stretch as before.

Files: `src/DragUtils.{h,cpp}` (`CDragUtils::Begin`, `Drag`,
`UpdateAttachedEnds`), `src/Item.cpp`.

## 62. Size in mm and aspect lock for rectangles and ellipses

The Tool Options panel of a selected rectangle or ellipse (line / fill)
now also has the **Width (mm)**, **Height (mm)** and **Lock aspect
ratio** fields of images (section 60), working the same way: a typed
value applies on Enter or when the field loses focus (one undo step),
with the lock on the other dimension follows, and dragging a handle
keeps the shape. The fields follow mouse resizing. Polygons do not show
them.

Rectangles and ellipses start **unlocked** (new and existing ones). The
flag is saved as `lock="1"` on `<RECTANGLE>` / `<ELLIPSE>`, only when
locked.

Internally the size / lock logic moved from `CDrawMetaFile` to the shared
base `CDrawRectOutline` (`GetWidthMM`, `SetSizeMM`, `IsAspectLocked`, the
locked `MoveField`), and the panel fields to `CRectSizeFields`, used by
both the image panel and the polygon panel (same control ids).

Files: `src/Object.h`, `src/DrawRectOutline.cpp`, `src/DrawMetafile.cpp`,
`src/DrawSquare.cpp`, `src/EditDlgImageEdit.{h,cpp}`,
`src/EditDlgPolygon.{h,cpp}`, `src/ConCad.rc` (`IDD_POLYGON`,
`IDD_IMAGE_EDIT`), `src/resource.h`.

## 63. Search box in the library window

A library opened for editing (Library → Edit, a .TCLib symbol library or
a .CCMod module library) now has a **Search** box above its list. Typing
filters the list as you type to the symbols / modules where one name
variant contains every word typed (case-insensitive, any order) in its
**name, description, reference, or any field name or value** - for a
module that includes its parameters (Partnumber, Type and its own
fields). Hidden internal `$$` attributes are not searched.

- The count next to the box shows "12 of 340" while searching, otherwise
  the number of symbols / modules.
- **Ctrl+F** in the list jumps to the box; **Esc** clears it; **Enter**
  or **Down** goes back to the list. Keys typed in the box stay in it
  (they do not trigger menu shortcuts such as Delete).
- Edit, Delete, Duplicate, Copy to... act on the filtered list as shown;
  the selection is kept when it still matches. The search stays when a
  symbol is stored or deleted. Printing prints the filtered list.
- Fields are normally read from the library only when a symbol is
  opened; the first search reads them all in one query (SQLite
  libraries; old Access libraries search names, descriptions and
  references only).

Files: `src/LibrarySearchFrame.{h,cpp}` (new), `src/ChildFrm.{h,cpp}`,
`src/LibraryView.{h,cpp}`, `src/LibraryDoc.{h,cpp}`,
`src/LibraryStore.h`, `src/LibrarySQLite.{h,cpp}` (`LoadAllFields`).

## 64. Fix: libraries kept every old version of stored symbols / modules

Storing an existing symbol or module wrote its drawing data as a new row
in the library's `Symbol` table and pointed the entry at it, but never
deleted the previous row (a bug inherited from TinyCAD). Every edit left
the old version behind, unreachable - in the bundled module libraries
most of the file size (e.g. Ethernet.CCMod: 47 of 51 rows).

- Storing now deletes the old data row (`CLibrarySQLite::StoreData`).
- **Cleanup** in the Libraries dialog now also deletes data rows and
  attributes no entry refers to, before compacting the file, so older
  libraries can be tidied (`CLibrarySQLite::Cleanup`).
- The libraries in `Libraries/` were purged once: 151 leftover rows,
  about 2.2 MB in total (e.g. Ethernet.CCMod 700 KB -> 74 KB). The
  entries themselves are unchanged.

The module libraries in `Libraries/` also had their labels aligned to
the "Label template" module in Audio.CCMod (Arial -8, colour 208000) -
library content only, no code.

Files: `src/LibrarySQLite.cpp`.

---

## 65. Linked choice lists (Link tick boxes)

The Store Module dialog has a **Link** column with a tick box per
parameter. The choice lists of the ticked parameters are linked by
position: picking the 2nd choice of one sets the 2nd choice of all the
others. Name and Partnumber are ticked by default; tick others as needed
(e.g. the screen size of a TFT monitor module). It works in the Store
Module dialog (the Value cells) and in a placed module's Tool Options
panel.

- Example: Name `TFT 7in; TFT 10in`, Partnumber `2001; 2002`, Size
  `7"; 10"`, all three ticked. Picking `TFT 10in` sets `2002` and `10"`;
  picking Size `7"` sets `TFT 7in` and `2001`.
- Choice lists now keep their positions: duplicates and empty entries in
  the middle stay (`A; ; C` = the 2nd has no value, so picking it leaves
  that field alone). The drop-downs still show each value once.
- A typed value that is not in the list, or a position with no entry,
  leaves the other fields unchanged.
- Several values typed into a Value cell (`a; b`) are added to the end of
  its choices (before: at the front), so existing positions do not move.

Storage: the module library keeps the ticked parameters in a hidden
attribute `$$LINKED` = `Name;Partnumber;Size` (`;` = none ticked);
modules without it use the default (Name, Partnumber). A placed module
writes `linked="..."` on `<MODULEINFO>` only when it differs from the
default. Older builds ignore both.

Fix in the same dialog: closing a cell's editor (Tab, Enter, a click)
could move the focus to the list, which opened the next editor while the
old one was still being destroyed - a Debug assertion in wincore.cpp
(`AfxHookWindowCreate`). The editor is now closed first
(`CDlgUpdateBox::DestroyInplace`).

Files: `src/DrawModuleInfo.h/.cpp`, `src/EditDlgModuleEdit.cpp`,
`src/DlgUpdateBox.h/.cpp`, `src/ConCadView.cpp` (Create Module, placing).

---

## 66. Grid size in mm, with - / + buttons

The grid size on the position toolbar was shown in tenths of a mm
(`20` `.1mm` for the normal 2 mm grid). It now reads `2.0` `mm`.
Options -> Grid shows and takes the user-set spacing in mm too (`0.5`;
a comma is accepted). Inch mode is unchanged (thousandths of an inch).

The toolbar's "toggle grid size" button is replaced by a **-** button
left of the size and a **+** button right of it. They step through 0.01,
0.05, 0.1, 0.5, 1, 2, 3, 4, 5, 6, 7 and 8 mm (the same steps as the second
grid's, �71); a user-set size in between steps to the next one. The button at the end of the
range is greyed out. Ctrl+G (View -> Next Grid Size) still cycles as
before.

MFC keeps each toolbar's button list in the registry, so the saved lists
are cleared once more on the first start (`Settings\ToolbarButtons` = 2);
toolbar positions are kept.

Files: `src/DlgPositionBox.h/.cpp`, `src/ConCadView.h/.cpp`
(`IDM_GRID_SMALLER` / `IDM_GRID_LARGER`), `src/OptionsSheets.cpp`,
`src/ConCad.rc` (`IDR_POSITION` toolbar), `src/res/gridset.bmp`,
`src/resource.h`, `src/ConCad.cpp`.

---

## 67. Version in the title bar; Tool Options title and visibility

- The main window's title shows the version with the build number:
  `ConCAD 0.1.749 - [design.con]` (`CONCAD_VERSION_STR`; the build
  number is the git commit count, so an uncommitted build shows the last
  commit's number).
- The Tool Options window is titled after the selected object's kind:
  Component options, Module options, Wire options, Cable options, Label
  options, Text options, Rectangle options, Image options, ... (`Tool
  options` with nothing selected; ` (read-only)` added for a
  write-protected design). Before it used the object's internal name -
  for a component the symbol's name.
- The Tool Options window is hidden while a library window (Library ->
  Edit) or another non-drawing window is active, and shown again when a
  drawing (or no window) is active.

Files: `src/MainFrm.h/.cpp` (`UpdateToolWindow`, title), `src/ConCad.cpp`
(`OnIdle`), `src/EditToolbar.h/.cpp` (`ObjectTitle`).

---

## 68. Fix: Ctrl+C / Ctrl+X / Ctrl+V in dialogs

In a modal dialog (e.g. Store Module) text could be selected but not
copied, cut or pasted with the keys. MFC offers a modal dialog's key
presses to the main window's accelerators; the main window is disabled
while the dialog is open, and `TranslateAccelerator` swallows the key for
a disabled window without sending the command. `CMainFrame` now skips its
accelerators for keys of other windows while it is disabled. Modeless
windows (Tool Options, Find) are unaffected.

Files: `src/MainFrm.h/.cpp` (`PreTranslateMessage`).

---

## 69. Place a module several times; {No} numbers the copies

- After a module from the library is dropped, the next copy follows the
  mouse at once, so several can be placed in a row. Esc or a right click
  ends (the copy following the mouse is not placed). Each copy is its
  own module and its own undo step.
- A module that contains the token `{No}` (in a text, a note, a label, a
  symbol field or a parameter value) or has a parameter `No` gets a `No`
  parameter on each copy: `01`, `02`, `03`, ... The first copy gets one
  more than the highest No of the copies of the same library module
  already in the design (all sheets), so placing more later continues
  the series. A right-clicked (not placed) copy does not use up a number.
  The value can be changed in Tool Options like any parameter.
- Net labels and bus names are used by the netlist exactly as typed (no
  token is resolved in them), so their `{No}` is replaced by the number
  when the copy is placed: a label `Wire{No}` becomes the nets `Wire01`,
  `Wire02`, ... Unlike texts, such a label keeps that number if No is
  changed later in Tool Options. Nothing else counts up by itself: a
  label `Wire1` stays `Wire1` in every copy.
  (Fixed in 0.1.757: placing a module with `{No}` that contains a net
  label crashed - the label was read as a text object; `PlaceModuleCopy`.)
- "Same module" is the library name ("<Type> - <Name>") it was placed
  from, kept on the placed module as `source="..."` on `<MODULEINFO>` -
  written only for modules that use {No}; older builds ignore it.
  Copies pasted with Ctrl+C / Ctrl+V keep their number.

Files: `src/ConCadView.h/.cpp` (`PlaceModule`, `PlaceModuleCopy`,
`NextModuleNo`, `CModuleToPlace`), `src/Object.h` + `src/DrawBlockImport.cpp`
(`CDrawBlockImport::m_module`), `src/DrawModuleInfo.h/.cpp` (`m_source`).

---

## 70. Arrow keys move the selection; rulers lie behind the objects

- With objects selected (select tool, the drawing has the focus), each
  press of an arrow key moves them one grid step. It works like moving
  with the mouse: wires attached to the selection follow (with "auto
  drag" off they stay, as for the mouse). The moves of one selection are
  one undo step, like a mouse move. Not on a write-protected version.
- Rulers lie behind the other objects: they are drawn first, and a click
  (or the hover highlight) on a wire, line, etc. that lines up with a
  ruler picks that object. The ruler is picked only where it is clearly
  closer (more than 2 pixels) than any other object.

Files: `src/ConCadView.cpp` (`OnKeyDown`), `src/Item.cpp` + `src/Object.h`
(`CDrawEditItem::Nudge`, `GetClosestObject`), `src/Paint.cpp`.

---

## 71. + / - change the z-order; a second grid; grid colour and weight

- With objects selected, **+** moves them one step up in the z-order and
  **-** one step down (the number-pad keys too). One step = past the
  next object above (below) the selection that it overlaps, so every
  press has a visible effect; nothing happens when none overlaps. Each
  press is one undo step. (Bring to Front / Send to Back in the context
  menu still go all the way.)
- Options -> Settings -> Grid:
  - **Colour** and **Weight** (1-3 pixels) of the snap grid's dots.
  - **Second grid (only drawn, no snapping)**: Show, Spacing in mm,
    Colour and Weight (line width) - drawn as small crosses under the
    snap grid's dots. Like the snap grid it is hidden when its points
    would be closer than 10 pixels at the zoom.
- The position toolbar has the second grid too, after the snap grid's
  size: a **second grid** button (four small crosses; pressed while it is
  shown), **-**, its spacing in mm, **+**, `mm`. - / + step through 0.01,
  0.05, 0.1, 0.5, 1, 2, 3, 4, 5, 6, 7 and 8 mm, as the snap grid (a
  user-set spacing steps to the next one) and also switch the second grid on. The toolbar and the
  Grid settings page change the same settings. The saved toolbar button
  lists are cleared once more on the first start
  (`Settings\ToolbarButtons` = 3).
  These are user settings (registry: `GridColour`, `GridWeight`,
  `Grid2Show`, `Grid2Spacing`, `Grid2Colour`, `Grid2Weight`) for all
  designs, not saved in the design file.

Files: `src/ConCadDoc.h/.cpp` (`ZOrderStep`), `src/ConCadView.h/.cpp`
(`OnChar`), `src/GridLook.h` (new), `src/Paint.cpp`, `src/OptionsSheets.h/.cpp`,
`src/ConCad.rc` (`IDD_GRID`, `IDR_POSITION` toolbar), `src/resource.h`,
`src/MainFrm.h/.cpp` (second grid commands), `src/DlgPositionBox.h/.cpp`,
`src/res/gridset.bmp`, `src/ConCad.cpp`, project files.

---

## 72. Align and distribute

Edit -> Align and a new **Align** toolbar (View -> Toolbars -> Align):
Align Left, Centre, Right, Top, Middle, Bottom, and Distribute
Horizontally / Vertically - the button pictures show a green reference
line and the objects as bars.

- The items are the selected components, texts, notes, shapes, images,
  labels, ... and placed modules - a module (any group) is one item with
  the box around all its objects. Wires, buses, cables, junctions,
  no-connects, bus entries and rulers are not items themselves: wires
  attached to a moved item follow it as when it is dragged (with auto
  drag off they stay, as for the mouse).
- Inside a group or module that is open for editing (Edit Group), the
  selected objects are separate items, so its texts etc. can be aligned
  with each other.
- Align: the edges / centres line up with the box around all items (left
  edge with the leftmost, centre with the centre of that box, ...).
  Needs 2 or more items.
- Distribute: the outermost two items stay; the others are moved so the
  gaps between neighbours are equal. Needs 3 or more items.
- With snap to grid on, each move is rounded to whole grid steps so pins
  stay on the grid (centres of objects of different sizes may then be up
  to half a grid step apart).
- One undo step; the objects stay selected.

Files: `src/ConCadDoc.h/.cpp` (`AlignSelection`, `CountAlignItems`),
`src/ConCadView.h/.cpp` (`OnAlign`), `src/MainFrm.h/.cpp` (Align
toolbar), `src/ConCad.rc` (Edit -> Align, View -> Toolbars -> Align,
`IDR_ALIGN`), `src/res/align.bmp` (new), `src/resource.h`.

---

## 73. Selected texts keep their dotted frame when several are selected

One selected text shows a dotted frame with resize handles. With more
than one object selected no handles are drawn (as before), and the
texts lost their frame. Now each selected text, label, bus name and note
gets the dotted frame (without handles) when several objects are
selected.

Files: `src/Paint.cpp`, `src/Context.h/.cpp` (`PaintSelectionFrame`).

---

## 74. Paste into the Tool Options text field

Ctrl+V with the focus in a Tool Options text field (e.g. Text options)
pasted copied objects into the drawing instead of the copied text.

- Copy (Ctrl+C) of objects also puts the text of the copied texts,
  labels, bus names and notes on the clipboard as plain text (as Copy
  Text does). Paste in the drawing still pastes the objects; paste in a
  text field - or another program - gets the text.
- Paste puts text into the field whenever the user is working in it:
  clicked or typed in it since the object was selected, only a caret or
  part of the text selected, or while placing a new text (the text tool).
  Only right after an object was clicked - its name field still has all
  of its text selected, untouched - does Ctrl+V paste objects into the
  drawing, as before.

Files: `src/EditDlg.cpp`, `src/Diag.h`, `src/editbar.cpp`
(`CEditDlg::GetPasteTextField`), `src/ConCadView.cpp`, `src/Menu.cpp`
(`OnEditCopy`).

---

## 75. Line thickness in steps of 0.1

The thickness of lines, polygons, rectangles / ellipses and note frames
(Tool Options) takes decimals: `1.5` or `1,5`, rounded to 0.1, at least
0.1. The unit is unchanged (1 = 0.2 mm when printed).

- On screen thickness 1 (and below) is still a one-pixel hairline;
  other thicknesses scale with the zoom, so 1.5 is drawn between 1 and
  2. Printed, every thickness scales (0.5 is half of 1).
- The text field is no longer rewritten while typing (so `1.` or `0`
  can be finished); text that is not a number counts as 1.
- File format: `<THICKNESS>` stays a whole number (rounded) so older
  builds read the style; a thickness with decimals adds
  `<THICKNESS_EXACT>1.5</THICKNESS_EXACT>` after it, only then. Legacy
  binary styles are read field by field as before.

Files: `src/ListOfStyles.h/.cpp` (`LineStyle::Thickness` is a double,
`ParseThickness` / `FormatThickness`), `src/Context.h/.cpp`
(`SelectPen`), `src/EditDlgLine.cpp`, `src/EditDlgPolygon.cpp`,
`src/EditDlgNoteText.cpp`, `src/DrawLine.cpp`, `src/DrawSquare.cpp`,
`src/Polygon.cpp`, `src/DrawNoteText.cpp`.

---

## 76. Library Organizer lists only the libraries attached in ConCAD

The Library Organizer showed every library in `Documents\ConCAD\library`
next to ConCAD's own, also ones removed from ConCAD (they stay in that
folder), and remembered all of them for the next start.

- The list is ConCAD's library and module library lists. The folder is
  searched only when ConCAD has no lists yet (never run on this PC).
- Libraries opened with *Open...* that ConCAD does not list are still
  remembered between runs (new setting `OpenedOther`; the old `Opened`,
  which kept every library shown, is not read any more).

Files: `tools/LibraryOrganizer/LibraryOrganizer.cs` (`Places.FindLibraries`,
the closing handler).

---

## 77. Align anchor, Ctrl+drag adds to the selection, selected SVG images

- **Align anchor:** the object selected first (click, or Ctrl+click
  with nothing selected) is the anchor; objects added with Ctrl+click or
  Ctrl+drag do not change it. Clicking another of the selected objects
  makes that one the anchor. With 2 or more items selected the anchor
  has a 2 pixel solid frame in the selection colour, and Align
  Left/Centre/Right/Top/Middle/Bottom line the others up with it instead
  of with the outermost item. A plain selection box sets no anchor
  (outermost item as before) - click one of the objects to set it.
  Distribute ignores the anchor. The anchor stays after aligning and is
  dropped when it is unselected.
- **Ctrl+drag** from an empty place starts a selection box that adds to
  the selection, also when one object is selected (and open in Tool
  Options). Before, Ctrl+drag with something selected moved the
  selection.
- **Selected images** (also inside a component): SVG and metafile
  (EMF, e.g. Connectors.TCLib "Connection block") images draw their lines
  in the selection colour, and their fills too except white ones
  (backgrounds), as other selected objects. For a metafile the pens and
  brushes are recoloured while it is played (`EnumEnhMetaFile`); bitmaps
  inside it keep their colours. Hover is unchanged.

Files: `src/ConCadDoc.h/.cpp` (`m_align_anchor`, `SetAlignAnchor`,
`PaintAlignAnchor`, `AlignSelection`), `src/Item.cpp` (anchor click,
`m_add_box`), `src/Object.h`, `src/Context.h/.cpp` (`PaintAnchorFrame`),
`src/Paint.cpp`, `src/SvgTitleBlock.h/.cpp`, `src/ImageSvg.h/.cpp`,
`src/ImageMetafile.h/.cpp`, `src/DrawMetafile.cpp`.

---

## File-format compatibility

All changes are **additive** to the XML `.dsn` format. Files saved by
the modified build remain compatible with prior versions in the
following sense:

- New elements (`<USERTOKEN>`, `<CABLE>`, `<CONNECTOR>`,
  `<TITLEBLOCK_SVG>`, `<GROUP>`, `<MODULEINFO>`, the new `use_color`/`color` attributes on
  `<SYMBOL>`, wires/cables/lines, `<POLYGON>` and rectangles/ellipses,
  `write_protected` on `<TinyCADSheets>`, `type='SVG'` on `<IMAGE>`, `lock` on `<METAFILE>`,
  `<RECTANGLE>` and `<ELLIPSE>`) are emitted only when
  the corresponding feature is in use.
- A pre-existing file with no new elements loads unchanged.
- Saving a file with the new build, then loading it in the new build
  again, round-trips cleanly.

The legacy binary format (`CStream` `Read`/`ReadEx` paths) was not
modified. Tokens, cables, and connector color overrides only exist in
XML-saved files.

---

## Quick test plan after rebuild

1. **Tokens** — set Title to `Hello {Foo}` (Design Details, Design
   tab). `Foo` appears under Variables; give it `bar`, OK. Title block
   (and any `{Foo}` in free Text / Notes) renders `Hello bar`. Save and
   reopen; the value persists. Remove every `{Foo}` reference → it drops
   off the list on next open.
2. **Sheets X of Y** — open a multi-sheet design. Each sheet's title
   block shows `<N> of <total>`. Add a sheet; numbers update.
3. **Shared fields** — set Title on sheet 1, OK; switch to sheet 2 —
   same Title. Repeat for a token.
4. **Cable** — F3, click two pin points; cable renders thicker.
   Run netlist; the two pins share a net. Save, reopen in Notepad,
   look for `<CABLE …/>`.
5. **Connector** — flag a library symbol as connector, place an
   instance, double-click → Color button enabled, pick a color. Other
   instances stay unchanged. Save, reopen — color persists.
6. **SVG title block** — Design Details → Title Block → pick `Simple-A4`
   → OK; the SVG title block renders bottom-right and resolves tokens.
   Save/reopen — still there (inspect `.con` for `<TITLEBLOCK_SVG>`).
   **File → New** — the picker appears; choose `Simple-A4` → the new
   design opens with it. Ctrl+N again — `Simple-A4` is preselected; Cancel
   opens nothing. Tick *Don't ask again* → next Ctrl+N opens directly with
   the remembered block; re-enable under Options → Settings → Drawing.
7. **Drawing defaults** — Options → Settings → Drawing: change wire/cable
   width and cable colour (live update); toggle the new-note Background
   fill / Rounded corners (affects newly placed notes); pick a Component
   label font (labels redraw, size unchanged).
8. **Export as PDF** — set page setup to e.g. A3 Landscape, then
   File → Export as PDF…, choose a path. The resulting PDF page measures
   A3 (420×297 mm) in landscape — one page per sheet, each in its own
   page size/orientation; title blocks resolve tokens and "Sheets N of M".
   Zoom in to confirm lines/text are vector (not rasterised).
9. **Create version** — open/save `Board.con` with Revision `R6`; in
   Design Details pick the `Drawing-Details` title block and fill in
   Description (shown in the panel). File → Create Version…: field shows
   `R6`, type `R7` → "Saved as" shows `Board_R7.con`; Revised by is
   pre-filled; OK with an empty Change description → refused; enter a
   description, OK. Title bar: `Board_R7.con [Write protected]`; the panel
   shows Revised by, Current revision R7 and today's date. Tools, Delete,
   Undo, Save and Design Details are greyed; zoom, print and Export as PDF
   work. Close and reopen — still protected, history intact. File → Edit
   File → `Board-working.con`, editable. Create Version `R8` from it →
   `Board_R8.con`. Creating `R8` again is refused.
10. **Revision history table** — Edit → Revision History: the table
    appears bottom-left on sheet 1 (menu item checked) with one empty row.
    Drag it elsewhere; Undo moves it back. Create Version → one filled row;
    Edit File + Create Version twice more → three rows, growing upwards.
    After a sixth version it shows the newest five. A long change
    description wraps inside its column and makes only its own row taller. Edit → Revision History
    again hides it. Edit `templates/revision.svg` (e.g. the heading) and
    the open design updates. Save, reopen — position, visibility and rows
    are kept.
11. **Modules** — Select a few wires and two placed symbols, Object →
    Create Module…: dialog titled *Store Module*, Library = a `.CCMod`;
    name it `Test module`, Store.
    It appears in the library panel with a preview. Open another design,
    double-click it: the objects follow the mouse, click to drop; the
    symbols draw correctly; title block, grid and colours unchanged. Undo
    removes it. Library → Libraries → Edit the module library: Duplicate
    makes "Copy of Test module"; Properties lets you rename it (Edit is
    step 17).
12. **Groups** — the Object menu exists (Create Group, Ungroup, Edit
    Group, Finish Editing Group, Create Module…) and Special no longer has
    Create Module. Place `Test module`. Click one of its wires: the whole
    module is selected with a dotted frame; drag it — everything moves,
    wires connected from outside stretch. Box-select touching one symbol
    of it selects all of it. Ctrl+R rotates it as one; Delete removes all
    of it; Undo brings it back. Ctrl+C / Ctrl+V gives a second, separate
    group. Double-click it: orange dashed frame; click single parts and
    move/edit them; draw a wire inside — it joins the group. Esc → frame
    gone, it is a block again (including the new wire). Double-click it
    again, then double-click empty space → closed. Right-click → Edit
    Group, then right-click → Finish Editing Group also works. Select a
    few loose wires and a symbol, right-click one of them: Create Group
    and Create Module… are offered; Ctrl+G groups them. Ctrl+Shift+G
    ungroups → parts select individually; **Undo regroups all of them,
    wires included**, and only that step is undone. Save, close, reopen —
    still grouped. Open the saved file in an older ConCAD build: it loads,
    ungrouped.
13. **Component colour** — place any symbol (not marked as connector),
    open its properties: the colour button is enabled; set a colour. Save,
    reopen: colour kept.
14. **Object colours** — Options → Settings → Drawing: *Object colours*
    group with Consat/Factory buttons. Select a symbol, a wire, a cable,
    a filled rectangle and a polygon; right-click one → Colour → Consat:
    all blue, the rectangle's fill unchanged. Object → Colour → Factory:
    red. Custom… → pick green. Undo steps back one colour at a time.
    Default Colour → normal again. Selection highlight still shows while
    selected. Save, reopen — colours kept. Print / Export PDF show them.
15. **Shortcuts** — Ctrl+F flips the selection; Edit → Find… has no
    shortcut shown. Options → Keyboard Shortcuts…: the list shows menu
    commands and toolbar tools; give *Wire* (toolbar) Ctrl+W → Assign;
    assign Ctrl+F to something else → asked whether to move it. OK: the
    menus show the new keys, the keys work. Restart ConCAD: still there.
    Reset All → defaults back.
16. **Module parameters** — draw a small circuit with a text
    `PN: {Partnumber}  Pkg: {Package}`; select it, Create Module…: Name
    `Test2`, Partnumber `P-1`, add a field *Package* = `TO-220`, Store.
    Place `Test2`, click it: Tool Options shows *Module Tool Options* with
    Name, Partnumber, Type, Package; the text shows `PN: P-1  Pkg: TO-220`.
    Change Partnumber to `P-2` → the text updates at once. Add a field
    `Voltage`, type `{Voltage}` into a new text inside the module (Edit
    Group) → shows the value. Undo reverts the panel changes. Copy/paste
    the module: the copy has its own values. Design Details does not list
    Partnumber/Package as variables. Save, reopen — values kept. Ungroup →
    the text now literally reads `PN: P-2 ...`.
17. **Edit a library module** — Library → Libraries → Edit the module
    library; double-click `Test2`: window *Module: Test2* with its objects,
    no title block. Move a symbol, add a wire, Ctrl+S → Store Module
    dialog → Store. Place `Test2` in a design: the change is there. Close
    the module window after another change → asked to save. The sheet-tab
    menu cannot add sheets there.
18. **Library XML** — in the module library window: File → Export
    library: message "Exported 0 symbol(s) and N module(s)"; the .xml has
    `<MODULE>` elements. Create a new empty .CCMod (Module libraries tab), open it,
    Import that .xml: "Imported 0 symbol(s) and N module(s)"; place one
    from there — identical. Export a normal symbol library: symbols count
    matches and re-imports as before.
19. **Autosave** — Options → Settings → Backup: every 1 minute. Open a
    saved design, move something, wait a minute: `<name>.con.autosave`
    appears; Ctrl+S: it disappears. Change again, wait, then end ConCAD
    in Task Manager. Reopen the design: asked about the autosaved changes;
    Yes shows them with the design marked changed. Leave a design open
    unchanged for a minute: no autosave file.
20. **Untitled recovery** — File → New, draw something, wait a minute:
    a file appears in `%APPDATA%\ConCAD\Recovery`. Kill ConCAD, start it:
    asked about 1 unsaved design; Yes opens *Recovered 1* with the
    drawing; Save asks for a name and the recovery file is gone. Close a
    changed untitled design with Don't Save: its recovery file is deleted.
21. **Copy/cut a text** — click a free Text (Tool Options shows its text,
    selected). Ctrl+C, click elsewhere on the sheet, Ctrl+V: a copy of the
    text *object* follows the mouse. Click a label, Ctrl+X: the label is
    removed; Ctrl+V brings it back. Copy some words in Notepad, click a
    text, Ctrl+V: the words are pasted into its field (plain text).
    Click a label, press Delete: the label is deleted (Undo restores it).
    Click a text, click into its field, press Delete: one character of the
    text is deleted, not the object.
22. **Design Details button** — the main toolbar has a new button after
    Print (page with a blue title block); it opens Design Details and is
    greyed on a write-protected version. If the button is missing, the
    toolbar layout saved in the registry wins: right-click the toolbar →
    Customize… → Toolbars → select it → Reset.
23. **Design-Details title block** — Edit → Design Details → Title Block →
    pick `Design-Details` → OK. The panel is headed DESIGN DETAILS, with a
    Customer row between the title and Description. On the Design tab,
    Variables lists `Project_prefix`, `Project_number`, `Customer`,
    `Vehicle_Manufacturer`, `Vehicle_Model`, `QTY`, `Vehicle_Length` and
    `No_of_Doors`; give them values, OK: the title row reads
    `<prefix>_<number> — <Title>`, Customer shows, and the VEHICLE DETAILS
    panel to the left fills in (its row lines continue those of the design
    panel). Create Version fills Revised by, revision and date.
24. *(Obsolete — SPICE was removed, §19.)* **SPICE prologues** — Store Symbol dialog has no priority boxes. On a
    design with a few SPICE symbols, Special → Check Design Rules → Check →
    Design Markers → Generate SPICE Netlist: each
    symbol's prologue/epilogue appears once, in drawing order, the RUN
    node's first/last, and no blank lines from empty prologues.
25. **Empty tokens** — pick the `Design-Details` title block on a design
    with Organisation empty and `Customer` without a value: the panel shows
    `{Organisation}` and `{Customer}`. A free Text `{Author}` with Author
    empty shows `{Author}`. Fill them in → the values show. Before the
    first Create Version, Revised by / date show `{RevisedBy}` / `{Date}`;
    the revision table's empty rows stay blank.
26. **Version** — Help → About shows `ConCAD 0.1.<n> [Test Release]`, the
    splash `Version 0.1.<n>`; Explorer → ConCAD.exe → Properties → Details
    shows File/Product version `0.1.<n>`. After a Release build, NSIS
    produces `ConCAD_0.1.<n>_Test_Release.exe`
    and Programs and Features lists that version.
27. **Unclosed token** — a Note with `{Abc` on one line and `{Def}` on the
    next: Design Details → Design lists `Def` under Variables; giving it a
    value shows in the Note; `{Abc` stays as typed.
28. **Store Module dialog** — select objects, Object → Create Module…: the
    new dialog (Name, list with Reference / Partnumber / Type, Add / Delete,
    small library-file line, Cancel / Store). Store with an empty Name →
    refused. Type `Front camera` as Name and `Camera` as Type: the top
    line shows `Camera - Front camera`; Store → the library panel lists
    `Camera - Front camera` (once), the library window shows `Camera`
    with `Front camera` below. Properties on an old module (e.g.
    `Harness` / `CVC01 Audio harness`): Name `CVC01 Audio harness`, Type
    `Harness`, no `$$SPICE` or placeholder Package rows. Place it: Module Tool Options shows Name
    `Front camera`, Reference, Partnumber, Type (these cannot be deleted or
    renamed); a text `{Type}: {Name}` in the module shows
    `Camera: Front camera`. Edit the module in the library window and
    Save: the dialog shows the same values. Duplicate → `Camera - Copy of
    Front camera`. A module stored before this build still places with its
    old name, and gets empty Partnumber / Type.
29. **Removed features** — the Special menu has Generate Symbol References,
    Create Netlist, Create Parts List and Insert another design as
    symbol; no Check Design Rules. Store Symbol dialog: no SPICE tab, an
    *Attributes* frame instead, and a new symbol gets no Package field;
    store a symbol that had SPICE data and check (Library XML export) the
    `$$SPICE` fields are still there. Edit → Find…: results window titled
    *Find Results* with only Close; clicking a result still shows the item.
30. **Netlist** — Special → Create Netlist…: dialog *Create Netlist*,
    formats TinyCAD and XML only; the file name extension follows the
    format (`.net` / `.net.xml`). TinyCAD: the components, then `NET`
    lines with the connected ref/pins — cables connect like wires. XML
    opens as XML. The choice is remembered. Prefix with sheet number
    works on a multi-sheet design.
31. **Installer, splash, About** — on a PC without ConCAD settings (or a
    fresh Windows user), install and start ConCAD: the splash is aqua and
    teal with the icon; Library → Libraries lists `sample_library` on the
    Symbol libraries tab and `modules` on the Module libraries tab, from
    `Documents\ConCAD\library`; Design Details → Title Block
    lists all three templates. Change a library, reinstall: the change is
    kept. Help → About: "Developer for Current Release: Per Bertilsson",
    no team list.
32. **Log and bug report** — start ConCAD, open a design, use a few menu
    commands and a shortcut, save. `%LOCALAPPDATA%\ConCAD\Logs\` has
    today's log with the start-up information, the commands by name, the
    open and save. Help → Report a Bug…: Send with an empty description →
    refused; with a description → Outlook opens an email to
    per.bertilsson@consat.se with `BugReport-….zip` attached, which holds
    report.txt, logs\ and design\<name>.con (with unsaved changes). End
    ConCAD in Task Manager, start it: asked to send a bug report.
33. **SVG picture** — Edit → Insert picture…, pick an `.svg`: it appears
    at its natural size and stays sharp when zooming in; resize it with
    the handles. Save, close, delete or rename the `.svg` file, reopen the
    design: the picture is still there. Print preview / Export as PDF show
    it. Picking a text file renamed to `.svg` gives "Cannot read this SVG
    file".
34. **Import error** — remove one `</TinyCAD>` line from an exported
    module XML and import it: the message names the module and the line
    with the mismatched tags; nothing is imported from that point. The
    unedited file imports normally.
35. **Module libraries (.CCMod)** — with the previous build's
    `Documents\ConCAD\library\modules.TCLib` attached, start the new
    build: the file is now `modules.CCMod` (log line "Module library …
    renamed"), Library → Libraries shows it on the Module libraries tab
    only, and its modules still place. Module libraries tab → New
    `test.CCMod`; Create Module: the Library list offers `modules` and
    `test`; store into `test`; Create Module again preselects `test`.
    Properties on a module in the library window: the Library list is
    greyed. Copy to on a module lists only module libraries, on a symbol
    only symbol libraries. Import a symbol XML into a module library:
    "N symbol(s) were not imported". Options → Settings → Drawing has no
    Module library any more.
36. **Library Organizer** — close ConCAD, run
    `tools\LibraryOrganizer\LibraryOrganizer.exe`: two libraries side by
    side; move, copy (also Ctrl+drag), delete, edit properties; a `.bak`
    appears on the first change; with ConCAD running the yellow bar shows.
37. **Modules without Reference** — Create Module: the list has two
    columns, Parameter and Value, starting with Partnumber and Type. In
    the Name box press Tab: the Partnumber value is being edited; Tab →
    Type value (the top line follows the Type); Tab → focus on Add.
    Add → a new row with its name being edited; type a name, Tab, a
    value, Shift+Tab back. Esc in a cell restores it. Place it: Module Tool Options has
    Name, Partnumber, Type, no Reference. Open a design saved before with
    a placed module: no empty Reference row. Library Organizer: a module
    shows no Reference box or column. Store Symbol dialog → Add: the new
    field is *Never Show*; in the organizer a new field row on a symbol
    starts as "Never shown".
38. **Ctrl+M, text commands, shortcut search** — select objects, Ctrl+M:
    Store Module opens. Click a text: Ctrl+Shift+C, paste in Notepad →
    its text. Click in the field, select part, Ctrl+Shift+X → only that
    part is cut (and pasteable). Ctrl+Shift+Del → text cleared. Select
    two texts and a label with a frame,
    Ctrl+Shift+C → three lines. Ctrl+C on a text still copies the object.
    Options → Keyboard Shortcuts: type `text` → only the text commands
    (and others containing "text"); type `ctrl+m` → Create Module, selected.
39. **Import SVG** — Edit → Design Details → Title Block → Import SVG… →
    pick an SVG saved by Inkscape with `{Title}` and a `{Something}` text
    and empty page around the drawing. A message lists the crop size and
    the fields; the list now shows it as *name (user)*, selected. OK: the
    block sits flush in the bottom-right corner, `Something` is on the
    Design tab's Variables. In `%APPDATA%\ConCAD\templates\title-blocks`
    the file has no `inkscape:`/`sodipodi:` lines. Import the same file
    again → asked to replace (No → `name-2`). Import a file named
    `Simple-A4.svg` → saved as `Simple-A4-2`. Import a .txt renamed to
    .svg → an error, nothing added.
40. **Organize** — Library → Libraries…: an *Organize* button under Edit.
    Click it: the dialog closes, the Library Organizer opens without the
    yellow "ConCAD is running" bar; ConCAD cannot be clicked meanwhile.
    Move a symbol to another library, *New...* a library and add it to
    ConCAD's list, close the organizer: ConCAD is usable again, the symbol
    panel shows the symbol in its new library, Library → Libraries lists
    the new library. Place a symbol first (so it is under *(recent)*),
    then Organize and close: no crash. With a library window open,
    Organize → message to close it first.
41. **Cable F3 / button** — press F3: the Cable tool starts and the Cable
    button on the Drawing toolbar is pressed (F2: the Wire button instead,
    Cable released). Hover the Cable button: *Cable (F3)* with the
    description *Cable connections (thick wire)*, like *Wire (F2)* / *Wire
    connections*. Options → Keyboard Shortcuts: Cable = F3, Junction has
    none, Shift+F2 unused. Edit → … menus show F3 next to Cable.
42. **Net highlight** — draw two symbols joined by wires with a T, a
    cable to a third pin, and a label `X` on that net; elsewhere (also on
    another sheet) a wire with label `X`. Double-click one wire: all wires and the
    cable of the net glow amber, the label gets a box, pins/junction get
    dots, the unconnected wire on the same sheet does not; the `X` wire on
    this sheet does. (Double-click, not click: a single click only selects
    and shows no highlight.) Double-click the label, the junction, a power
    symbol: the same for their nets. Clicking a symbol shows nothing. Click empty space: the highlight disappears. Drag the wire: no
    highlight while dragging, back after release (updated to the new
    connections). Undo: updated. Print preview / PDF: no highlight.
43. **Consat / Factory wires** — F2, draw a wire: it is in the Consat
    colour (blue by default); F3 → a Consat cable. Shift+F2 / Shift+F3 →
    wire / cable in the Factory colour (red). The Wire / Cable button is
    pressed for both variants. Change the Consat colour in Options →
    Settings → Drawing, F2 again → new colour (old wires keep theirs). Save,
    reopen: colours kept. Object → Colour → Default on a wire → normal
    wire colour. Options → Keyboard Shortcuts lists *Wire (Factory)* =
    Shift+F2 and *Cable (Factory)* = Shift+F3.
44. **Export BoM** — place three modules, two with Partnumber `CON-10`
    and one with `CON-2`, one more without a Partnumber; Design Details:
    Title, Revision, user variables `QTY` = 5 and `Customer`. File →
    Export BoM to Excel… (or the new toolbar button): the dialog says
    "2 part number(s) from 3 placed module(s). 1 module(s) without a
    Partnumber are left out."; the preview shows `BOM_<Title>_<Revision>.xlsx`;
    the folder is the design's. Export: Excel opens the file — header
    filled in, rows `1 CON-2 … 1 5` and `2 CON-10 … 2 10`, totals 3 and 15.
    Export again with the file still open in Excel → replace? Yes → an
    error saying the file is open. A design without modules → message, no
    dialog. Copy `ConCAD-BOM.xlsx` to `%APPDATA%\ConCAD\templates\bom`
    as `Mine.xlsx`: the list shows *Mine (user)*.
45. **Edit revisions** — on a working copy with three history entries
    (`R6`, `R7`, `R8`; Revision `R8`): Design Details → Revisions lists all
    three, newest selected. Edit `R7`: change description to two lines,
    Revised by and date → OK; the list updates; OK → the revision table
    shows the new text. Edit `R8` → rename to `R8b`: Revision on the Design
    tab becomes `R8b`. Rename an entry to `R6` → refused (duplicate); to
    `R_9` → refused. Delete `R8b` → confirm; OK → Revision and Date fall
    back to `R7` and its date, the table loses a row. Cancel the dialog
    after edits → nothing changes. Save, reopen → edits kept.
46. **Copy/paste text in Tool Options** — click a text object: Ctrl+C,
    then Ctrl+V pastes a copy of the object (unchanged). Now drag-select
    part of its text in Tool Options: Ctrl+C, then select another part
    and press Ctrl+V: the text is replaced inside the field and no object is
    pasted. Repeat with Edit → Copy / Edit → Paste and the toolbar buttons.
    Ctrl+X on a selection cuts only the text. With just a caret in the
    field, Ctrl+C copies the object again. Also try a module parameter
    field.
47. **Find Symbol groups** — with at least one symbol library and one
    module library loaded, the Find Symbol panel shows `Symbols (N)` and
    `Modules (M)` in bold, open, with the libraries under them. Type a
    filter that only matches a module: only `Modules` remains, its library
    expanded. Select a symbol, change the filter so it still matches: the
    symbol stays selected. Double-click a module: it is placed. Clear the
    filter: both groups come back.
48. **Design Details Keep / resize / Tab** — File → New → Design Details:
    Keep is ticked for Author and Organisation, Organisation is
    `Consat Telematics AB`. Enter Author `PB`, a Title, tick Keep on Title
    → OK. File → New: Author, Organisation and Title are filled in. Untick
    Title → OK; the next new design has an empty Title. With a title block
    that uses more variables than fit: Tab from Document goes to the
    first variable, and Tab from the last visible one scrolls down. Shift+Tab
    scrolls back up. Tick Keep on a variable, enter a value → OK. A new
    design with the same template shows the value. Drag the dialog border:
    the fields widen and more variable rows show. It can't be made smaller
    than it opens. Switch to Title Block / Revisions: the lists fill the
    page. Open a colleague's design and press OK → your kept Author is
    unchanged.
49. **Find Symbol right-click** — right-click a module in Find Symbol →
    Edit Module: the module opens in an editing window. Save stores it
    back. Right-click a symbol → Edit Symbol opens the symbol editor.
    Right-click a library title → Edit Library opens the library window.
    Right-clicking `Symbols` / `Modules` / `(recent)` shows nothing.
50. **Whole wire colour** — draw a wire with two bends, then right-click
    one segment → Colour → Factory: all three segments turn red. Add a
    branch with a junction in the middle of a straight part. Colour the
    main wire → Consat: the main wire on both sides of the junction
    changes, but the branch does not. Colour the branch: only the branch
    changes. Ctrl+Z restores the whole run in one step. A cable joined to
    a wire end to end: colouring the cable does not change the wire.
51. **Default wire colour / Options → Colours** — press F2 and draw a
    wire: it has the Wire colour from Options → Colours. Do the same with
    F3 for the Cable colour. Change the Wire colour in Options → Colours:
    the new wire changes with it. Shift+F2 draws a red (Factory) wire.
    Options → Colours shows Cable, Consat and Factory. Change Consat →
    OK → Object → Colour → Consat uses the new colour. Defaults → Consat
    blue, Factory red. Options → Settings → Drawing has no colour buttons.
52. **Shortcuts after a text** — assign Ctrl+D to Object → Colour →
    Default Colour. Click a text (its name field gets the caret), then
    click a blue (Consat) cable → Ctrl+D: it gets the default colour.
    In the name field, Ctrl+A selects all and Ctrl+Z
    undoes typing. Press F2 while the text field has the focus: the Wire
    tool starts.
53. **Replace Text** — Edit → Replace Text (or Ctrl+H). Find `GND`,
    Current sheet, all boxes ticked → Find Next: the first GND object
    is selected and centred, and the status line names it. Find Next
    again moves on and wraps at the end. Replace with `0V` → Replace:
    the selected one changes and the next is found. Ctrl+Z restores
    it. Replace All: the status reports the count. Ctrl+Z restores all
    of them at once. Tick Whole word and search `R1`: `R10` is not
    matched. Match case: `gnd` does not match `GND`. Untick Labels:
    labels are skipped. With All sheets, Replace All changes the other
    sheets too, and each sheet's Ctrl+Z restores that sheet. Component
    fields: replace in a Value field; the reference is untouched unless
    Component references is ticked. Fonts and positions stay the same.
54. **Sheet number prefix** — a design with two sheets, some P? and R?
    on each. Special → Generate Symbol References → All References, All
    Sheets, tick Sheet number prefix → OK: sheet 1 has P1-1, P1-2 …, R1-1 …
    and sheet 2 has P2-1 …. The 10th on a sheet is P1-10. Add a new P? on
    sheet 1 → Un-numbered References → it gets the next free number (e.g.
    P1-13). Start at value 5 → numbers continue from P1-5. Reference
    painter (box ticked) on sheet 2: clicked symbols get P2-…. Ctrl+Z
    restores the references of each sheet. Untick the box: numbering is
    as before (P1, P2 … across the design), the painter too.
55. **Field text Up** — click a component → Tool Options → Ref text: Up.
    The reference is drawn vertically, reading upwards. Click on the
    rotated reference and drag it: it moves. A box selection over it
    selects the component. Back to Right: horizontal again, no leftovers
    on screen. Save, reopen: Up is kept. Rotate the component: the
    reference stays Up. Copy/paste the component: the copy has Up too.
    Print / PDF: the reference is vertical. In the field list, click
    the Text column of the value (Right → Up): the value turns upright.
    Click it again: Right. Clicking Show? and Value still works as before.
56. **Component text size** — Options → Settings → Drawing → Size 150 →
    OK: references and parameters of all components get larger, on all
    sheets and in other open designs. Pin names stay the same. Click and
    drag a large reference: the whole text is clickable. Size 60: smaller.
    Up texts (§43) scale too. Restart ConCAD: the size is kept. Print /
    PDF: the texts have the new size. Entering 10 or 500 is refused
    (25–400).
57. **Create Module, click while editing** — select some objects →
    Ctrl+M. Click a parameter's value cell, type something, then click
    another row's value cell, then a name cell, then empty list space.
    No crash. Each typed value is kept.
58. **Create Version shows the table** — hide the table with Edit →
    Revision History (unchecked), then File → Create Version: the saved
    version shows the table with the new row. In a design that never had a
    table, Create Version places one at the bottom-left of sheet 1.
59. **Version numbers** — File → New: Design Details shows Revision 0.1.
    Create Version (0.1) → File → Edit File: the working copy shows
    Revision 0.2 in the title block, and the next Create Version suggests
    0.2.
60. **Module drop-downs** — select some objects → Ctrl+M (Create
    Module). The table starts with Name, Partnumber, Type, and Name's value
    is being edited. Type `Relay A; Relay B`: Name shows `Relay A`, its
    Choices `Relay A; Relay B`, and the top line `Relay A`. Click Type's Value: a drop-down lists the Types already in
    the module libraries. Pick one, or type a new one. In the Choices
    column of an added parameter `Colour`, type `red; blue;; red`. It
    becomes `red; blue`. Store, then place the module: in Tool Options,
    click Colour's value. A drop-down opens with red and blue. Type
    `green`: it is kept. Save the design, reopen it: Colour is still
    green, and the drop-down still offers red and blue. Create Module on
    the placed module: the Choices column still shows `red; blue`.
61. **Exclude from BoM** — place two modules with different Partnumbers.
    Click one → Tool Options: below Partnumber is *Exclude from BoM* with
    a tick box. Tick it. File → Export BoM: only the other Partnumber is
    listed, and the summary says 1 module was excluded. Save, reopen: the
    tick is still there. Space on another row adds no tick box.
62. **Copy/paste in module cells** — click a placed module → Tool Options.
    Click Type's value, select part of it, Ctrl+C. Click Partnumber's value,
    press End (caret only), Ctrl+V: the text is inserted in the cell and
    nothing is pasted in the drawing. Also try a value with choices (the
    drop-down cell) and Edit → Paste from the menu.
63. **Note defaults** — Options → Settings → Drawing: set Border style to
    *No border* (the border colour button greys out), tick Background
    fill and pick light green, OK. Place a
    note: no border, light green fill. Options → Colours: Note fill shows
    the same green. Untick Background fill (the colour button greys out),
    choose Rectangle and a red border colour, OK: the next note is a
    square red box without fill, and Options → Colours shows a red Note line. The
    earlier note is unchanged. Restart ConCAD: the settings are kept.
64. **Show Value when present** — edit a library symbol, add a parameter
    `Tol` = `5%` with Display Method *Show Value when present*, store it.
    Place the symbol: it shows `5%` (not `Tol=5%`). Clear the value in
    Tool Options: the text disappears.
65. **View menu** — open a design: the menu bar reads File, Edit, View,
    Object, … View → Show Grid toggles the grid (tick follows), and it
    stays that way after a restart. View → Grid Settings… opens Options on
    the Grid page. Revision History shows and hides the table, Design
    Details opens the dialog. Toolbars ▸ Position hides and shows the
    position bar. Find Symbol Panel and Status Bar hide and show, and their
    ticks follow. Edit no longer lists Zoom, Design Details or Revision
    History; Options no longer lists Show Position, Snap or Toolbars.
66. **Write-protected version** — File → Create Version, then: File →
    Export BoM to Excel works. Click a text: it is selected but does not
    move when dragged; Tool Options says "(read-only)", part of the text
    can be selected and copied with Ctrl+C but typing, Delete and Ctrl+V do
    nothing, nor do the direction / style buttons. Click a component: click
    a value in its field list, select part of it, Ctrl+C; Show / Up do not
    toggle. Click a module: values copy, Exclude from BoM does not tick.
    Drag a box around several texts, Ctrl+Shift+C, paste into Notepad:
    their texts. The file stays unmodified (no * in the title). Then open
    an editable design: Tool Options is editable again.
67. **File names** — Options → Settings → File Names shows the two default
    patterns; Restore Defaults resets them. File → New, Design Details:
    fill Project_prefix, Document_Type, Project_number; Save suggests
    e.g. `ABC_EL-1234.con`. With them empty Save suggests `Design1.con`.
    File → Export BoM to Excel: the title is "Export BoM", the file name
    starts as `ABC_BoM-1234_0.1`, the list shows every variable with its
    value; double-clicking one inserts it at the caret. Change the pattern
    in Settings: the next export starts with the new one. In Excel the
    Revision reads `0.1` (not `0,1`) and quantities are still numbers.
68. **Check references** - Special -> Check Symbol References on an
    annotated design: "Symbol references OK" with the symbol count. Place a
    new symbol (`U?`) and copy an existing one so a reference is doubled
    (e.g. on another sheet): both are listed with their sheets. Generate
    Symbol References, check again: OK. A two-part package (U1A, U1B) is not
    a duplicate.
69. **Consat theme** - after the upgrade the menu bar is Ocean with white
    text and the toolbars sit in one row under it (your shortcuts are
    kept). Hover a menu title: Turquoise; open it: dark blue. Hover / click
    toolbar buttons: light blue. File → New: draw a wire (Ocean), bus (red),
    label (green), a note (light-blue fill); select something: orange. Open
    an older design: its colours are unchanged. View → Consat Theme off:
    the classic look returns at once and new designs get the classic
    colours; restart keeps the choice. Turn it on again. The splash is a
    light-grey rounded card: indigo ConCAD icon, "ConCAD", a progress bar
    that fills while it shows, the Consat wordmark, version bottom right.
70. **Templates** - open a design with several sheets, filled Design
    Details, variables and a revision history. File → Save as Template…:
    the dialog is in Documents\ConCAD\Templates; save. The open design is
    unchanged. File → New from Template…, pick it: an untitled "<name> 1"
    with all sheets, content and page size, Design Details opens with empty
    fields (Revision 0.1, kept values filled in), variables listed with
    empty values, revision table empty. Save: asks for a .con name. File →
    Open the .cct: the template itself opens (title shows .cct); Save
    writes to it. After installing, double-click a .cct in Explorer: a new
    design from it.
71. **Start dialog** - start ConCAD from the Start menu: the Welcome dialog
    shows New blank design / New from template / Browse / Recent designs.
    Try each: New → title-block choice (if asked), then Design Details;
    Recent → double-click opens it; Close → no design. Ctrl+N: the same
    dialog titled "New Design". Starting by double-clicking a .con opens it
    directly without the dialog.
72. **BoM progress** - File → Export BoM to Excel → Export: an "Exporting
    BoM" window shows the steps and a filling bar, then Excel opens as
    before. Again, and press Cancel (or Esc) quickly: the window closes,
    no file is left, ConCAD is usable. A broken template still gives the
    error message.
73. **Working copy removed** - open a version, File → Edit File (gives
    `Name-working.con`), change something, File → Create Version: the
    new `Name_<ver>.con` is open write-protected and `Name-working.con`
    is gone from the folder (it is in the Recycle Bin). Create Version
    from a plain `Name.con`: `Name.con` stays.
74. **BoM button** - start ConCAD (an install that already had the old
    toolbar): the File toolbar reads New, Open, Save, PDF, BoM | Cut, Copy,
    Paste | Print | Design Details, each with its own icon and tooltip;
    the toolbars are where they were.
75. **Find in modules / variables** - place a module with Partnumber
    123-456; Ctrl+F "123-4": the list shows "Module: <name>, Partnumber:
    123-456" and the marker is on the module. Put a text "{Title}" on a
    sheet; Find a word from the Title: the text is found (also "{Title}"
    itself).
76. **Image size / aspect lock** - Insert an image, click it: Tool
    Options shows Width/Height in mm and "Lock aspect ratio" (ticked).
    Type a width + Enter: the height follows. Drag a corner and a side
    handle: the shape is kept and the fields update. Untick, drag: the
    image stretches. Ctrl+Z undoes a typed size. Save, reopen: the tick is
    kept; an older design's image opens unticked.
77. **SVG box fits the picture** - Open the `CVC-LTE` symbol (SVG in a
    box taller than its aspect ratio): the selection box hugs the drawing
    and clicking just above/below it no longer selects it; the drawing and
    pins have not moved. The lock tick is greyed out for the SVG; drag a
    side handle: the picture scales proportionally.
78. **Dragging connected wires** - Place a module and wire one of its
    pins to a component and another to a label outside it. Box-select all
    of it, grab the selection by clicking on the module and drag: both
    wire ends follow. Draw a few components joined by wires
    with corners, T-joins and several wires meeting at one point. Box-select
    all of it (either direction) and drag it around several times: no
    wire end is left behind. Also: draw a component with wires on its
    pins. Drag a left-to-right box that covers the wires' far ends but
    only part of the component (its pins outside the box), then drag the
    selection: the component moves and the wire ends stay on its pins.
    Repeat with a box touching part of a module: the module moves as a
    block with all its wires. A wire with one end in the box and the
    other end free still stretches.
79. **Rectangle size / aspect lock** - Draw a rectangle, click it: Tool
    Options shows line/fill plus Width/Height (mm) and "Lock aspect ratio"
    (unticked). Type a width + Enter: only the width changes. Tick the
    lock, type a height: the width follows. Drag a corner and a side
    handle: the shape is kept and the fields update. Same for an ellipse.
    Ctrl+Z undoes a typed size. Save, reopen: the tick is kept. A polygon
    does not show the size fields. Images still work as before (test 76),
    and an SVG's lock tick is still greyed out.
80. **Library search** - Library → Edit a symbol library: a Search box is
    above the list. Type part of a name: the list filters as you type and
    the count shows "n of m". Type a value that is only in a field (e.g. a
    part number): the symbol is found. Two words: only symbols holding
    both. Edit a found symbol (double-click), store it: the list keeps the
    search. Esc clears; Ctrl+F in the list returns to the box; typing
    "Delete"/letters in the box does not delete or trigger shortcuts.
    Repeat with a module library (.CCMod): search a module parameter
    value.
81. **Library leftovers** - Edit a symbol or module in a library and
    store it a few times: the library file does not grow with each store
    and the entry still opens and places correctly. Libraries dialog ->
    Cleanup on an older library: it shrinks and all its entries still
    open.
82. **Link tick boxes** - Ctrl+M (Create Module): the list has a Link
    column, Name and Partnumber ticked. Name choices `A; B; C`,
    Partnumber `1; 2; 3`, add parameter Size with choices `S; M; L` and
    tick it. Pick Name `B`: Partnumber `2`, Size `M`. Pick Size `L`:
    Name `C`, Partnumber `3`. Untick Size, pick Name `A`: Size stays.
    Store, edit the module again: the ticks are kept. Place it: Tool
    Options links the same way. Save/reopen the design: still linked.
    An older module (stored before) opens with Name + Partnumber ticked.
83. **Grid - / +** - start ConCAD: the position toolbar reads
    `- 2.0 + mm`. Click - : 1.0, 0.5, 0.1, 0.05, 0.01 (then - is greyed);
    + goes 2.0, 3.0, 4.0 ... 8.0 (then + is greyed). The
    dots on the sheet follow (hidden when too dense at the zoom).
    Options -> Grid -> user set 1.2 mm: toolbar shows 1.2, + goes to
    2.0, - to 0.5. Switch to inches: thousandths as before.
    Ctrl+G still cycles.
84. **Title / Tool Options** - the title bar reads `ConCAD 0.1.<build>`.
    Click a component, a module, a wire, a label, a rectangle: the Tool
    Options title reads Component / Module / Wire / Label / Rectangle
    options; click empty space: Tool options. Library -> Edit a library:
    the Tool Options window disappears; switch back to the design: it
    returns.
85. **Copy in dialogs** - Ctrl+M (Store Module): in the Value cell,
    select text, Ctrl+C, move to another cell, Ctrl+V: it is pasted.
    Ctrl+X cuts. Same in File -> Design Details text fields. In the
    drawing, Ctrl+C / Ctrl+V still copy and paste objects.
86. **Repeat module / {No}** - store a module with a text `W{No}`. Place
    it: after the click another copy follows the mouse; click twice more,
    then Esc. The texts read W01, W02, W03 and Tool Options shows No 01,
    02, 03. A net label `Wire{No}` in the module reads Wire01, Wire02,
    Wire03 and the netlist has those three nets. Place it again: W04
    follows. On another sheet: W05. A module without {No} has no No
    parameter. Ctrl+Z removes the copies one by one. Save, reopen, place
    again: continues after the highest.
87. **Arrow keys / rulers** - select a component with wires attached,
    press Right 3 times: it moves 3 grid steps, the wires follow; Ctrl+Z
    puts it back. Select several objects: the arrows move them together.
    Place a horizontal ruler, draw a wire exactly on it: clicking the wire
    selects the wire and the wire is drawn over the ruler; clicking the
    ruler away from the wire selects the ruler.
88. **Z-order / second grid** - draw two overlapping filled rectangles,
    select the lower one, press +: it is drawn over the other; - puts it
    back under; Ctrl+Z undoes a step. + on an object that overlaps
    nothing above it does nothing. Options -> Settings -> Grid: set the
    grid colour to red, weight 2: the dots are red and bigger. Tick the
    second grid, spacing 10 mm, colour blue: blue crosses every 10 mm,
    snapping still on the normal grid. Restart: settings kept. Toolbar:
    after `- 2.0 + mm` comes `[#] - 10.0 + mm`; [#] hides / shows the
    crosses, - / + step through the same sizes as the snap grid; the Grid page
    shows the same values afterwards.
89. **Align / distribute** - the Align toolbar is shown next to the
    Position toolbar (else View -> Toolbars -> Align). Place three
    components at different heights with wires to them, select the three
    (Ctrl+click): Align Top lines their tops up, the wires follow; Ctrl+Z
    puts them back. Align Centre, Right, Middle, Bottom likewise. Spread
    them unevenly, Distribute Horizontally: equal gaps, the outer two
    stay. Select a module and a component: they align as two items. The
    buttons are grey with fewer than 2 (distribute: 3) items selected.
90. **Text frames** - click a text: dotted frame with handles. Ctrl+click
    a second text (or drag a box around three texts): each has a dotted
    frame, no handles. Click empty space: the frames go.
91. **Paste into the text field** - click a text, Ctrl+C. Choose the
    Text tool, Ctrl+V: the copied text is pasted into the Text field (not
    the object into the drawing). Click another text, click into its
    Text field, Ctrl+A, Ctrl+V: the text is replaced. Click a text and
    press Ctrl+V at once: the copied object is pasted into the drawing.
    Paste in Notepad after Ctrl+C on a text: its text.
92. **Line thickness 0.1 steps** - Line tool, Thickness `2.5`: draw a
    line next to ones with 2 and 3; zoom in: it lies between them. Type
    `1,5` (comma): accepted. Save, reopen: still 2.5 / 1.5 (Tool Options
    shows `2.5`). The file has `<THICKNESS>3</THICKNESS>` +
    `<THICKNESS_EXACT>2.5</THICKNESS_EXACT>`; a style of 2 has no
    THICKNESS_EXACT. Rectangle, polygon and note frames likewise.
93. **Organizer list** - remove a library in Library Setup (the file
    stays in `Documents\ConCAD\library`), click Organize: it is not in
    the list. Open it with *Open...*, close and start the Organizer again:
    it is listed (remembered). Attach it again in ConCAD: listed as before.
94. **Align anchor / Ctrl+drag / images** - drag a box round three texts
    of different widths: Align Right lines them up with the rightmost.
    Click the middle one (thick frame), Align Left: the others line up
    with its left edge; Ctrl+Z. Click a text in the middle, Ctrl+click
    two others: the first has the frame, Align Left lines up with it.
    Click one text, then Ctrl+drag a box round two others: all three
    selected (nothing moved), the first is the anchor. Select a
    "Connection block" (Connectors) and a component with an SVG image:
    lines and coloured fills turn the selection colour; white stays
    white. Open a group (Edit Group),
    select two of its texts: Align is enabled.
