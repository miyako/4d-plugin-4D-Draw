# 4D Draw modern replacement: developer implementation specification

22 December 2026

## Feasibility and scope

A modern 4D Draw is feasible, and most of the hard host integration already exists in [4D Chart](https://github.com/miyako/4d-plugin-4D-Chart). That plugin runs a C++20 core, Skia rendering and a Dear ImGui editor inside a 4D form on macOS and Windows. The new work is the drawing language itself: rotation, Bezier polygons, rulers and units, locks, bitmaps, binds and 142 commands.

This document is the contract for that work. It was written from the *4D Draw 2004 Language Reference*, the *4D Draw 2004 User Reference* (Japanese edition), 4D Chart at commit `a3fc415`, and the 4D Plugin SDK.

| In scope | Out of scope |
|:------------------------------|:------------------------------|
| All 142 `DR` commands with their names, parameter order and codes | Reading or writing old binary 4D Draw documents and templates |
| Unicode text; every Integer and Longint is 32-bit | PICT, MacPaint and EPSF, in either direction |
| PNG, SVG and PDF output (JPEG as an extra) | QuickDraw rendering, pixel for pixel |
| High-resolution displays, light and dark appearance | Hot links (error codes 23, 45, 65 and 66 stay reserved) |
| Form area, external window, offscreen area, printing, print merge, binds | PDF import, multi-user editing, cloud services |
| `drawctl` command-line tool and the `DrawKit` 4D component | Linux plugin (only `drawctl` runs there) |

The words **must**, **should** and **may** are used in their usual requirements sense. Where the manuals are silent or contradict themselves, the choice is stated as a rule here and listed under "Corrections to the manual" or "Open decisions".

"Model manifests" is read as the machine-readable files that define the object model and the build. The plugin uses no machine-learning models, so there are no model weights to list.

### What was checked while writing this

| Check | Result |
|:--------------------------|:------------------------------------------|
| Command inventory | 142 command pages parsed; the set matches the manual's own index exactly |
| Skia archives | All four pinned archives downloaded; the macOS and Windows hashes match those in 4D Chart |
| Text layout | Emoji, Japanese, Hebrew and combining marks laid out with SkParagraph on Linux, with caret positions in UTF-16 units |
| PDF output | Fonts embedded with Unicode maps; repeated image tiles show seams, repeated picture tiles do not |
| SVG output | Skia's SVG canvas painted a picture-tile fill solid black and wrote text with stray empty elements |
| C++ interfaces, CMake | Headers compile as C++20; the CMake files build a test `drawctl` on Linux |

The macOS and Windows builds, the 4D classes and anything inside 4D were not run. The gates in "Milestones" cover them.

## Decisions

### Fixed

| Topic | Decision |
|:-----------------|:--------------------------------------------------|
| Language | C++20, no compiler extensions |
| Host | 4D 21 LTS or later; macOS arm64 and x86_64, Windows x64 |
| SDK | Official 4D Plugin SDK, commit `ad7944b` |
| Rendering | Skia m144 on the CPU; no GPU path in version 1 |
| Text | SkParagraph with ICU, HarfBuzz and system fonts |
| SVG output | The plugin's own writer over the Scene, not `SkSVGCanvas` |
| Editor | Dear ImGui drawn through Skia, one context per area |
| Geometry | IEEE double, points (1/72 inch), y down, origin at the printable top left |
| Colour longint | `0x00RRGGBB` |
| Text positions | UTF-16 code units, the same unit as `Length` and `Position` in 4D |
| Native file | Versioned UTF-8 JSON, extension `.4dw` |
| Area name | `_4D Draw`, so it can run in a form and in an external window |

The [SDK documentation](https://developer.4d.com/4D-Plugin-SDK/CMU84478.HTM) says a name starting with `%` works only in forms, and one starting with an underscore works in both. 4D Chart uses `%Chart`, so this is a deliberate difference.

### Open decisions

Each has a default, so none blocks the start. The product owner should confirm them before the milestone named.

| ID | Question | Default until answered | Needed by |
|:---|:-----------------------------|:-----------------------------|:---|
| D1 | Does `Open external window` still show plug-in areas in 4D 21? | Test at M1. If it fails, supply a `DrawKit` window form instead | M1 |
| D2 | RGB values of palette entries 17-256 | Capture from 4D. Until then use the classic Macintosh order for those entries | M3 |
| D3 | Names and order of number formats 1-18 | Not in either manual. Numbers 1-18 raise no error and format as general numbers | M6 |
| D4 | Is a `DR POLYGON CURVE` segment one cubic Bezier? | Yes. See "Corrections to the manual" | M3 |
| D5 | Where is 0 degrees on an arc? | At 3 o'clock. The figure on page 142 of the manual settles it | M3 |
| D6 | Bitmaps of patterns 4-36 | Reuse the 4D Chart set, which is an approximation | M3 |
| D7 | Plugin ID 28410 | Any free number from 15001 to 32767 | M1 |

One screenshot of the fill, pattern and format menus from an old installation would settle D2, D3 and D6.

## Architecture

The core owns drawing semantics. Everything else is replaceable around it, and the plugin and `drawctl` call the same command layer.

```mermaid
flowchart TB
  D["4D: forms, methods, records, printing"] --> A["Adapter (src/plugin)"]
  S["Shell, server or CI"] --> X["drawctl (src/cli)"]
  A --> U["Editor (src/ui)"]
  A --> C["Core (src/core): standard C++ only"]
  U --> C
  X --> C
  C -- Scene --> R["Render (src/render)"]
  R --> O["Screen, PNG, JPEG, PDF, SVG, printer"]
```

| Layer | Folder | May include | Must not include |
|:---------|:---------------|:-------------------------|:-------------------------|
| Core | `src/core` | C++ standard library | 4D SDK, Skia, ImGui, platform headers |
| Render | `src/render` | Core, Skia | 4D SDK, ImGui |
| Editor | `src/ui` | Core, render, ImGui | 4D SDK |
| Adapter | `src/plugin` | All of the above, SDK, AppKit or Win32 | Drawing rules |
| CLI | `src/cli` | Core, render; the editor's public header on macOS and Windows | 4D SDK |

A CI test must fail the build when a `src/core` file includes a header outside that rule.

### Repository layout

```
VERSION                       numeric semantic version, one line
4D-Plugin-SDK/                submodule
third_party/imgui/            submodule
contracts/                    commands.json, model.json, errors.json, events.json,
                              menu-commands.json, palette.json, dependencies.json, schemas/
Draw/
  CMakeLists.txt  cmake/Skia.cmake  manifest.json (generated)  constants.xlf  Info.plist.in
  src/core  src/render  src/ui  src/plugin  src/cli
  resources/strings/{en,ja,fr,de,es}.json
  tests/                      native tests, conformance/*.jsonl, golden/
  Draw-test/                  4D test project (tool4d and forms)
Component/DrawKit/            4D component with the classes
tools/                        generators and link checks
THIRD-PARTY-NOTICES/
```

### What to take from 4D Chart

| Part | Action |
|:-----------------------|:----------------------------------------------|
| `Host.cpp`, `HostMac.mm` | Reuse: context, backing scale, dark mode, clipboard, input methods, printing |
| `PluginArea.cpp` | Reuse the event handling and its workarounds; add autosave, binds, external window |
| `ImGuiSkia`, panel framework | Reuse |
| Strings, generators, CI, signing pipeline | Reuse; regenerate for the new product name |
| `Document` | Replace. Chart keeps whole-document strings for undo; Draw needs shared snapshots |
| Text layout and per-character fallback | Replace with SkParagraph |
| Text positions | Change. Chart counts code points; Draw must count UTF-16 units |
| Colour palette | Change. Chart's index 8 is pink; the Draw manual says index 8 is light blue |
| SVG export | Replace `SkSVGCanvas` |

4D Chart is MIT-licensed; keep its copyright notice.

### Threading and re-entrancy

1. Each area has one mutex. A command locks it for its whole duration.
2. No 4D method, dialog, record access or `runOnMainThread` call may happen while a lock is held. Events are queued in the area and delivered after release.
3. A command that takes two areas (`DR AREA TO AREA`) copies a snapshot of the source, releases it, then locks the destination. It never holds both.
4. Rendering works on an immutable snapshot, so it does not block edits.
5. Commands marked thread-safe must work in preemptive processes on offscreen areas. If such a call would need the interface (an empty file name, a panel), it returns error 69 there.
6. Error state, installed methods and queued print jobs are kept per 4D process and freed on `kCloseProcess`.
7. No C++ exception may leave `PluginMain`.

## Language contract

Existing 4D code must compile and run without edits, apart from recompiling, the document formats, and the corrections listed below. The full table of commands is in the "Command contracts" tab; every numeric code is in "Legacy codes".

### Parameters

| Rule | Detail |
|:----------------|:--------------------------------------------------|
| Integers | `&L` for both Integer and Longint, returned with `:L` |
| Reals | `&8` in, `:8` out with `PA_ReturnDouble`. `&R` reads garbage, as 4D Chart's guide records |
| Text | `&T`, UTF-16 in 4D, UTF-8 inside the core. No 255-character limit |
| Arrays | `&Y`. Real, Longint and Integer arrays for numbers; Text arrays for attributes 3 and 23 |
| Names | 31 characters at most, case-insensitive in 4D (`DR New Bind` = `DR New bind`) |
| Omitted trailing parameter | Arrives as 0 or "", and the compiler gives a warning. The table states the effect |
| Reals in an integer array | Truncated toward zero, as the manual says |

The plugin cannot tell an omitted value from an explicit 0. This matches every documented default except one: `DR SET TEXT ATTRIBUTES` without `frame` makes the frame variable, which is also what the manual says.

### Scope

Every command that takes `scope` must use this resolver.

| Scope | Selects | When empty |
|---:|:------------------------------------------|:-------|
| > 0 | That object, also inside a group | Error 2 |
| 0 | Selected objects, back to front | Error 37 |
| -1 | All top-level objects, hidden and background included | Error 46 |
| -2 | Default values for new objects | Error 57 if the command has no default |
| -3 | Highlighted characters | Error 56 if no text is being edited |
| -4 | Foreground objects | Error 74 |
| -5 | Background objects | Error 75 |

1. A command accepts -2 or -3 only where its page in the manual lists them. `DR Get refnum` also accepts -2, as its text says.
2. -4 and -5 are accepted wherever -1 is, because the manual's general table defines them.
3. `DR Count` returns 0 without an error for an empty -1 or 0.
4. Commands that act on "the first" object take the first one **of the right type**, from the back. If the scope holds objects but none of that type, the error is 47.
5. An ID of the wrong type gives error 47.
6. Setting an attribute on a group applies it to every descendant that has it. Reading one follows the mixed-value rule across descendants.
7. `DR SAVE DOCUMENT` is the exception: its scope is 0 for all and 1 for selected.

### Results and errors

1. Each command first sets the process error to 0, then to its own code. `DR Error` does not change it.
2. On an error, a command changes nothing. There are no partial edits.
3. Output parameters are set to -32000, or `*****` for names and text, when the manual says so. Otherwise they are left as they were.
4. Mixed values give -32000 for that output and error 29. The other outputs are still set.
5. Functions that create an object return 0 on failure. Other functions return -32000 unless the table says otherwise.
6. When several codes could apply, the order is: area, scope, object ID, type, parameter values, locks.
7. The method installed by `DR ON ERROR` runs after the area is unlocked, once per failed command.

### Units and rulers

Stored coordinates are always points. Commands convert at the boundary.

- `points = origin + base value × points per base unit`, with 72 for inches, 72 / 2.54 for centimetres and 1 for points.
- One base unit is `scaleV / baseV` scale units. So `DR SET RULER(area;1;2;1;1;8)` gives 1 inch = 1 foot.
- Coordinates, sizes, corner rounding, area and perimeter use base units. Line width and text size are always points. Zoom is a percentage.
- Binds and `DR Get text width` use scale units.
- Changing the ruler or the origin never moves an object.

New documents use inches, 1:1, 8 divisions, a 0.125 grid and snapping off.

### Geometry rules

| Operation | Rule |
|:-----------------|:--------------------------------------------------|
| Boundary | Smallest upright rectangle around the rotated geometry, without line width |
| Width, height (attributes 5, 6) and `DR SIZE` | The object's own frame before rotation |
| `DR MOVE` absolute, several objects | Moves the union's top left to the point; spacing is kept |
| `DR ROTATE`, several objects | Each about its own centre. A group turns as one body |
| Rotation value | Degrees, counter-clockwise, stored in [0, 360) |
| Arc angles | Counter-clockwise from 3 o'clock, measured on the circle before it is stretched to an oval |
| Arc fill, area, perimeter | A wedge to the centre. The line follows the curve only. Perimeter = curve plus both radii |
| Polygon area | Absolute value of the signed area, open shapes closed first; curves integrated exactly |
| Line area | 0; its perimeter is its length |
| Several objects | Area and perimeter are added per object. Overlaps are not removed |

Tolerance: results must match exact geometry within 1e-6 base units, or 1e-9 relative for large values.

### Locks

`DR LOCK` takes a mask whose bits are `2^attributeNum`, the same numbers `DR SET ATTRIBUTE LOCK` uses. Locks bind the language as well as the user.

1. A command skips an object when the attribute it would change is locked.
2. If it sets several attributes, only the locked ones are skipped.
3. If nothing at all could be changed, the error is 38. For text it is 71, and for ungrouping 73.
4. A lock on a group applies to its members while they are grouped.
5. Locking, selecting, reference numbers, hiding and reordering are never blocked.

### Events and methods

| Item | Rule |
|:----------------|:--------------------------------------------------|
| Default filter | 8 (area deactivated). The manual says the method runs by default when the user selects something outside the area |
| Delivery | One call per event code, in order: global method first, then the object method |
| Commands | `DR` commands raise no events, so a method can edit without recursion |
| `DR ON MENU` | Replaces the default action. The method calls `DR DO COMMAND` to carry it out |
| Modifiers in `$3` | 1 Command or Ctrl, 2 Shift, 4 Option or Alt, 8 Control (macOS), added together |
| Update mode 0 | Events still fire; drawing waits |

### Corrections to the manual

These are errors or contradictions in the 2004 text. The implementation must follow the right-hand column.

| Where | The manual says | Implement |
|:-----------------|:--------------------------|:--------------------------|
| `DR Get ID` | `index` is an output | Input |
| `DR GET PREFERENCES` | `pict` is an input | Output |
| `DR SELECT` action 1 | "deselects" | Selects |
| Double-click event | 2043 | 2048 |
| `DR SET LINE ATTRIBUTES` | Several areas may be passed | One area. A manifest cannot express the other form |
| `DR ATTRIBUTE TO ARRAY` | Missing values are 32000 | -32000 |
| `DR COLOR TO RGB` | `color` is an Integer | Longint |
| Colour table | Magenta 252 243 5, yellow 242 8 132 | The two rows are swapped |
| Line pattern codes | 14001-14256 | 14001-14036 |
| `DR OPEN DOCUMENT`, file already open | Error 43 in one place, a system error in another | -49 |
| `DR Calculate area`, missing ID | -3, while perimeter gives -32000 | Kept as documented |
| `DR POLYGON CURVE` | The two halves meet halfway between the end points, (3.5, 4) in the example | Cubic Bezier, whose midpoint there is (3.875, 4) |

The last row needs D4. The manual calls the points Bezier control points, and a literal reading of its prose would leave a corner in the middle of the curve.

### Fonts and colours

- Font numbers are per session. 0 is the interface font, 1 the application font (Arial on Windows, Geneva on macOS). `Geneva` returns 3 and `Arial` returns 21, as in the manual, when installed. Other families get numbers from 1024 up.
- Documents store family names, never numbers. A missing family is drawn with a fallback and its name is kept.
- `DR RGB to color` uses the high byte of each 16-bit component. This makes the macOS form (0-65535) and the Windows form (0-255 × 256) give the same colour.
- `DR COLOR TO RGB` returns each byte × 257.
- Palette index 1 is white, 8 light blue (`#02ABEA`) and 16 black.
- Outline and shadow text styles work on both platforms.

### Extensions

Six commands follow the original 142. They must stay at the end of the manifest, because a command's number is its position there. New features go into options objects, not into more commands.

`DR SET AREA OPTIONS` and `DR Get area options` use these keys:

| Key | Type | Default | Meaning |
|:-----------------|:-------|:-------|:-----------------------------------|
| `appearance` | text | `"auto"` | `auto`, `light` or `dark` for the interface |
| `canvas` | text | `"paper"` | `paper` or `adaptive`; see "Dark appearance" |
| `language` | text | `"auto"` | `auto`, `en`, `ja`, `fr`, `de`, `es` |
| `pictureFormat` | text | `"png"` | `png` or `svg` for pictures given to 4D |
| `pictureScale` | real | 2 | Pixels per point for PNG pictures, 1-8 |
| `bitmapDpi` | integer | 300 | For `DR Objects to bitmap`, 72-1200 |
| `expressions` | text | `"trusted"` | `never`, `trusted` or `always` |
| `undoLevels` | integer | 100 | 0-1000 |

## Document model and persistence

A document is one ordered list of objects plus settings. The JSON form is the same in a file, inside a picture and in `DR Get document`. Its schema is in the "Schemas" tab.

### Object rules

1. IDs start at 1, rise by one and are never reused, even after undo or deletion. `nextId` is saved.
2. Copy, paste, duplicate and `DR AREA TO AREA` always assign new IDs.
3. Array order is z-order, back to front. "Background" is a flag, not a separate list.
4. Lines and vertices are stored as absolute, unrotated coordinates, and the frame is their bounding box. If the two disagree on load, the geometry wins.
5. Text is stored as Unicode. A reference occupies one U+FFFC character, and its details sit in `references`.
6. Images are stored once in `resources`, keyed by SHA-256, with their original bytes.
7. Evaluated values, selection, undo, zoom, binds and area options are never saved.
8. A group needs at least two children. Groups may nest up to 64 levels.

### Defaults for new documents

| Setting | Default |
|:----------------|:------------------------------------------|
| Fill | Pattern 2 (white), colour black |
| Line | Pattern 3 (solid), black, 0.25 pt |
| Corner rounding | 18 pt (1/4 inch), used by the round-rectangle tool |
| Endmarks | Arrow, not shown |
| Text | Application font, 12 pt, plain, left, variable frame, expands down |
| Page | One page of 4D's current paper; US Letter with half-inch margins when none is available |
| Visible items | Menu bar, tools, scroll bars, border, print area, paper, pasteboard, zoom. Rulers, page breaks and coordinates are off |

The default area (-1) overrides these for new areas. A template on disk overrides the default area, and code in `On Load` overrides both.

### Storage in 4D

| Target | Written | Read |
|:------------|:----------------------------------|:----------------------------------|
| Picture field, method 0 | PNG or SVG with the document embedded | Document if present, otherwise one picture object |
| Picture field, method 1 | Picture only | One picture object |
| Picture field, method 2 | 1 × 1 PNG with the document embedded | Document |
| BLOB or Text field | The JSON | Document, else error 52 |
| Object field | The document object | Document, else error 52 |

- PNG uses one compressed `iTXt` chunk with the keyword `com.4d.draw.document`. SVG uses a `<metadata>` element with the same name. PDF and JPEG carry no document.
- **Autosave.** When a form area's variable is `Plan` and its table has a Picture, BLOB, Text or Object field named `Plan_`, the area loads on `eAE_LoadRecord` and saves on `eAE_SaveRecord`. The method follows `saveMethod`.
- **No matching field.** If `confirm` is 1 and the area has unsaved changes when the record is saved, the plugin asks before they are lost.
- **Templates.** The file is `<area name>_.4DW` beside the database, with `<area name>_` as fallback. In client/server the location follows `DR SET GLOBAL PREFERENCES` (server by default).

### Opening documents

1. Parse the whole input before touching the area.
2. JSON with a higher `version` gives error 54. A `.4dw` file that is not JSON gives 53, since it is most likely an old binary document. Anything else unreadable gives 52.
3. Unknown properties in a document of the current version give 52. New properties always come with a new version number.
4. Write files to a temporary name in the same folder, flush, then rename over the target.

### Limits and safety

| Limit | Value | Over the limit |
|:------------------|:----------------|:---------|
| Objects | 100,000 | Error 72 |
| Document file | 256 MiB | Error 52 |
| One decoded image or bitmap | 100 megapixels | Error 76 |
| JSON nesting | 128 | Error 52 |
| Page size | 7,776 pt each way | Error 63 |

- SVG pictures are drawn with scripts, network access, external files and `foreignObject` disabled.
- Expressions are code. A document from a file, the clipboard or a BLOB is untrusted, so its expressions show as references until the area option `expressions` is `always`. Under `trusted`, only expressions inserted in this session, or loaded from a field or template of the same database, are evaluated.

## C++ interfaces

The complete headers are in the "C++ interfaces" tab. They compile on their own and set the shape of each layer. Private members may change; public signatures change only with this document.

| Class or function | Layer | Responsibility |
|:-----------------------|:-------|:------------------------------------|
| `Document`, `Snapshot` | Core | State, selection, transactions, undo, parse and serialize |
| `Registry`, `Area` | Core | Area IDs, locks and per-area state |
| `call()` | Core | The only entry point for every command, used by the plugin and `drawctl` |
| `Host` | Core | What the core asks of its surroundings: fields, files, methods, evaluation |
| `buildScene()`, `Scene` | Core | Turns a snapshot into a drawing list |
| `TextEngine` | Render | Lines, carets, hit tests and clusters in UTF-16 units |
| `raster`, `encode`, `pdf` | Render | Output formats |
| `Editor` | UI | Input to core commands, chrome, panels |
| `TextInput`, `present`, `print` | Adapter | Platform services |

Three rules apply to all of them:

1. **Transactions.** Every change goes through `Document::transact`. An error or exception restores the previous state.
2. **Undo.** A snapshot shares unchanged objects, so its cost is proportional to the change. One command, one drag or one uninterrupted run of typing is one step.
3. **Ownership.** Returned pictures and texts given to 4D belong to 4D. Do not dispose of them after `PA_ReturnPicture` or `PA_SetPointerValue`.

## Rendering and export

One `Scene` feeds the screen, PNG, JPEG, PDF, SVG and the printer. A drawing rule written twice is a defect.

### High resolution

- Layout is in points. Only the renderer knows the device scale.
- The backing scale is read from the drawing context at every update, because a window can move between displays.
- Raster buffers are `ceil(size × scale)` device pixels.
- Hairlines (0.25 pt) are drawn at their true width, but never thinner than one device pixel on screen.
- Handles, guides and rulers keep a constant size on screen at any zoom.

### Patterns

Patterns 4-36 are 8 × 8 cells, one point per cell, anchored at the document origin.

| Output | Method |
|:----------|:---------------------------------------------|
| Screen, PNG | A tile rendered at the exact device scale, so edges stay sharp |
| PDF | A repeated Skia picture. Image tiles leave visible seams |
| SVG | A `<pattern>` of `<path>` elements in user units |

On lines, patterns apply to the stroked outline, not as dashes.

### PNG, PDF and SVG

`DR Export to blob` accepts `{scale, quality, background, embed, textAsPaths}`. `DR SAVE DOCUMENT` uses the defaults, with `pictureScale` for PNG.

| Format | Requirements |
|:------|:--------------------------------------------------|
| PNG | 8-bit RGBA, sRGB, transparent by default. Physical size recorded in `pHYs` |
| PDF | One page per document page, vector shapes, embedded font subsets, selectable text, original JPEG bytes kept |
| SVG | SVG 1.1 with a `viewBox` in points, `<path>`, `<image>` with data URIs, real `<text>` positioned per line |
| JPEG | White background, quality 90 |

The SVG writer must produce the same bytes for the same document. Element order follows z-order, numbers use at most four decimals, and each object becomes `<g id="dr-<ID>">` with its name in `<title>`.

### Dark appearance

The interface (menus, tools, panels, rulers, pasteboard) follows the system or the `appearance` option.

- **`canvas: "paper"`** is the default. The page keeps its real colours, so what the user sees is what prints.
- **`canvas: "adaptive"`** draws the page dark on screen only. The renderer inverts OKLab lightness for fills, lines and text. Pictures are untouched.
- Export, printing, `DR Area to picture`, the colour commands and saved data never depend on appearance.
- Text and icons in the interface need a contrast ratio of at least 4.5:1 in both appearances.

### Bitmaps and pictures

- `DR Objects to bitmap` renders the scope at `bitmapDpi`, replaces it with one picture object at the same place, and keeps the topmost z-position.
- `DR ADD TO BITMAP` renders over the existing picture. Neither action can be split again, but both can be undone.
- A placed SVG stays SVG. With `openAsObjects` on, supported SVG shapes become native objects; anything else stays one picture.

### Printing

The [4D Chart plan](https://github.com/miyako/4d-plugin-4D-Chart/blob/main/docs/PLAN.md) records how 4D prints plug-in areas. The same constraints apply here.

1. **`DR PRINT`** sends a vector PDF to the system on macOS and draws at printer resolution on Windows. It honours 4D's current printer and file destination.
2. **Page order** follows `order`; 1 (left to right, then down) is the default.
3. **Forms.** 4D creates a new area instance for printing. It must load its record or template before `eAE_PrintBand`.
4. **Variable frame.** With `variable` = 1, `eAE_GetPrintSize` returns the full height of the visible objects.
5. **Windows forms.** With 4D's default Direct2D layer the area prints blank. The database must call `SET PRINT OPTION(Legacy printing layer option; 1)` first. State this in the user manual.
6. **One job.** Between modes 666 and 667, pages are collected per process and sent as one job.
7. Hidden objects never print. Background objects do.

## Editor and text input

The editor covers every menu item in the "Legacy codes" tab. A user action must call the same core function as its command.

### Interaction

| Action | Behaviour |
|:-----------------|:--------------------------------------------------|
| Click, Shift-click | Select; add or remove. An unfilled shape is hit on its outline only |
| Drag on empty space | Selection rectangle, enclosed or touched as set by `selection`. Holding Command or Ctrl switches to touched |
| Option or Alt-drag on empty space | Selection line: every object it crosses |
| Handles | Resize. Shift keeps proportions |
| Rotate mode | Round handles. Shift turns in 15 degree steps |
| Shift while drawing | Square, circle, or lines at 45 degree steps |
| H or V while drawing | Locks one direction. The keys can be changed with `DR SET GLOBAL PREFERENCES` |
| Polygon tool | Click adds a vertex; clicking the first, or Command/Ctrl-Enter, closes it; Enter or double-click leaves it open |
| Reshape mode | Drag vertices. Command/Ctrl-click adds one; Command+Option or Ctrl+Alt-click removes one |
| Arrow keys | 1 pixel at 100%. With Shift (Windows) or Control (macOS), one grid step |
| Command/Ctrl + arrow keys | Resize by one pixel. Adding Shift (Windows) or Control (macOS) resizes by a grid step |
| Double-click | Object attributes, unless that menu item is disabled |

- A tool returns to the pointer after one object. Double-clicking the tool keeps it.
- Dialogs are panels inside the area. OK is one undo step; Cancel changes nothing.
- Below 300 × 150 pt the area shows as a button that opens the full window, unless `buttonMode` is 1.
- Every function must be reachable from the keyboard through the menus. Screen-reader support is not part of version 1.

### Text

1. Text can be edited at any zoom. This lifts the old 100% rule, so error 48 is never raised. Rotated or flipped text still gives error 61.
2. macOS uses a hidden view with `NSTextInputClient`. Windows handles IMM32 messages in a subclass of the focused window, restored when editing ends.
3. The composition is shown underlined in place. It never enters the document or the undo history, and ending focus cancels it.
4. The candidate window appears at the caret.
5. The caret never stops inside a cluster, such as an emoji pair or a base letter with an accent.
6. Selecting part of a reference selects all of it.
7. Pasting keeps characters only. Line endings become a single line feed inside; 4D receives carriage returns.

### References and binds

- References display as `<<[Table]Field>>` or `<<expression>>`, with `;format` after the name when one is set.
- Values refresh when values are shown, a document opens, the record changes, or for each record in a merge. They never refresh during drawing.
- Expressions run through 4D in the calling process. Local variables of the caller are not available. A failure shows as an empty value and sets error 32767 with 4D's message.
- Named date formats start at 19 (`Short`, `Abbreviated`, `Long`, then the numeric, month-name and short month-name forms); time formats follow from 25.
- A bind writes fields after each selection or attribute change. It reads them on `eAE_EndExecutionCycle` and applies what changed.
- Mixed or missing values write -32000 or `*****`. An unacceptable field value is replaced by the previous one.
- A bind works only on the current record of a form using classic field objects. Forms built on ORDA should use `DrawKit` events instead.

### SDK behaviour to expect

4D Chart ran into each of these, and its source shows a working pattern.

| Behaviour | Handling |
|:----------------------------------|:----------------------------------|
| Form areas start with `eAE_InitAdvancedProperties`, not `eAE_InitArea` | Handle both |
| `PA_GetPluginProperties` during init marks the event handled, and mouse events stop | Read the properties from the event block |
| `eAE_MouseUp` may never arrive | Check the button state on other events |
| The drawing context is valid only inside its event | Never keep it |
| A macOS input view takes focus, and 4D then deselects the area | Do not end editing on that deselect |
| System print and page setup panels fail outside the main thread | Use `PA_RunInMainProcess`, or 4D's own dialog |

## Command-line tool

`drawctl` runs the same core without 4D. It is the reference runner for the conformance tests and may be shipped for server-side conversion.

```
drawctl <command> [options] [arguments]
```

### General rules

- Arguments are UTF-8 (`wmain` on Windows). Options take `--name value` or `--name=value`. `--` ends options. Repeating a single-value option is a usage error.
- `-` means standard input or output where a path is expected.
- Data goes to standard output. Diagnostics go to standard error as `drawctl: <level>: <message>`.
- Numbers use a dot. The locale is never consulted.
- Global options: `--quiet`, `--log-level error|warn|info|debug` (default `warn`), `--help`, `--version`.

| Exit code | Meaning |
|---:|:--------------------------------------------------|
| 0 | Success |
| 1 | The operation ran and failed: a `DR` error, a failed check |
| 2 | Usage: unknown command, option or value |
| 3 | Invalid input: not a document, schema violation, bad JSON line |
| 4 | File not found, unreadable or not writable |
| 5 | `diff` found a difference above the threshold |
| 70 | Internal error |

### Commands

| Command | Options and arguments |
|:------------------------------|:-------------------------------------------|
| `version [--json]` | Prints `drawctl 1.0.0`. JSON: `{"version","documentVersion","protocol","skia","platform"}` |
| `info INPUT` | JSON: format, version, page size, object counts by type, fonts with `installed`, resources |
| `validate INPUT...` | Checks schema, then references between parts. One JSON line per file: `{"path","valid","errors":[{"pointer","message"}]}` |
| `render INPUT --output OUT` | See the next table |
| `exec` | Runs a JSONL session; see below |
| `diff A B` | `--scale N` (default 2), `--channel-threshold 0..255` (default 2), `--max-ratio 0..1` (default 0), `--output DIFF.png`. JSON: `{"width","height","changed","ratio","maxDelta"}` |
| `contract check --root DIR` | Verifies that generated files match `contracts/*.json` |
| `contract emit --root DIR` | Rewrites them |

`render` options:

| Option | Values | Default |
|:-----------------------|:-------------------------------|:-------------|
| `--output`, `-o` | Path or `-` | Required |
| `--format` | `png`, `svg`, `pdf`, `jpeg`, `4dw` | From the extension; required with `-` |
| `--scale` | 0.1 to 16 | 2 |
| `--dpi` | 7 to 1152; not with `--scale` | |
| `--background` | `transparent` or `#RRGGBB` | `transparent`; `#FFFFFF` for JPEG |
| `--scope` | `document`, `foreground`, `background` | `document` |
| `--ids` | Comma-separated IDs; crops to them; not with `--scope` | |
| `--canvas` | `paper`, `adaptive` | `paper` |
| `--values` | JSON file of field and expression values | References are shown |
| `--quality` | 1 to 100, JPEG only | 90 |
| `--no-embed`, `--text-as-paths` | Flags | Off |

INPUT is a `.4dw`, or a PNG or SVG with an embedded document. Existing output files are replaced. Nothing is written when rendering fails.

```
drawctl render plan.4dw --output plan.pdf
drawctl render plan.4dw --format png --dpi 300 --output - > plan.png
drawctl exec --input session.jsonl --check
```

### JSONL sessions

`drawctl exec [--input FILE] [--output FILE] [--check] [--stop-on-error] [--root DIR] [--blob-dir DIR]`

1. Each input line is one request, and each request gives exactly one response, in order. Output is flushed after every line, so a process can hold a conversation.
2. Lines are UTF-8 without a byte-order mark, at most 16 MiB, ended by LF. CRLF is accepted. Blank lines are skipped.
3. `cmd` holds a command name and `args` its parameters by position. Outputs are passed as `null` placeholders and come back by name in `out`.
4. Picture and BLOB arguments are `{"file": "name.png"}`. Results of those types are `{"mime","bytes","sha256"}`, plus `file` when `--blob-dir` is given.
5. A `DR` error is a normal response with `"ok": false`. A `fault` means the request itself was wrong.
6. With `--check`, each `expect` is compared and `pass` is added. The exit code is 1 if any fails, and a summary goes to standard error. Numbers use `tolerance`, 1e-6 by default. Only the listed keys are compared.
7. File commands may only reach paths under `--root` (default: the current folder). Others return -54.
8. Requests that need a database use values set with the `variables` operation.
9. `input` and `snapshot` drive the editor and exist only in builds with `DRAW_BUILD_PLUGIN` on; elsewhere they return error 69.
10. After a malformed line the session continues, unless `--stop-on-error` is given. The final exit code is then 3.

Requests:

```json
{"id":1,"cmd":"DR New offscreen area","args":[]}
{"id":2,"cmd":"DR Draw rectangle","args":[1,1,1,2,3,0,0]}
{"id":3,"cmd":"DR GET BOUNDARY","args":[1,1,null,null,null,null],"expect":{"error":0,"out":{"left":1,"right":2}}}
{"id":4,"cmd":"DR ROTATE","args":[1,1,360,0]}
```

Responses:

```json
{"id":1,"ok":true,"error":0,"result":1}
{"id":2,"ok":true,"error":0,"result":1}
{"id":3,"ok":true,"error":0,"out":{"left":1,"top":1,"right":2,"bottom":3},"pass":true}
{"id":4,"ok":false,"error":15,"message":"Invalid degree amount."}
```

The same files are replayed inside 4D by the test project, which builds each call from `commands.json`. One set of expectations therefore covers both the core and the plugin.

## DrawKit component

`DrawKit` offers classes in the namespace `cs.Draw` for new code. It calls only public `DR` commands and adds no drawing rules. Signatures below are the contract; they have not been compiled yet.

### Shared rules

- Every method that does not return a value returns `This`, so calls can be chained.
- Failures never throw. Each adds `{code; message; command}` to `area.errors`, and later calls still run.
- Lengths are in the area's base unit. Angles are degrees, counter-clockwise.
- Colours are `"#RRGGBB"`, `{red; green; blue}` (0-255), `{index}` (1-256) or a Longint.
- Omitted and Null values leave an attribute unchanged.
- The classes must work in preemptive processes when the area is offscreen.

### cs.Draw.Area

```4d
property ref : Integer            // the DR area number
property offscreen : Boolean
property errors : Collection      // [{code; message; command}]

Class constructor($ref : Integer)            // none or 0: a new offscreen area
Function close()                             // offscreen only; later calls add error 1
Function get ok() : Boolean                  // errors is empty
Function clearErrors() : cs.Area

Function open($file : 4D.File) : cs.Area
Function save($file : 4D.File; $options : Object) : cs.Area      // format from the extension
Function toBlob($format : Text; $options : Object) : 4D.Blob     // Null on error
Function toPicture($scope : Integer) : Picture                   // omitted: whole document
Function get document() : Object
Function set document($document : Object)
Function options($options : Object) : cs.Area
Function size($width : Real; $height : Real) : cs.Area
Function units($base : Text; $scale : Text; $ratio : Real) : cs.Area  // "in", "cm", "pt"...
Function origin($x : Real; $y : Real) : cs.Area

Function rectangle($x : Real; $y : Real; $width : Real; $height : Real; $corner : Real) : cs.Shape
Function oval($x : Real; $y : Real; $width : Real; $height : Real) : cs.Shape
Function arc($cx : Real; $cy : Real; $rx : Real; $ry : Real; $start : Integer; $length : Integer) : cs.Shape
Function line($x1 : Real; $y1 : Real; $x2 : Real; $y2 : Real) : cs.Shape
Function polygon($points : Collection; $closed : Boolean) : cs.Shape  // [{x; y}] or [{x; y; c1; c2}]
Function text($text : Text; $x : Real; $y : Real; $width : Real; $height : Real) : cs.Shape
Function picture($picture : Picture; $x : Real; $y : Real) : cs.Shape

Function shape($id : Integer) : cs.Shape     // Null if it does not exist
Function named($name : Text) : cs.Selection
Function all() : cs.Selection
Function selected() : cs.Selection
Function batch($formula : 4D.Function) : cs.Area   // update mode off, restored on any exit
Function print($options : Object) : cs.Area        // {dialog; cancellable; layer}
```

`text` with no height makes a variable frame. `batch` restores the previous update mode, not always 1. `picture` sets and then restores the origin.

### cs.Draw.Shape and cs.Draw.Selection

`Shape` wraps one object; `Selection` holds an ordered collection of IDs. Both have the methods below, and `Selection` applies them to each member.

```4d
property area : cs.Area
property id : Integer                        // Selection: property ids : Collection

Function get type() : Text                   // "rectangle", "group"...
Function get bounds() : Object               // {left; top; right; bottom}
Function get data() : Object                 // as DR Get object
Function get exists() : Boolean

Function fill($color : Variant; $pattern : Integer) : cs.Shape
Function stroke($color : Variant; $width : Real; $pattern : Integer) : cs.Shape
Function font($name : Text; $size : Integer; $style : Variant; $color : Variant) : cs.Shape
Function justify($value : Text) : cs.Shape                 // "left", "center", "right"
Function endmarks($at : Text; $kind : Text) : cs.Shape     // "none", "start", "end", "both"; "arrow", "bar"
Function name($name : Text) : cs.Shape
Function refnum($value : Integer) : cs.Shape
Function moveTo($x : Real; $y : Real) : cs.Shape
Function moveBy($dx : Real; $dy : Real) : cs.Shape
Function resize($width : Real; $height : Real; $anchor : Text) : cs.Shape   // default "topLeft"
Function rotate($degrees : Integer; $relative : Boolean) : cs.Shape
Function lock($attributes : Collection; $locked : Boolean) : cs.Shape       // names as in model.json
Function toFront() : cs.Shape
Function toBack() : cs.Shape
Function hide($hidden : Boolean) : cs.Shape
Function delete()
```

`Selection` also has `length`, `at($index)`, `each($formula)`, `group() : cs.Shape`, `align($horizontal : Text; $vertical : Text)`, `where($attribute : Text; $value : Variant) : cs.Selection` and `bounds`. `toFront`, `toBack` and `group` need the user's selection, so they save it and restore it.

### cs.Draw.Style

A shared singleton with `color($value) : Integer`, `rgb($color : Integer) : Object`, `font($name) : Integer` and `textStyle($value) : Integer`. `color` returns -1 for text that is not a colour, and adds no error.

### Example

```4d
var $area : cs.Draw.Area
$area:=cs.Draw.Area.new()
$area.units("cm"; "m"; 1)
$area.rectangle(1; 1; 6; 4; 0).fill("#EEF4FB").stroke("#1F6FB4"; 1).name("Kitchen")
$area.text("Kitchen 24 m²"; 1.2; 1.2; 5; 0).font("Helvetica"; 10; ["bold"]; Null)
$area.save(File("/RESOURCES/plan.svg"))
If (Not($area.ok))
	LOG EVENT(Into system standard outputs; JSON Stringify($area.errors))
End if
$area.close()
```

## Build, linkage and manifests

A release holds one self-contained macOS bundle and one Windows 4DX. Neither may load a third-party library at run time. The build files are in the "Build files" tab.

### Toolchain

| Item | macOS | Windows | Linux (`drawctl`) |
|:-------------|:----------------|:----------------|:----------------|
| Compiler | Apple Clang | ClangCL toolset | Clang |
| Architectures | arm64 and x86_64, universal | x64 | x64 |
| Minimum system | 11.0 deployment target | As 4D requires | glibc of the build image |
| C runtime | System | Static, release (`/MT`) in every configuration | System |
| Extra | | | `_GLIBCXX_USE_CXX11_ABI=0`, or text layout corrupts memory |

[4D 21.1 itself](https://us.4d.com/211-lts) needs macOS 14 or later, and Windows 11 or Windows Server 2016 or later.

### Static linkage

1. Skia, SkParagraph, ICU, HarfBuzz, the image codecs, ImGui and the C++ runtime on Windows are linked statically.
2. The macOS binary may depend only on `/usr/lib` and `/System/Library`. `otool -L` checks this.
3. The Windows binary may import only system DLLs. `dumpbin /dependents` checks this, and any `VCRUNTIME`, `MSVCP` or `api-ms-win-crt` import fails the build.
4. The macOS bundle exports only `_FourDPackex`. The 4DX exports only the names in `4DPluginAPI.def`.
5. **ICU data on Windows.** The Windows archive ships `icudtl.dat` (10 MB) as a separate file. Embed it as a resource and hand it to ICU with `udata_setCommonData` before the first text call. The archives rename ICU symbols, so include their `urename.h`.
6. `tools/check_link_closure.py` compares linked symbols with `dependencies.json`. An undeclared component fails the build. Every declared one needs a notice.
7. Dependencies are fetched only by exact commit, or by URL and SHA-256. `SKIA_ARCHIVE_DIR` allows an offline build.

### Manifests

`contracts/` is the single source. Generated files carry a "do not edit" line where the format allows it, and CI runs `drawctl contract check`.

| File | Defines | Generates |
|:-----------------------|:----------------------------|:-----------------------------|
| `commands.json` | 148 commands: selector, parameters, direction, tokens, thread safety, errors | `manifest.json`, selector table, argument checks, compatibility page, 4D test calls |
| `model.json` | Object types, 29 attributes, locks, units | Core enums, `DR SELECT BY ATTRIBUTE` tables |
| `errors.json`, `events.json`, `menu-commands.json` | Codes and English texts | Core tables, `constants.xlf`, string keys |
| `palette.json` | Palette colours with a `confirmed` flag | Palette table; the build warns while any entry is unconfirmed |
| `dependencies.json` | Versions, URLs, hashes, licences | `Skia.cmake` hashes, notices list, SBOM |
| `schemas/*.json` | Document and JSONL formats | Validator tests |

One entry of `commands.json`:

```json
{
  "selector": 94, "name": "DR MOVE", "theme": "Object Manipulation",
  "legacySyntax": "DR MOVE (area; scope; moveH; moveV; mode)",
  "syntax": "DR MOVE(&L;&L;&8;&8;&L)",
  "params": [
    {"name": "area", "legacyType": "Longint", "token": "&L", "dir": "in"},
    {"name": "scope", "legacyType": "Longint", "token": "&L", "dir": "in"},
    {"name": "moveH", "legacyType": "Number", "token": "&8", "dir": "in"},
    {"name": "moveV", "legacyType": "Number", "token": "&8", "dir": "in"},
    {"name": "mode", "legacyType": "Integer", "token": "&L", "dir": "in"}
  ],
  "returns": null, "threadSafe": true, "status": "exact",
  "errors": ["1", "2", "37", "38", "57", "58", "68"]
}
```

And the start of the generated `manifest.json`:

```json
{
  "name": "4D Draw",
  "id": 28410,
  "commands": [
    {"theme": "", "syntax": "_4D Draw", "threadSafe": false},
    {"theme": "4D Draw: Area Control", "syntax": "DR ADD TO BACKGROUND(&L;&L)", "threadSafe": true}
  ]
}
```

The selector is the position in this list, so a released order must never change.

### Release contents

```
Draw.bundle/Contents/Info.plist
Draw.bundle/Contents/MacOS/Draw
Draw.bundle/Contents/Windows64/Draw.4DX
Draw.bundle/Contents/Resources/manifest.json, constants.xlf, Internal Components/
DrawKit.4dbase/
THIRD-PARTY-NOTICES/  LICENSE  PROVENANCE.json
```

The macOS bundle is signed with a Developer ID, uses the hardened runtime and is notarized. The 4DX is Authenticode-signed. Reuse the 4D Chart pipeline for both.

## Acceptance tests

A milestone is accepted when all of its tests pass on macOS arm64 and Windows x64 in CI, and the hand checks are recorded. Coordinates are inches unless stated.

### Language and geometry

These run through `drawctl exec --check` and again inside tool4d. The first 72 requests are supplied as `conformance-core.jsonl`.

| ID | Test | Expected |
|:----|:------------------------------------|:------------------------------------|
| L1 | `contract check`, then load the plugin in tool4d | 148 commands plus the area, in order, no compiler error |
| L2 | Compile every example of the Language Reference after fixing its typographic slips | No error |
| L3 | Every command with area 9999 | Error 1, nothing else changed |
| L4 | Every scoped command with ID 9999 | Error 2 and the documented outputs |
| L5 | Rectangle (1,1)-(2,3), then `DR SIZE(1;1;2;2;1;1;1)` | Boundary 0.5, 0.5, 2.5, 3.5 |
| L6 | 1 × 1 square rotated 45 degrees about (4.5, 4.5) | Boundary 3.792893 to 5.207107 both ways |
| L7 | Rotate 45 absolute, then -90 relative; then 360 | 315; then error 15 and still 315 |
| L8 | Unit circle at the origin | Area 0.785398, perimeter 3.141593 |
| L9 | Ninety 4 degree arcs, radius 2 | Total area 12.566371 |
| L10 | Manual's diamond from relative lines | Area 0.5, perimeter 2.828427 |
| L11 | Manual's curve from (5,5) by (6,2), (2,6) to (2,3) | Passes through (3.875, 4) |
| L12 | `DR SET RULER(1;1;2;0.5;1;8)`, then 3 base units | 6 scale units, and back to 3 |
| L13 | `DR LOCK` with mask 2^n for each lock | `DR Get attribute lock` returns 1 for n only |
| L14 | Set a locked fill colour, alone and with a pattern | Error 38; then the pattern changes, the colour does not |
| L15 | `DR RGB to color(56683;2242;1698)` | `0xDD0806` on both platforms |
| L16 | `DR Index to color(8)` | `0x02ABEA` |
| L17 | Delete object 5, undo, draw a new one | The new ID is higher than any used before |
| L18 | Failing call inside `DR ARRAY TO ATTRIBUTE` halfway | No object changed; undo depth unchanged |
| L19 | `DR ON ERROR` method that itself causes an error | Called once |
| L20 | Eight preemptive workers, 1,000 draw-export cycles each | No error, crash or growth after the first 100 |

### Text

| ID | Test | Expected |
|:----|:------------------------------------|:------------------------------------|
| T1 | Text `A😀日本`, highlight 1 to 2 | Highlight 1 to 3; `DR Get text(-3)` returns the emoji |
| T2 | `Position` result passed to `DR SET HIGHLIGHT` in text with emoji before the match | The match itself is highlighted |
| T3 | Hebrew inside English, arrow keys across it | Caret order matches TextEdit on macOS |
| T4 | Japanese input: compose, convert, commit, then undo | One undo step; the composition never appears in the document |
| T5 | Close the form while composing | No crash; the host window works normally |
| T6 | A font that is not installed | Fallback drawn; the name survives saving |
| T7 | Fixed frame too small, then variable, then expand up | Clipped; grows down; grows up with the bottom edge fixed |

### Rendering, export and storage

| ID | Test | Expected |
|:----|:------------------------------------|:------------------------------------|
| R1 | Golden documents, one per object type and pattern | `diff` ratio 0 on the platform that made them; at most 0.5% across platforms, text excluded |
| R2 | PNG at scale 1, 2 and 3 | Exact pixel sizes; correct `pHYs`; 1 pt lines are 1, 2 and 3 pixels |
| R3 | PDF of pattern fills at 1,200 dpi | No seams between tiles; no raster image in the file |
| R4 | PDF of Japanese text | Text can be extracted; fonts are embedded |
| R5 | SVG export twice, and in Chrome, Safari and a 4D picture variable | Identical bytes; same look as PNG |
| R6 | SVG with patterns and rotated text | No black boxes; text elements hold the original characters |
| R7 | Switch dark appearance and `canvas`, then export | Same bytes as in light |
| R8 | Save to PNG, SVG, BLOB, Text and Object fields and reload | `DR Get document` equal, apart from `generator` |
| R9 | 1,000 random valid documents | Parse, serialize, parse: equal |
| R10 | 100,000 mutated files under AddressSanitizer | No crash, hang or change to the area |
| R11 | Old binary `.4DW`; `PICT` as a save type | 53; 52, and no file is written |
| R12 | Untrusted document with an expression that deletes a record | Nothing runs; the reference text is shown |
| R13 | Disk full or read-only folder while saving | Error -36 or -54; the old file is intact |

### Host

These need a real 4D form and are run on both platforms.

| ID | Test | Expected |
|:----|:------------------------------------|:------------------------------------|
| H1 | Area in a form at 100%, 150%, 200% and Retina | In place, upright, clipped, sharp |
| H2 | Drag the window between displays of different scale | Sharp again at the next redraw |
| H3 | `Open external window(...;"_4D Draw")` | Editor works; `$3` is -1 in the event method. Decides D1 |
| H4 | Two areas in one form | Separate selection, undo, focus and input |
| H5 | Tab in, Tab out, Edit menu, Undo | 4D's focus order holds; menu states are right |
| H6 | Autosave with field `Plan_`, new and existing records | Drawing follows the record |
| H7 | Bind width, height, rotation and fill to fields | Both directions; mixed selection writes -32000 |
| H8 | `DR ON MENU` that blocks Delete and forwards the rest | Delete does nothing; all others work |
| H9 | Print from code, from a form and as a 25-record merge | Right pages, one job where asked, record restored |
| H10 | Template saved on 4D Server, opened by a client | Loaded |
| H11 | Forms using Fluent UI on Windows and Liquid Glass on macOS | Same as H1 |
| H12 | Every menu item by keyboard in all five languages | Reachable; no clipped text |

### Tool, component and build

| ID | Test | Expected |
|:----|:------------------------------------|:------------------------------------|
| C1 | Each command with a missing, unknown and repeated option | Exit 2, nothing on standard output |
| C2 | 10,000 lines with one malformed | 10,000 responses, one fault with the right line, exit 3 |
| C3 | `exec` reading `../secret` | -54 |
| C4 | Every response against the response schema | Valid |
| K1 | Each DrawKit method compared with its `DR` calls | Equal documents |
| K2 | Three failing calls in one chain | Three entries in `errors`; the rest applied |
| K3 | Compile DrawKit and run it in a preemptive process | No error |
| B1 | Clean build with the network off and `SKIA_ARCHIVE_DIR` set | Succeeds |
| B2 | Dependency, export and notice checks | Only system libraries; only the entry points |
| B3 | Install the signed release on a clean machine without Xcode or Visual Studio | Text layout works, so the ICU data is found |
| B4 | One changed byte in a Skia archive | Configuration stops |

### Performance targets

These are goals to measure from M3, on an Apple M1 and a four-core Windows PC. They are not taken from measurements.

| Case | Target |
|:------------------------------------------|:-------------|
| Redraw, 1,000 objects, 1,200 × 800 pt at 2x | 33 ms at the 95th percentile |
| Drag one object among 5,000 | 33 ms per frame |
| Open a document with 10,000 objects | 1 s |
| 10,000 `DR Draw rectangle` calls offscreen | 1 s |
| Idle area | No redraw, no measurable CPU use |

## Milestones and risks

Each milestone ends in something that can be demonstrated in 4D. Do not start M4 before M1 and M2 pass, because they test the parts that could force a redesign.

1. **M1, host.** Empty area drawn by Skia in a form and an external window. Tests H1-H4, B1, B2. Settles D1 and D7, and confirms that Real functions return correctly with `:8`.
2. **M2, text.** One editable text box with Japanese input and embedded ICU data. Tests T1-T5, B3.
3. **M3, core.** All objects, units, scopes, locks, undo and the conformance runner. Tests L1-L20, C1-C4, R9.
4. **M4, output.** PNG, PDF, SVG, fields and files. Tests R1-R13.
5. **M5, editor.** All tools, menus, panels, dark appearance and languages. Tests T6, T7, H5, H8, H12.
6. **M6, database.** References, binds, autosave, templates, printing, merge. Tests H6, H7, H9, H10.
7. **M7, release.** DrawKit, manual, signing, performance. Tests H11, K1-K3, B4.

| Risk | Sign | Response |
|:-------------------------------|:--------------------------|:--------------------------|
| External windows no longer host plug-in areas | H3 fails at M1 | Provide a window form in DrawKit; list it as a compatibility gap |
| Windows forms move away from GDI contexts | Blank area with Fluent UI | Raise with 4D; keep the bitmap path separate from the context type |
| Old drawings look different | Users compare printouts | Settle D2 and D4-D6 from an original installation before M4 |
| ICU data adds about 10 MB to the plugin | Size at M2 | Accept, or build a reduced data file |
| Expressions behave differently in compiled mode | Tests at M6 | Document process variables and methods as the supported forms |
| Skia archives stop being published | No update for a security fix | Keep copies of the four archives; keep a script to build Skia from source |

## Sources

- *4D Draw 2004 Language Reference* and *4D Draw 2004 User Reference* (supplied)
- [4D Chart repository](https://github.com/miyako/4d-plugin-4D-Chart), its [plan](https://github.com/miyako/4d-plugin-4D-Chart/blob/main/docs/PLAN.md) and [compatibility notes](https://github.com/miyako/4d-plugin-4D-Chart/blob/main/docs/compatibility.md)
- [4D Plugin SDK](https://github.com/4d/4D-Plugin-SDK) and its page on [plug-in areas](https://developer.4d.com/4D-Plugin-SDK/CMU84478.HTM)
- [Open external window, 4D 2004](https://4d.developpez.com/documentation/4DDoc2004/CMU/CMU00309.HTM)
- [4D 21.1 LTS system requirements](https://us.4d.com/211-lts)
- [skia-pack](https://github.com/JetBrains/skia-pack), release m144-e2e6623374-4
