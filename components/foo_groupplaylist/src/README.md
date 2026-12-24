# src

Each folder includes only the folders below it. `tools/check-layers.ps1` checks this, and `tools/run-tests.ps1` runs it.
Includes name the folder: `#include "columns/column_def.h"`.

| Layer | Folder | What it holds |
|---|---|---|
| 7 | `preferences/` | The Preferences pages, settings export and import |
| 6 | `preset_editor/` | The group preset editor the Groups page opens, its line model and preview, and the pattern helpers (field menu, preview text) the Columns page shares |
| 5 | `view/` | The panel: the list control (`playlist_view*`), its UI element, covers, the track menu |
| 4 | `ratings/` | Where ratings and likes are kept, and how a rating cell is drawn and hit |
| 4 | `language/` | The Korean interface texts and `Tr()`, the field names in the current language |
| 4 | `controls/` | Small dialog controls, and the base of the windows the component paints itself (`CanvasPane`, `ui_kit`) |
| 3 | `columns/` | Column definitions, widths, drag and sort rules |
| 3 | `groups/` | Group presets, the group model, info lines |
| 3 | `settings/` | `ViewSettings` and its rules, scroll presets, the declarations of the Preferences pages |
| 2 | `text/` | Text drawing with DirectWrite, emoji, text parts, the field list |
| 2 | `scrolling/` | Smooth wheel scrolling, and scrolling while something is dragged near an edge |
| 1 | `common/` | Tiny helpers with no dependencies |

Right in `src`: `component.cpp` (registers the component), `stdafx.h`, `resource.h`, the `.rc` and the project.

Most headers below `view/` are plain logic with no foobar2000 SDK, tested in `../tests` without foobar2000. Put new logic there when it needs no window. Folders with rules of their own have a README.

`components/` is published as it is (`tools/publish.ps1`). No personal paths or names here.
