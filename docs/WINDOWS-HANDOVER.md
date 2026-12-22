# Windows handover

For the agent, or person, who takes over on **Windows**. The plugin is complete and tested on
macOS. On Windows it builds and passes the automated checks of section 2.
The checks by hand in section 3 are open. [Section 6](#6-done-means) has the state.

Read first: [AGENTS.md](../AGENTS.md) and [SKILL.md](../SKILL.md) for the repository's rules, then
[DESIGN/docs/SPEC.md](../DESIGN/docs/SPEC.md) ("Editor", "Pitfalls", "Acceptance tests") as needed.

## Ground rules

- Do not run the **Build** release workflow, create releases or tags, or touch credentials or the
  signing policy. Each needs the owner's explicit approval.
- Never edit `.github/workflows/{bump-version,test,release}.yml` by hand. They are generated:
  `python scripts/generate_plugin_pipeline.py --config .github/plugin-pipeline.json --output . --check`.
- Work on a branch. Commit or push only when the owner asks.
- `DESIGN/` is the original design. Do not change it. The working copies are `contracts/` and `Draw/`.
- After changing shared code (`Draw/src/core`, `render`, `ui`, `PluginArea.cpp`, `SdkHost.cpp`),
  say in the pull request that macOS must be tested again. You cannot run its form tests.
- The 4DX may import system DLLs only. Load anything else at run time, as `HostWin.cpp` does with
  `winspool.drv`.

## 1. Build

**The build works** since 23 December 2026, on Windows 11 with Visual Studio 2022 (ClangCL 19.1.5).
What it needed after the [first attempt](https://github.com/miyako/4d-plugin-4D-Draw/actions/runs/51153172994):

- ICU's own folder in the include paths (`cmake/Skia.cmake`), and `<algorithm>` in two files of `src/plugin`.
- ICU names: the Skia archive builds ICU with the suffix `_skiko`, not `_74`. `Icu_win.cpp` sets the macros.
- ICU data: Skia's `SkLoadICU()` accepts only a file `icudtl.dat` beside the program. `Icu_win.cpp`
  replaces that function and loads the embedded resource.
- LF line endings for files that are compared byte for byte (`.gitattributes`).
- White paper under printed pixels: GDI ignores alpha, so prints had a black background. `gui_print`
  does not notice this. Look at the PDF.

You need Visual Studio 2022 with **C++ Clang tools for Windows** (ClangCL), CMake 3.21 or later,
Git, Python 3.12 or later and 4D 21 LTS (tested here with 21.3).

```powershell
git clone --branch draw-pdf https://github.com/miyako/4d-plugin-4D-Draw.git
cd 4d-plugin-4D-Draw
git submodule update --init --recursive
./tools/build-windows.ps1
```

or

```powershell
cmake -S Draw -B Draw/build -A x64
cmake --build Draw/build --config Release --parallel
```

The result is `Draw/Draw-test/Plugins/Draw/Contents/Windows64/Draw.4DX`. Configuration
downloads the pinned Skia archive and checks its SHA-256. Set `SKIA_ARCHIVE_DIR` to build offline.

Look here first if the build fails:

| Suspect | Where | Why |
|:--|:--|:--|
| Compiler errors | `Draw/src/plugin/HostWin.cpp`, `Draw/src/render/Icu_win.cpp`, `Draw/src/cli/Files.cpp`, `wmain` in `cli/main.cpp` | The only code never seen by a compiler |
| ICU data | `Draw/cmake/icu.rc.in`, `DRAW_ICU_DATA` in `cmake/Skia.cmake` | `icudtl.dat` is embedded as the resource `ICUDTL` and given to ICU before the first text call. Without it text has no line breaks, or the first text call fails |
| Linker map | `linkmap.rsp`, `cmake/CollectMap.cmake` | The Visual Studio generator drops a literal `/MAP` with ClangCL |
| Long string literals | `StringsData.inc` | Split at 8 KiB for MSVC's limit |
| C runtime | `CMAKE_MSVC_RUNTIME_LIBRARY` | Must be `/MT` in every configuration, like the Skia archive |

## 2. Automated checks

```powershell
ctest --test-dir Draw/build -C Release --output-on-failure
python tools/run_4d_tests.py --engine "C:\Program Files\4D\<version>\tool4d\tool4d.exe"
python tools/run_gui_tests.py --engine "C:\Program Files\4D\<version>\4D\4D.exe" --keep gui-results
```

| Command | Expected |
|:--|:--|
| `ctest` | `draw_tests`, `conformance_core` (72 requests), `sources`, `dialogs`, `test_methods`, `cli`, `contract`, `link_closure` |
| `run_4d_tests.py` | One `ok` line per test, then `PASS` |
| `run_4d_tests.py test_component_compile` | `PASS`: DrawKit compiles. Run it first: a compiled project cannot load DrawKit before that |
| `run_4d_tests.py test_compile`, then `run_4d_tests.py --compiled` | `PASS` both times. The second runs eight preemptive processes |
| `run_gui_tests.py` | `ok` for `gui_form`, `gui_ime`, `gui_template`, `gui_record`, `gui_full`, `gui_window`, `gui_print` |

Run one 4D at a time. Two of them on the same project fight over its `DerivedData`.

`run_gui_tests.py` needs 4D in front: `POST CLICK` and `POST KEY` go to the front application. If
`selected` is `[0, 0]` and there are few events, the clicks never arrived. Run the test again
before looking for a bug. A test that does not end is usually showing a dialog.

Environment variables for unattended runs:

| Variable | Effect |
|:--|:--|
| `DR_TRACE=1` | Area events, drawing and field errors on stderr. 4D is a windowed program, so stderr may go nowhere when you start it yourself. `run_gui_tests.py` redirects it to `<test>.trace.txt` |
| `DR_IME_TEST=1` | Types `a`, `b`, then composes にほん and commits 日本. On Windows it drives the subclassed window procedure in `HostWin.cpp` (`Script`, `testTick`) |
| `DR_FILE` | Answers for the open and save dialogs, separated by <code>&#124;</code>. Empty means Cancel |
| `DR_PAGE_SETUP=1` | Accepts 4D's page setup without its dialog |

## 3. What to check in particular

### Drawing (tests H1, H2, H11)

`present()` in `HostWin.cpp` draws the pixels into 4D's device context. Run `gui_form` at **100%,
150% and 200%** scaling and look at the screenshots and at the screen. The area must be in place,
the right way up, clipped and sharp. `backingScale()` reads the device context's transform and
falls back to `LOGPIXELSX / 96`. Then drag the window to a display of another scale, and repeat in
a project that uses Fluent UI. Dark appearance comes from `AppsUseLightTheme`.

### Japanese input (T4, T5)

`gui_ime` must give `Heab日本llo`. Then by hand with the Microsoft IME, in the text tool: type
`nihon`, convert, commit. The composition shows underlined at the caret, with the candidate window
beside it. Escape cancels it. The composition never enters the document, and one undo removes the
committed text. Close the form while composing: no crash, and the host window works normally (the
window procedure is restored).

### Printing (H9)

- 4D refuses the PDF destination (3) on Windows. The tests use the **Microsoft Print to PDF**
  printer with the file destination (2); see `pdf_destination_set`.
- A plug-in area on a printed form needs `SET PRINT OPTION(Legacy printing layer option; 1)`.
  4D's default printing layer never asks the area to draw. `gui_print` sets it.
- `print()` renders at 300 dpi or more, on the printer 4D has chosen. macOS prints vectors. In
  `gui_print.pdf` the rectangle, oval and text must be at the right place and size.
- By hand, on a real printer: `DR PRINT(area; 1; 1)`; cancel the dialog (error 55); Page Setup;
  a print merge.

### The rest by hand

- Edit menu and Tab order (H5); every menu by keyboard, in all five languages (H12).
- Copy to another program and paste from one: PNG and SVG, and 4D Draw's own objects.
- A template saved on 4D Server and opened by a client (H10). This is **not tested on macOS either**.
- A clean Windows computer without Visual Studio (B3): text must lay out, which proves the ICU data
  is found.
- Speed targets: `draw_tests speed` prints them.

## 4. Facts learned on macOS

- `Open external window` no longer exists in 4D 21. It is `_O_Open external window` and answers
  error 33. This settles the design's question D1: `cs.Draw.Window` in DrawKit replaces it.
- An area in a form starts with event 602 (`eAE_InitAdvancedProperties`), not 16. Read its
  properties directly from `fMessage`: `PA_GetPluginProperties` marks the event as handled, and 4D
  then sends the area no mouse events.
- 4D does not always send the mouse up. `PluginArea.cpp` asks the system whether the button is
  still down.
- Printing a form makes a second instance of the area, with `fPrintingMode` set. The form needs
  marker positions, or its detail band is 0 pt high.
- `PA_ExecuteObjectMethod` in the SDK leaves a byte of two variables unset, and 4D crashes at
  random. `callObject()` in `SdkHost.cpp` makes the same call with cleared variables.
- tool4d reports 0 × 0 for every SVG picture, even a one-line file. 4D itself measures them.
- Writing a field needs a data file (error 4004 with `--dataless`), so `run_4d_tests.py` makes one.
- Under 300 × 150 pt the area shows a button that opens the full window. That is by design.
- A new area starts from the default area (-1), including anything drawn there.

## 5. Where things are

| Part | Files |
|:--|:--|
| Windows: drawing, printing, clipboard, input method | `Draw/src/plugin/HostWin.cpp` (macOS: `HostMac.mm`; interface: `Adapter.h`) |
| Area events, autosave, templates, full window | `Draw/src/plugin/PluginArea.cpp` |
| Arguments of the 152 commands | `Draw/src/plugin/Marshal.cpp`, generated table `Draw/src/core/Tables.inc` |
| 4D calls | `Draw/src/plugin/SdkHost.cpp` |
| Commands and drawing model, without 4D | `Draw/src/core` |
| PNG, PDF, SVG, text layout | `Draw/src/render` |
| Editor | `Draw/src/ui` |
| 4D tests | `Draw/Draw-test/Project/Sources/Methods/{test_*,gui_*}` |

The same requests run outside 4D: `drawctl exec --check --input Draw/tests/conformance/conformance-core.jsonl`.
A `drawctl` that works while the plugin does not points at `Draw/src/plugin`.

## 6. Done means

- [x] The build has no errors, and `link_closure` lists only declared components.
- [x] `dumpbin /dependents` shows system DLLs only: no `VCRUNTIME`, `MSVCP` or `api-ms-win-crt`.
- [x] All automated checks of section 2 pass, interpreted and compiled (4D 21.2, not 21.3).
- [ ] `gui_form` looks right at 100%, 150% and 200%. Done at 200% only.
- [ ] Japanese input checked by hand.
- [ ] Printing checked with Microsoft Print to PDF and with a real printer. Done to PDF only.
- [ ] Hand checks H2, H5, H10 and H12 done, or listed as open with the reason.
- [x] The Windows lines of `docs/STATUS.md` updated with the Windows version, scaling and printer.

- [x] Samples use `Arial`. `Helvetica` is not installed on Windows, so `DR Font number("Helvetica")`
      gives error 3 there. Use fonts in samples and tests that both systems have.

Report anything you could not do. A build that succeeds is not a test that passed.

## Added after this was written

- `Samples/DrawTutorial`: run `tutorial_check` in tool4d and `tutorial_form_check` in 4D. Its README has the commands.
- `test_manual` and `test_migration` run as part of `test_all`.
- The words "in preparation" are gone from the site, the brochures and the READMEs, because the Windows build passed.

## 7. Styles, connectors and live data

Branch `draw-1.1.0` adds two commands, file version 2, a connector tool and three panels. It was written and tested on
macOS, then built and checked on Windows on 23 December 2026 (4D 21.2, 200%, ARM computer with x64 emulation).

- [x] It builds without changes, and all checks of section 2 pass, interpreted and compiled.
- [x] Tutorial: 32 steps in tool4d, 33 in 4D.
- [x] `lesson11_styles` on Microsoft Print to PDF: shadows and see-through fills sit on white paper.
- [x] **Styles**, **Data** and **Connector** in all five languages, rendered with `drawctl`: no cut-off text.
- [x] A line follows a dragged box, in `drawctl` at 200%: 5.5 ms for each move with two boxes.
- [ ] The same drag by hand, in a 4D form.
- [ ] Speed goal of 33 ms for 1,000 objects. `draw_tests drawing_speed` took 58 ms for cards, 65 ms for oval cards,
      32 ms for glass and 35 ms for oval glass; classic and flat took 6 to 22 ms. The computer emulates x64: measure on a real one.

Found and fixed on the way:

- `drawctl exec` without `--root` refused every new file with a relative path (error -54), so `tools/render_images.py`
  could not work on Windows. See `inside()` in `cli/Files.cpp`.
- The Build and Test workflow runs tool4d with `--dataless`. `test_all` now skips what needs a record there:
  `test_records`, `test_references`, `manual_bind` and a part of `test_extensions`. `run_4d_tests.py` still runs everything.

## 8. PDF pages

Branch `draw-pdf` adds two commands, a panel, two DrawKit functions and a tutorial lesson
([design](design/pdf-background.md)). Written on macOS, then built and checked on Windows on 23 December 2026
(4D 21.2, 200%, ARM computer with x64 emulation).

One fix in shared code, so **test macOS again**: after a password, the larger panel is in the middle
of the area again (`pdfCentre`); it was placed for the size of the password panel.

Configuration downloads a second pinned archive, PDFium (`Draw/cmake/Pdfium.cmake`, SHA-256 checked).
Set `PDFIUM_ARCHIVE_DIR` to build offline. The build copies `pdfium.dll` next to `Draw.4DX`, and next to
`drawctl.exe` and `draw_tests.exe`. The plugin loads it on first use, so it is not in the imports of `Draw.4DX`.

**The output folder changed** from `Plugins/Draw.bundle` to `Plugins/Draw`, where the release pipeline looks. Delete the old
`Draw/Draw-test/Plugins/Draw.bundle` on your computer, or 4D finds the plugin twice.

- [x] It builds, on GitHub's Windows computer and on this one, and 4D loads it from the new folder.
- [x] After the build and with everything committed, this works: `python scripts/package.py stage --platform windows --output .package-inputs`.
- [x] All checks of section 2 pass, interpreted and compiled, and also without a data file.
- [x] `pdfium.dll` imports system DLLs only: `KERNEL32`, `ADVAPI32`, `GDI32`, `USER32`.
- [x] Tutorial: 34 steps in tool4d, 35 in 4D, with lesson 12.
- [x] In a 4D form, driven by a script: the real file dialog, a path with Japanese letters, `locked.pdf` with its
      password, the preview, the arrow to page 2 of 3, and Cancel.
- [x] Real mouse input in the same form: a rectangle around shapes on the locked page selects them and not the page.
      A click selects the page.
- [x] Without `pdfium.dll`: error 69 for PDF pages, all other tests pass.
- [x] Lesson 12 on Microsoft Print to PDF: the page lies behind the see-through rooms, on white paper.
- [ ] A customer's plan or scan, and paper.
- [ ] The same page on macOS and Windows, compared (test 6 of the design).

The release pipeline ships this library since `bundle_libraries` was added: see "In the release" in the design.
