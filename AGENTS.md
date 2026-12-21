# Working on qui

Header-only C++20 UI library built on raylib. `Lib.hpp` is the public umbrella.
`Demo.cpp` shows usage. Run the demo from the repository root so it finds the fonts.

## Find the relevant code

Start with `rg -n 'struct TextBox\b' include/qui` or open the matching snake_case file.
Paths below are relative to `include/qui/`.

| Directory | Responsibility |
| --- | --- |
| `core/` | `component.hpp` defines ownership and layout contracts. `context.hpp` holds `g_ctx`. See `input.hpp` for focus and interaction, `style.hpp` and `theme.hpp` for appearance. |
| `layout/` | Lists, grids, scrolling, spacers and split rows. |
| `widgets/` | Controls and their options. `detail/` contains text editing and the tab dropdown. |
| `app/` | App lifecycle, scene transitions, windows and traffic lights. |
| `backend/` | `qui::detail` rendering, fonts, clipping, DPI and native input. `state.hpp` holds `g_bk`. Windows-specific helpers live in `win32/`. |

Search `Lucide.hpp` for individual icons. Regenerate it from `Lucide.json` with
`gen_icons_header.py` only when changing the icon set.

## Edit and verify

- Include direct dependencies in each header. Keep definitions inline. Add public headers to `Lib.hpp` and register new files in `qui.vcxproj` and its filters.
- `make_child` borrows lvalues and owns rvalues. Keep borrowed components alive.
- Restore NuGet packages from `packages.config`. In x64 Visual Studio Developer PowerShell, run `.\tests\check.ps1` for isolated headers and headless tests, then `msbuild qui.vcxproj /p:Platform=x64 /p:Configuration=Release` for the demo.
