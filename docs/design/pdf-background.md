# PDF page as a background

Status: **implemented and tested on macOS**, branch `draw-pdf`, 23 December 2026. Not built on Windows yet. A release
needs a [change in the shared pipeline](#before-a-release) first.

A floor plan, a site map or a form often arrives as a PDF. This design places one page of it in a
drawing, as a locked picture at the back. People then draw on top and connect their shapes to records
with [live data](live-drawings-and-connectors.md).

## Decided

| Question | Decision |
|:--|:--|
| Background or editable objects? | Background only |
| Which engine? | PDFium, on macOS and Windows |
| Picture or vectors? | Picture |
| Keep the original PDF in the drawing? | No |

The name is **Place PDF Page**. "Import" would promise that the content can be edited.

## For people using the editor

**File > Place PDF Page…** asks for a file, then shows one panel:

| Control | Default |
|:--|:--|
| Page, with a preview | 1 |
| Make the drawing as large as the page | On when the drawing is empty |
| Password | Shown only when the file needs one |

The page lands at the top left, in its real size, behind everything, and locked. It is one undo step.
A page that is larger than the drawing is never shrunk silently, because that would break the scale of
a plan.

To remove or move the page: click it, then clear its locks in **Object > Lock…**.

A locked object can't be dragged. So that a plan under the whole drawing is not in the way, a drag that starts on
such an object selects the shapes inside the rectangle, as on an empty place. This holds for every object whose
position is locked.

## For developers

Two new commands:

| Command | Result |
|:--|:--|
| `DR Get PDF pages (path; password)` | Object: `{pages: [{width; height}; …]}`, in points |
| `DR Place PDF page (area; path; page; options)` | Object ID of the picture |

| Option | Default | Meaning |
|:--|:--|:--|
| `dpi` | 200 | 72 to 600 |
| `x`, `y` | The ruler's origin | Position, in base units |
| `lock` | true | Locks every attribute |
| `resize` | false | Makes the drawing as large as the page |
| `password` | | Used once, never stored |

In DrawKit: `$area.placePdf($file; {page: 2})` and `$area.pdfPages($file)`. A PDF kept in a BLOB field must be written to a file first.

| Error | When |
|:--|:--|
| -43 | No such file |
| -54 | The password is missing or wrong |
| 52 | Not a PDF, or damaged |
| 58 | No such page, or an option out of range |
| 63 | With `resize`: the page is larger than a drawing can be |
| 69 | The PDFium library is missing |
| 76 | More than 100 million pixels at the `dpi` you asked for |

Without `dpi`, a page that would exceed 64 million pixels gets a lower resolution instead of an error.
An A0 page at 200 dpi has 62 million.

## What the picture contains

- What the page shows, on white paper, turned as the PDF says. Comments and stamps are included.
- No text, layers, links, attachments or hidden content of the PDF. A person who receives the drawing
  can't extract them. **What was visible stays visible.**
- PNG. If that is over 8 MB, also JPEG at quality 90, and the smaller one is kept. Scans need this.

It is an ordinary picture object, so the file version doesn't change, and older versions open it.

## Measured

Redrawing a 2400 × 1600 area on an Apple silicon Mac, with test plans of 6,000 lines at 200 dpi:

| | A1, 31 million pixels | A0, 62 million pixels |
|:--|:--|:--|
| PNG file | 5.3 MB | 6.7 MB |
| First time | 0.2 s | 0.3 s |
| Later, page zoomed out to 35% | 20 ms | 38 ms |
| Later, at 100% to 400% | 16 ms | 16 ms |

The goal is 33 ms. Only a zoomed-out A0 page misses it, by 5 ms. An A0 picture takes about 250 MB of
memory while it is shown.

PDFium itself, on the same Mac:

| | Open and draw | Picture |
|:--|:--|:--|
| Plan, A0, 62 million pixels | 0.4 s, and 0.4 s to write the PNG | 10.8 MB |
| Scan, A3 | 0.1 s | JPEG, 4.6 MB |

PNG files are written fast rather than small: the usual settings took 1.0 s and gave 13.1 MB.
Ten test files looked right, among them turned, cropped, protected, Arabic and Japanese pages.
All were made for the test. **No customer's plan or scan has been tried.**

## How it fits the code

| Part | Change |
|:--|:--|
| `cmake/Pdfium.cmake` (new) | Fetches a pinned version and checks its SHA-256, as `Skia.cmake` does |
| `render/Pdf.cpp` (new) | Page sizes, and a page as pixels. The only file that knows PDFium |
| `core/PdfPage.h/.cpp` (new) | The two commands, and what the panel calls |
| `ui/PdfPanel.cpp` (new) | The panel |
| `drawctl` | `drawctl pdf INPUT --page N --output OUT.png`, for tests |

- **One at a time.** PDFium is not thread-safe, so one lock covers all calls. The page is drawn before
  the drawing is locked, so other processes keep working.
- **Loaded on first use**, by its full path. A person who never places a PDF doesn't pay for it.
- **Without JavaScript.** Of the two builds offered, the one without the V8 engine is used.

### The library: separate file or built in?

| | Separate file | Built into the plugin |
|:--|:--|:--|
| Source | Ready-made, [pdfium-binaries](https://github.com/bblanchon/pdfium-binaries) | We must build it: they offer no static version |
| Risk | Signing, see below | Its copies of zlib, FreeType and others can clash with Skia's |
| Size | 16.2 MB macOS (both processors), 7.9 MB Windows; 7.3 and 3.9 MB compressed | About the same |

**Chosen: a separate file.** On macOS it is `Draw.bundle/Contents/Frameworks/libpdfium.dylib`, on Windows
`pdfium.dll` next to `Draw.4DX`. The macOS library needs macOS 13, the rest of the plugin macOS 11.

### Before a release

The Build workflow can't make a complete package yet. Its scripts are generated, so the change belongs in the
skills repository, not here:

- `scripts/package.py` accepts an exact list of files in `Draw.bundle`. Both libraries must be allowed in it,
  and brought along from the build jobs.
- `scripts/sign-package.sh` signs the plugin and the components' libraries. It must also sign
  `libpdfium.dylib`, before the bundle, or Apple's notarization rejects the package. On Windows, sign `pdfium.dll` too.

`tools/package_local.py` already does this for a local macOS package.

## Risks

- **Security updates.** PDF files come from outside, and an error in PDFium could crash 4D or worse.
  Shipping it means following its security fixes: update it in every release, and make a release when
  a serious one appears. This is the lasting cost of the choice.
- **Trust.** The ready-made files come from an independent project, not from Google. The checksum shows
  that a file didn't change, not that it was good. Building it ourselves removes this doubt.
- **Real files.** Nothing was tested with a customer's plan or scan.
- **Old macOS.** On macOS 11 and 12 PDF pages may not work. Not tested.

## Tests

1 to 5, 7 and 8 pass on macOS: `Draw/tests/pdf.cpp`, `Draw/tests/cli.py` and `test_pdf` in 4D. 8 was tried with `drawctl`.
Open: 6 needs Windows, 9 needs the pipeline.

| | Test | Expected |
|:--|:--|:--|
| 1 | Place a page, undo, redo, save, open | Same picture, still locked and at the back |
| 2 | Turned page, cropped page, A0, 1-point page | Right way up, right size |
| 3 | Password: missing, wrong, right | -54, -54, placed; not found in the saved file |
| 4 | Damaged files, made by changing bytes | An error, no crash |
| 5 | Search the saved drawing for text of the PDF | Not found |
| 6 | The same page on macOS and Windows | The same picture, apart from fonts missing in the PDF |
| 7 | Two processes placing pages at once | Both right |
| 8 | Library removed | 69; everything else works |
| 9 | Signed package on a clean Mac | Gatekeeper accepts it |

## Not included

- Editable objects or text from a PDF.
- Several pages at once. Call the command once per page.
- Replacing a page with a newer version while keeping its position.
- Snapping to lines of the plan.
