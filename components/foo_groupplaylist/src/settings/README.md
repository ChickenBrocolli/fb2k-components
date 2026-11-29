# settings

- A `ViewSettings` setting is added only in `view_settings_fields.h`, with a new key and a new number. Never reuse or renumber one: settings saved by earlier versions, and files they exported, would read wrong. The unit tests catch a setting left out of the list.
- `preferences_pages.h` only declares what the Preferences pages offer; they live in `preferences/`. It sits here so `view/` can call them without including a folder above it.
- The panel state saved by `view/panel.cpp` is versioned separately: add a part after the last one and raise the version.
