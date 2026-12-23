# Status

Version [1.0.0](https://github.com/miyako/4d-plugin-4D-Draw/releases/tag/v1.0.0), released on 23 December 2026 from commit `2a82bd2`. The [site](https://miyako.github.io/4d-plugin-4D-Draw/) is online.

## Works on macOS

All 152 commands, the editor, [styles, connectors and live data](manual/08-styles-connectors-data.md), [PDF pages as background](manual/05-files-and-printing.md#a-pdf-page-as-background), printing, DrawKit and the documentation. Checked on Apple silicon with 4D 21.3 LTS:

| Check | How to run it | Result |
|:--|:--|:--|
| Core, renderer, editor and command-line tests | `ctest --test-dir Draw/build` | 8 of 8 |
| The same core tests on the Intel code, through Rosetta | `arch -x86_64 Draw/build/draw_tests` | pass |
| Commands and classes in tool4d, interpreted and compiled | `python3 tools/run_4d_tests.py`, then with `--compiled` | pass |
| Forms, input methods, templates, records, windows, print in 4D | `python3 tools/run_gui_tests.py` | 7 of 7 |
| Tutorial | [tutorial](../Samples/DrawTutorial/README.md#check-it) | 34 steps in tool4d, 35 in 4D |
| Pipeline scripts | `python3 tools/run_pipeline_tests.py` | 240 pass |

The published files were downloaded again and checked on macOS: signatures, notarization, checksums and, in tool4d, the packaged plug-in with a PDF page. Build checked the signature of `Draw.4DX` on Windows. `pdfium.dll` is not signed.

`python3 tools/package_local.py` makes a macOS package for tests. It is signed but **not notarized**, so Gatekeeper rejects a downloaded copy.

## Works on Windows

Checked on 23 December 2026 with Windows 11 (10.0.26300) at 200% scaling and 4D 21.2, on an ARM computer that runs the x64 code in emulation:

| Check | Result |
|:--|:--|
| `ctest` | 8 of 8 |
| `run_4d_tests.py`, interpreted and compiled | pass |
| `run_gui_tests.py` | 7 of 7 |
| Imports of `Draw.4DX` | system DLLs only |
| Tutorial | 34 steps in tool4d, 35 in 4D |
| Styles, Data and Connector panels, in five languages | no cut-off text |
| **File > Place PDF Page…** in a form: file dialog, password, pages, selection | works |
| Print to Microsoft Print to PDF, as a form and with `DR PRINT` | looks right |

## Not done

- **Windows, by hand.** 100% and 150% scaling, a display of another scale, the Microsoft IME, a real printer, keyboard menus, a computer without Visual Studio, 4D 21.3 and a real x64 processor. See the [handover](WINDOWS-HANDOVER.md#6-done-means).
- **Speed on Windows.** 1,000 card objects take 58 ms to draw, not 33, on the emulating ARM computer. Not measured on a real x64 processor.
- **The released package on Windows.** Its signature was checked there, but the signed `Draw.4DX` has not been loaded in 4D on Windows.
- **`gui_form` on macOS** failed once in a full run and then passed three times. The cause is not known.
- **Translations** of the editor and the brochure have not been read by native speakers.
- **`draw_export`**, in the migration guide, has not been run in 4D 2004.

## Not tested

- The file dialog of **File > Place PDF Page…** in 4D on macOS: the panel was tested with `drawctl`. On Windows it works
- PDF plans and scans from customers: the test files were made for the test
- PDF pages on macOS 11 and 12
- An Intel Mac: the Intel code ran through Rosetta
- Paper: prints went to PDF
- Client/server: templates and global preferences kept on the server
- A print merge started from a form
- A `DR ON MENU` method that takes long or opens a dialog
- The Tab key order between an area and other form objects, and 4D's own Edit menu
- Dragging the scroll bars
- Comparison with drawings printed by the 2004 plug-in
