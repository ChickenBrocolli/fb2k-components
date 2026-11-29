# language

- Show interface text through `Tr()` / `TrW()`, or end the code line with `// ui-text`, and give it a Korean entry in `ui_text.h`. Dialog texts in the `.rc` need one too.
- `tools/check-ui-text.ps1` lists the texts with no Korean entry; the build script stops on them.
