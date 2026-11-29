# controls

- foobar2000's dark mode hooks swap a dialog's Windows list view for foobar2000's own list, which reports no drag (`LVN_BEGINDRAG`). Attach `CheckedList` after the hooks are added, and watch the mouse on the list itself (`checked_list.h`, `view/info_lines_popup.cpp`).
