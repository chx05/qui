# Working on qui

Header-only C++20 UI library built on raylib. `qui.hpp` is the public umbrella.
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

## Fields, dialogs and invoice demo

- `widgets/text_box.hpp` handles layout, cursor and selection. `widgets/detail/text_edit.hpp` validates the proposed UTF-8 string before replacing text. Set `TextBoxOptions::validator` for custom rules.
- `widgets/unit_box.hpp` takes a trailing `Label` and right-aligns the input. `widgets/currency_box.hpp` adds decimal and sign rules, `set_value()` and an optional numeric `value()`.
- `widgets/modal.hpp` provides `Modal` and `ConfirmModal`. Render them after the page body and before deferred dropdowns. Pass a persistent component or a local layout borrowing persistent controls. `widgets/notice_modal.hpp` shares their surface drawing code.
- Use `Profile::Neutral` in `ButtonOptions` for outlined actions such as Cancel. In a stretched form, wrap a fixed-width footer button in `VerticalList({ .align = Align::End }, done)` to keep it right-aligned.
- In the repository root, `demo/invoice_card.hpp` defines the record and menu. `demo/invoices_view.hpp` owns the rows, routes menu actions and renders both dialogs. `demo/invoice_editor.hpp` builds the edit form. `Demo.cpp` supplies the customer and service lists.
- `tests/smoke.cpp` covers validation and invoice totals. `tests/context_menu.cpp` simulates pointer, paste and Escape input for dropdowns and dialogs.

## Edit and verify

- Include direct dependencies in each header. Keep definitions inline. Add public headers to `qui.hpp` and register new files in `qui.vcxproj` and its filters.
- Maximize code reusability, this is intended to be a flexible, richful and simple-to-use library, and for the same reason avoid member privateness.
- Make preferences/clarifying questions if any.
- Keep this document updated with future code changes, be specific so the next agent will spend less tokens searching for stuff.
- `make_child` borrows lvalues and owns rvalues. Keep borrowed components alive.
- Restore NuGet packages from `packages.config`. In x64 Visual Studio Developer PowerShell, run `.\tests\check.ps1` for isolated headers and headless tests, then `msbuild qui.vcxproj /p:Platform=x64 /p:Configuration=Release` for the demo.
