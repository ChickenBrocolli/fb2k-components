# view

`PlaylistView` (`playlist_view.h`) is the panel's list control, built on libPPUI's `CListControlWithSelectionBase`. Almost every visible change passes through it.

Its member functions are spread over several files by topic:

| File | What it defines |
|---|---|
| `playlist_view.cpp` | Construction, attaching to the playlist, playlist callbacks, focus and selection, keys, copy and paste |
| `playlist_view_columns.cpp` | Custom columns, showing and hiding columns, the column layout, columns per playlist |
| `playlist_view_column_widths.cpp` | Auto-size, dragging a column edge, fitting a column to its content |
| `playlist_view_column_drag.cpp` | Moving a column by its title, Ctrl+Z for columns, column and width animations |
| `playlist_view_sort.cpp` | Sorting by a column title click, the sort arrow |
| `playlist_view_groups.cpp` | Presets, building the groups, info lines, album and section summaries |
| `playlist_view_covers.cpp` | Cover clicks, drags and wheel, loading and drawing covers and their info lines, the cover size |
| `playlist_view_cover_flow.cpp` | A cut info line showing its whole value under a resting pointer |
| `playlist_view_paint.cpp` | Rows, cells, group headers, labels, colours, pinned headers |
| `playlist_view_titles.cpp` | Drawing the column titles, also while a column moves |
| `playlist_view_tips.cpp` | The tooltips over text that does not fit |
| `playlist_view_rating.cpp` | Star and heart cells: drawing, hover, the pop, writing ratings |
| `playlist_view_scroll.cpp` | Smooth wheel scrolling, the saved scroll position |
| `playlist_view_dragdrop.cpp` | Drag and drop inside the panel, between panels and from Explorer |
| `playlist_view_settings.cpp` | Fonts and taking new view settings |

`panels.h` declares what the Preferences pages and the preset editor ask of all open panels at once, such as showing new settings or presets, and `panels.cpp` tells each panel. Those pages include `panels.h`, never `playlist_view.h`.

`playlist_view_internal.h` holds the includes and the few constants and helpers that several of these files share. A constant or helper used by one file stays in that file.

## SDK and libPPUI traps already hit

- `ui_element_config_builder << const char*` writes a bool, not the text. Use `write_string` (`panel.cpp`).
- libPPUI's `RunDragDrop` gets its start point in list coordinates (`PointClientToAbs`), not client coordinates.
- libPPUI's list assumes one playlist and one track per row: it takes any release of its own drag inside the list for a reorder and places a drop by rows alone. The panel has headers and label rows, and the playlist tabs switch playlists while a drag hovers over them. Where a drop lands, whether it moves or copies, the line and the cursor are all decided by `DropAt` in `panel_drop.h`; the list control's hooks only gather facts for it.
- libPPUI `BlendColor(a, b, percent)`: `percent` is the share of `b`.
- `ReloadData` forgets every row height; libPPUI measures again only near the view, so the scroll position jumps. Avoid it for a height change.
- `win32_auto_mnemonics` clears the grayed state of submenu items. Gray them after calling it (`track_menu.cpp`).
- The column header is hidden (`HDM_LAYOUT` returns FALSE in `HeaderProc`), never destroyed: it holds the column widths and order.
- The SDK says not to use `imageLoaderLite` in new code; covers load through WIC (`cover_cache.cpp`).
