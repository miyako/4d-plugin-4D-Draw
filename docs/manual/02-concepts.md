# Concepts

## Areas

A drawing lives in an **area**. A Longint, the area reference, stands for it.

| | Made by | Ends |
|:--|:--|:--|
| Area on a form | A plug-in area on the form | When the form closes |
| Offscreen area | `DR New offscreen area`, or `cs.Draw.Area.new()` | `DR DELETE OFFSCREEN AREA`, or `.close()` |
| Area in its own window | `cs.Draw.Window.new()` | `.close()`, or the user closes the window |
| Default area, **-1** | Always there | Never |

What you set in area -1 applies to every area opened later: colours, fonts, page size, rulers, even objects.

Offscreen areas work in preemptive processes, so a server can draw in parallel. See [threads](#processes-and-threads).

## Objects

There are nine kinds of objects: text, rectangle, oval, arc, line, polygon, picture, bitmap and group. Each has an **ID** that never changes and is never used again in that drawing.

An object can also have a **name** and a **reference number**. Both are yours to use. Several objects can share a name. A reference number usually holds a record's ID.

Objects are ordered from back to front. Those in the **background** stay visible but cannot be selected.

## Scope

Most commands take a `scope`, which says what they act on.

| Scope | Objects | Error when there are none |
|--:|:--|--:|
| > 0 | The object with that ID, also inside a group | 2 |
| 0 | The selected objects | 37 |
| -1 | All objects | 46 |
| -2 | No object: the attributes of the *next* object drawn | |
| -3 | The highlighted characters of the text being edited | 56 |
| -4 | Foreground objects | 74 |
| -5 | Background objects | 75 |

-2 and -3 work only where they make sense: attributes for -2, text commands for -3. Error 57 says a command does not take that scope.

A command that reads one value from several objects gives it only when they all agree. When they differ, it gives -32000, or `*****` for text, and error 29.

## Units

Line width and text size are always in points (1/72 inch). Everything else uses the **base unit** of the area: inches at first, or centimetres or points.

The **scale unit** says what a length on paper stands for. The rulers and the coordinates panel show it.

![A desk at 1:50](images/lesson2_scale.png)

<!-- BEGIN lesson lesson2_scale -->
```4d
// 1 cm on paper is 0.5 m in the room. Draw in centimetres, read in metres.
var $desk : cs.Draw.Shape
$area.clear().units("cm"; "m"; 0.5)
DR SET DISPLAY($area.ref; 1; 1)  // rulers
$area.rectangle(1; 1; 12; 8).fill("#F7F9FB").stroke("#1F2933"; 3).name("Room")
$desk:=$area.rectangle(2; 2; DR Scale to base($area.ref; 1.6); DR Scale to base($area.ref; 0.8)).fill("#E8D5B5").stroke("#8A6D3B"; 1)
$area.text("Desk 1.60 × 0.80 m"; 2; 3.8; 5).font("Arial"; 10)
```
<!-- END lesson -->

`DR SET RULER` sets both units, `DR SET ORIGIN` moves the zero point. Neither moves an object on the page.

Angles are in degrees, counter-clockwise.

## Colours, patterns and fonts

A colour is a Longint, `0x00RRGGBB`. The classes also take `"#RRGGBB"`, `{red; green; blue}` and `{index}`, a place in 4D's palette.

A fill and a line each have a colour and a **pattern**. New shapes have pattern 2, white, so **setting a colour alone with `DR SET FILL ATTRIBUTES` shows nothing**: also pass pattern 3, solid. The classes do that for you.

![The 36 patterns](images/patterns.png)

Text has a font number, valid for this session only. Get it with `DR Font number("Arial")`. Drawings store the font's name, so they look the same elsewhere when that font is installed. Another font replaces a missing one, and the name is kept.

## Errors

`DR` commands do not stop your code or show a message. Ask `DR Error` after a command, or install a method with `DR ON ERROR`. A command that fails changes nothing.

![The error is returned, the code goes on](images/lesson10_errors.png)

<!-- BEGIN lesson lesson10_errors -->
```4d
var $text; $result : Text
$area.clear()
DR DELETE($area.ref; 99)
$result:="DR Error: "+String(DR Error($text))+" "+$text
// DrawKit collects errors and goes on
$area.rectangle(1; 1; 2; 1).fill("nonsense").stroke("#C2334D"; 3)
$result+=Char(Line feed)+"cs.Draw: "+$area.errors[0].message+" The line colour was still set."
$area.clearErrors()
```
<!-- END lesson -->

## Events

An area tells your code what the user does. Choose the events, then name a method:

<!-- BEGIN sample manual_events -->
<a id="sample-events"></a>

```4d
DR EVENT FILTER($area; 1024+128+256)  // selection changed, object moved, object resized
DR ON EVENT("on_draw_event")
```
<!-- END sample -->

<!-- BEGIN sample on_draw_event -->
<a id="sample-event"></a>

```4d
#DECLARE($area : Integer; $event : Integer; $table : Integer; $field : Integer)
Case of
	: ($event=1024)  // selection changed
		vName:=DR Count($area; 0)=1 ? DR Get name($area; 0) : ""
	: ($event=128) | ($event=256)  // moved or resized
		vChanged:=True
End case
```
<!-- END sample -->

The area's own object method also runs, with the form event `On Plug in Area`. `DR Last event` says which event it was. Commands raise no events, so the method can change the drawing.

[Events](reference/codes.md#events) lists the codes. At first an area sends only 8, when it loses the focus.

## Area options

`DR SET AREA OPTIONS` takes an object with the options to change. They belong to the area, not to the drawing.

<!-- BEGIN sample manual_options -->
<a id="sample-options"></a>

```4d
DR SET AREA OPTIONS($area; {language: "fr"; canvas: "adaptive"; expressions: "never"})
```
<!-- END sample -->

| Option | Values | At first |
|:--|:--|:--|
| `language` | `auto`, `en`, `ja`, `fr`, `de`, `es` | `auto`, 4D's language |
| `appearance` | `auto`, `light`, `dark` | `auto` |
| `canvas` | `paper`: the page keeps its colours. `adaptive`: in dark appearance the page is dark on screen, never in print | `paper` |
| `pictureFormat` | `png` or `svg`, for pictures given to 4D | `png` |
| `pictureScale` | Pixels per point in those PNG pictures, 1 to 8 | 2 |
| `bitmapDpi` | Resolution of `DR Objects to bitmap`, 72 to 1200 | 300 |
| `expressions` | `never`, `trusted`, `always`. See [Expressions](04-database.md#expressions-and-safety) | `trusted` |
| `showData` | False shows a [live drawing](08-styles-connectors-data.md#live-data) without its data | true |
| `undoLevels` | Steps the user can undo, 0 to 1000 | 100 |

## Processes and threads

Commands run in cooperative and preemptive processes, except 14 that need a form, a record or a printer. The reference marks them, and they answer 69 in a preemptive process.

<!-- BEGIN sample manual_worker -->
<a id="sample-worker"></a>

```4d
// In any process, preemptive ones included
var $area : cs.Draw.Area
var $picture : Picture
$area:=cs.Draw.Area.new()
$area.rectangle(0.5; 0.5; 3; 2).fill("#DCEBFA")
$area.text("Made on the server"; 0.5; 1.3; 3).justify("center")
$picture:=$area.toPicture()
$area.close()
```
<!-- END sample -->

`DR Error` is separate in each process. One area can be used from several processes: commands wait for each other.
