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
| `playlist_view_paint.cpp` | Rows, cells, group headers, labels, colours, pinned headers, tooltips, column titles |
| `playlist_view_rating.cpp` | Star and heart cells: drawing, hover, the pop, writing ratings |
| `playlist_view_scroll.cpp` | Smooth wheel scrolling, the saved scroll position |
| `playlist_view_dragdrop.cpp` | Drag and drop inside the panel and from Explorer |
| `playlist_view_settings.cpp` | Fonts and applying the view settings |

`playlist_view_internal.h` holds the includes and the few constants and helpers that several of these files share. A constant or helper used by one file stays in that file.

## SDK and libPPUI traps already hit

- `ui_element_config_builder << const char*` writes a bool, not the text. Use `write_string` (`panel.cpp`).
- libPPUI's `RunDragDrop` gets its start point in list coordinates (`PointClientToAbs`), not client coordinates.
- libPPUI `BlendColor(a, b, percent)`: `percent` is the share of `b`.
- `ReloadData` forgets every row height; libPPUI measures again only near the view, so the scroll position jumps. Avoid it for a height change.
- `win32_auto_mnemonics` clears the grayed state of submenu items. Gray them after calling it (`track_menu.cpp`).
- The column header is hidden (`HDM_LAYOUT` returns FALSE in `HeaderProc`), never destroyed: it holds the column widths and order.
- The SDK says not to use `imageLoaderLite` in new code; covers load through WIC (`cover_cache.cpp`).
