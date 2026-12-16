# Licensing

| Part | From | Licence |
|---|---|---|
| `app/` (the engine, the screens, the ROM loader, the tools, the tests, the page) | Conte Audio Lab | GPL-3.0-only ([LICENSE](LICENSE)) |
| `app/app.h`, `app/fm1.toml`, `app/words.tsv`: their layout | fm1-base's template | MPL-2.0 (base/LICENSE) |
| `app/web/fonts/` (Barlow, Barlow Semi Condensed) | The Barlow Project Authors, by way of fm1-base | SIL Open Font License 1.1 (`app/web/fonts/OFL.txt`) |
| `base/` (a submodule) | [fm1-base](https://github.com/charlesvestal/fm1-base), with [felucca-bsp](https://github.com/hugelton/felucca-bsp) in `base/bsp/` | MPL-2.0 and the licences in `base/LICENSING.md` |
| `.github/workflows/release.yml` | fm1-base's template | MPL-2.0 |
| `scripts/hooks/pre-commit` | conte-templates | GPL-3.0-only here |

The firmware package (`.fwsc`) links the app with fm1-base and felucca-bsp; fm1-base's build writes every part's
licence text into it.

No Korg data is in this repository or in its packages: the DW-8000's ROMs, factory programs and recordings are the
player's own, loaded into the FM-1 from the page. The engine's references to `eg.py`, `dwgs.py`, `njm2069.py`,
`rea.md` and `ui-reference.md` name the author's unpublished research notes on the DW-8000 (app/README.md).
