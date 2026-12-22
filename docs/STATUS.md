# Status

Version 1.0.0, 22 December 2026. Not released yet.

## Works on macOS

All 148 commands, the editor, printing, DrawKit and the documentation. Checked on Apple silicon with 4D 21.3 LTS:

| Check | How to run it | Result |
|:--|:--|:--|
| Core, renderer, editor and command-line tests | `ctest --test-dir Draw/build` | 8 of 8 |
| The same core tests on the Intel code, through Rosetta | `arch -x86_64 Draw/build/draw_tests` | pass |
| Commands and classes in tool4d, interpreted and compiled | `python3 tools/run_4d_tests.py`, then with `--compiled` | pass |
| Forms, input methods, templates, records, windows, print in 4D | `python3 tools/run_gui_tests.py` | 7 of 7 |
| Tutorial, from a signed package | [tutorial](../Samples/DrawTutorial/README.md#check-it) | 28 steps in tool4d, 29 in 4D, and 29 in 4D run as an Intel process |
| Pipeline scripts | `python3 tools/run_pipeline_tests.py` | 230 pass |

`python3 tools/package_local.py` makes a macOS package signed with a Developer ID. It is **not notarized**, so Gatekeeper rejects a downloaded copy. The Build workflow notarizes.

## Not done

- **Windows.** The code is written but does not build yet: the first build, on GitHub, stopped at a missing include folder. Start with the [handover](WINDOWS-HANDOVER.md). The Build workflow needs the Windows build too, so there is no release before that.
- **A release.** Nothing is published. The site is built, not deployed.
- **Translations** of the editor and the brochure have not been read by native speakers.
- **`draw_export`**, in the migration guide, has not been run in 4D 2004.

## Not tested

- An Intel Mac: the Intel code ran through Rosetta
- Paper: prints went to PDF
- Client/server: templates and global preferences kept on the server
- A print merge started from a form
- A `DR ON MENU` method that takes long or opens a dialog
- The Tab key order between an area and other form objects, and 4D's own Edit menu
- Dragging the scroll bars
- Comparison with drawings printed by the 2004 plug-in
