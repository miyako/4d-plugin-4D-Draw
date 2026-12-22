# Files, pictures and printing

## Formats

| Format | Use it for | Opens as a drawing again |
|:--|:--|:--|
| `.4dw` | Keeping drawings. JSON text | Yes |
| PNG | The web, mail, documents | Yes |
| SVG | The web, other drawing programs | Yes |
| PDF | Printing, sending | No |
| JPEG | Photos | No |

PNG and SVG files carry the drawing inside. Send a colleague the picture, and 4D Draw can still edit it. Export with `{embed: False}` to leave the drawing out.

## Save and open

<!-- BEGIN lesson lesson9_save -->
```4d
lesson5_flow($area)
var $file : 4D.File
$file:=tutorial_output().file("flow.4dw")
$area.save($file)
$area.clear()
$area.open($file)
```
<!-- END lesson -->

`DR SAVE DOCUMENT` and `DR OPEN DOCUMENT` do the same. With an empty path they show the system's dialog. Opening also places a picture that holds no drawing.

A bare file name means a file beside the database.

## Export

<!-- BEGIN lesson lesson9_export -->
```4d
lesson5_flow($area)
var $folder : 4D.Folder
$folder:=tutorial_output()
$area.save($folder.file("flow.png"); {scale: 3; background: "#FFFFFF"})
$area.save($folder.file("flow.svg"))
$area.save($folder.file("flow.pdf"))
```
<!-- END lesson -->

`DR Export to blob` and `.toBlob()` return the file instead of writing it. Options, all optional:

| Option | For | Meaning |
|:--|:--|:--|
| `scale` | PNG, JPEG | Pixels per point: 1 is 72 dpi, 4.17 is 300 dpi |
| `background` | PNG, SVG, JPEG | `"#RRGGBB"`. PNG is transparent and JPEG white without it |
| `quality` | JPEG | 1 to 100, 90 at first |
| `embed` | PNG, SVG | False leaves the drawing out |
| `textAsPaths` | SVG | True turns text into outlines, for programs without the font |
| `scope` | `.save()`, `.toBlob()` | -1 all objects, -2 the whole page |

`DR Area to picture` and `.toPicture()` give a 4D picture. `DR PICTURE TO AREA` takes one back.

## Pictures in a drawing

`DR PLACE PICTURE` keeps the original file: a JPEG is not compressed again, and an SVG stays sharp. `DR Objects to bitmap` turns objects into one picture.

## A PDF page as background

An architect's plan or a site map often comes as a PDF. Place one page behind the drawing, then draw on it:

![Rooms on a PDF plan](images/lesson12_rooms.png)

<!-- BEGIN lesson lesson12_place -->
```4d
// The page becomes a locked picture behind everything. "resize" makes the drawing as large as the page.
var $file : 4D.File
$file:=tutorial_plan()  // a PDF as an architect would send it
$area.clear().units("cm"; "m"; 0.75)
$area.placePdf($file; {page: 1; resize: true})
```
<!-- END lesson -->

The [last lesson of the tutorial](../../Samples/DrawTutorial/README.md) draws the rooms on it and links them to records. With commands, use `DR Place PDF page`. In the editor, use **File > Place PDF Page…**.

| Option | Without it | |
|:--|:--|:--|
| `page` | 1 | In `.placePdf()`. `DR Place PDF page` has a parameter for it |
| `dpi` | 200 | 72 to 600. A page over 64 million pixels gets less, unless you set it |
| `x`, `y` | The ruler's origin | The top left corner, in the unit of lengths |
| `lock` | True | |
| `resize` | False | Makes the drawing as large as the page |
| `password` | | For a protected PDF. It is not stored |

What to expect:

- The page becomes a **picture**. Its lines and text can't be edited, and it is less sharp than the PDF when you zoom in far. Use a higher `dpi` for small print.
- The drawing doesn't keep the PDF: no hidden text, links or layers go with it. What was visible stays visible.
- An A0 plan at 200 dpi adds about 10 MB to the drawing and takes 250 MB of memory while it is shown.
- A page keeps its real size, so a plan at 1:50 fits a drawing with the [scale](02-concepts.md) 1:50.
- PDF pages need macOS 13 or later, or Windows. If the PDFium library is missing from the plug-in, you get error 69.

A PDF in a BLOB field must be written to a file first.

## Print

<!-- BEGIN lesson lesson9_print -->
```4d
lesson5_flow($area)
var $saved : Object
$saved:=tutorial_pdf("printed.pdf")
$area.print()
tutorial_pdf_end($saved)
```
<!-- END lesson -->

`DR PRINT` uses the printer and settings that are current in 4D. Set them with `SET CURRENT PRINTER` and `SET PRINT OPTION`, or show the dialog with the last parameter. When the user cancels, the error is 55.

- A drawing larger than its page prints on several pages.
- `DR PRINT BACKGROUND` and `DR PRINT FOREGROUND` print one layer, for example on paper with a printed form.
- `DR EXPERT MODE` 666 and 667 collect several drawings into one job.
- macOS prints shapes and text as vectors. Windows prints a picture of at least 300 dpi.

**On a printed form**, put an area on the form and fill it in `On Printing Detail`. The area grows to its objects unless the preference `variable` is 0. The form needs its detail marker below the area. On Windows, first call `SET PRINT OPTION(Legacy printing layer option; 1)`: with 4D's newer printing layer, plug-in areas stay empty.
