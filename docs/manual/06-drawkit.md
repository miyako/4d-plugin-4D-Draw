# The DrawKit classes

`DrawKit` is a 4D component that comes with the plug-in. Its classes, in `cs.Draw`, call the `DR` commands. They add nothing you could not do with the commands, but they read better in new code.

- Functions return the object they act on, so calls chain.
- Lengths are in the area's base unit: inches, or what `.units()` says.
- A colour is `"#RRGGBB"`, `{red; green; blue}`, `{index}` or a Longint.
- Leave a parameter out, or pass Null, to leave that attribute as it is.
- An error is added to `.errors` as `{code; message; command}` and the next call still runs. Look at `.ok` at the end.

![Objects aligned and grouped](images/lesson5_group.png)

<!-- BEGIN lesson lesson5_group -->
```4d
var $a; $b; $c; $group : cs.Draw.Shape
$area.clear()
$a:=$area.rectangle(0.5; 0.7; 1.5; 1).fill("#DCEBFA")
$b:=$area.oval(2.6; 1.3; 1; 1).fill("#FDE8D4")
$c:=$area.rectangle(4.2; 0.5; 1.2; 1.6).fill("#E2F3E4")
$group:=$area.all().align(""; "bottom").group()
$group.name("Skyline").lock(["deletion"]; True)
```
<!-- END lesson -->

## cs.Draw.Area

`cs.Draw.Area.new()` makes an offscreen area. Close it when done. `cs.Draw.Area.new(drawArea)` takes an area on a form.

`.ref` is the area reference for `DR` commands, `.errors` the errors so far.

<!-- BEGIN drawkit Area -->
| Function | |
|:--|:--|
| `.close()` | Deletes an offscreen area. An area on a form belongs to its form. Later calls add error 1. |
| `.ok` → Boolean | True when no error was collected. |
| `.clearErrors()` → cs.Draw.Area | Empties `.errors`. |
| `.clear()` → cs.Draw.Area | Empties the drawing: no objects, and the settings of a new one. |
| `.open($file)` → cs.Draw.Area | Opens a drawing (.4dw), or a PNG or SVG picture, in place of the area's. |
| `.save($file; $options)` → cs.Draw.Area | Saves in the format of the file's extension: .4dw, .png, .svg, .pdf or .jpg. `$options`, for exports: `{scale; quality; background; embed; textAsPaths; scope}`. |
| `.toBlob($format; $options)` → 4D.Blob | `"png", "svg", "pdf", "jpeg"` or `"4dw"`. Null on error. |
| `.toPicture($scope)` → Picture | Omitted: the whole page. -1 all objects, 0 the selected ones, or an object's ID. |
| `.document` → Object | The drawing as an object. Assign one to replace the drawing. |
| `.options($options)` → cs.Draw.Area | Any keys of DR SET AREA OPTIONS. |
| `.size($width; $height)` → cs.Draw.Area | The page's width and height. |
| `.units($base; $scale; $ratio)` → cs.Draw.Area | `$base`, the unit of lengths: `"in", "cm"` or `"pt"`. `$scale`, the unit drawn: also `"ft", "yd", "mi", "mm", "dm", "m", "dam", "km"`. `$ratio`: scale units for one base unit; 1 when omitted. `$area.units("cm"; "m"; 1)`  // 1 cm on paper is 1 m |
| `.origin($x; $y)` → cs.Draw.Area | The point that lengths are measured from, from the top left of the page's printable surface. |
| `.rectangle($x; $y; $width; $height; $corner)` → cs.Draw.Shape | `$corner` is the corner radius, 0 for square corners. |
| `.oval($x; $y; $width; $height)` → cs.Draw.Shape | The oval inside the rectangle. |
| `.arc($cx; $cy; $rx; $ry; $start; $length)` → cs.Draw.Shape | A wedge: degrees counter-clockwise from 3 o'clock. |
| `.line($x1; $y1; $x2; $y2)` → cs.Draw.Shape | From one point to the other. |
| `.polygon($points; $closed)` → cs.Draw.Shape | `$points`: [`{x; y}`], or [`{x; y; c1; c2}`] where c1 and c2, also `{x; y}`, are the control points of the curve that ends at the point. |
| `.text($text; $x; $y; $width; $height)` → cs.Draw.Shape | Without a height the frame follows the text; without a width it is as wide as the text. |
| `.picture($picture; $x; $y)` → cs.Draw.Shape | The picture at its own size, with its top left at the point. |
| `.shape($id)` → cs.Draw.Shape | Null if it does not exist. |
| `.named($name)` → cs.Draw.Selection | The objects with a name, back to front. |
| `.all()` → cs.Draw.Selection | Every object, back to front. |
| `.selected()` → cs.Draw.Selection | The objects the user has selected. |
| `.batch($formula)` → cs.Draw.Area | Runs `$formula` with this area as `$1` and draws the area once, when it ends in any way. |
| `.print($options)` → cs.Draw.Area | `{dialog; cancellable; layer: "all" \| "foreground" \| "background"}`. Cooperative processes only. |
<!-- END drawkit -->

`batch` draws the area once however much the formula does:

![1,200 objects](images/lesson10_batch.png)

<!-- BEGIN lesson lesson10_batch -->
```4d
// batch draws the area once, when the formula ends.
var $start : Integer
$start:=Milliseconds
$area.clear().batch(Formula(tutorial_mosaic($1)))
```
<!-- END lesson -->

## cs.Draw.Shape

One object. The drawing functions return it, and so do `.shape($id)` and `.at($index)`. `.id` is its ID and `.area` its area.

<!-- BEGIN drawkit Shape -->
| Function | |
|:--|:--|
| `.type` → Text | `"rectangle", "oval", "arc", "line", "polygon", "text", "picture", "bitmap"` or `"group"`. |
| `.bounds` → Object | `{left; top; right; bottom}` after rotation, without the line width. Null on error. |
| `.data` → Object | The object as DR Get object gives it. |
| `.exists` → Boolean | False once the object is deleted. |
| `.fill($color; $pattern)` → cs.Draw.Shape | The fill, or a text's color. A color alone also makes a `"none"` or white fill solid (pattern 3). |
| `.stroke($color; $width; $pattern)` → cs.Draw.Shape | The line: a color, a width in points, a pattern. |
| `.font($name; $size; $style; $color)` → cs.Draw.Shape | `$style`: `"bold"`, [`"bold"`; `"italic"`] or a style sum. `""` and 0 change nothing. |
| `.justify($value)` → cs.Draw.Shape | `"left", "center"` or `"right"`. |
| `.endmarks($at; $kind)` → cs.Draw.Shape | `$at`: `"none", "start", "end", "both"`. `$kind`: `"arrow"` or `"bar"`; `""` leaves it. |
| `.name($name)` → cs.Draw.Shape | Names it. |
| `.refnum($value)` → cs.Draw.Shape | Sets the reference number. |
| `.moveTo($x; $y)` → cs.Draw.Shape | The top left of the bounds. |
| `.moveBy($dx; $dy)` → cs.Draw.Shape | Moves by a distance. |
| `.resize($width; $height; $anchor)` → cs.Draw.Shape | `$anchor`, the point that stays: `"topLeft"` (default), `"top", "topRight", "left", "center", "right", "bottomLeft", "bottom", "bottomRight"`. |
| `.rotate($degrees; $relative)` → cs.Draw.Shape | Counter-clockwise, about the object's center; to an angle, or by one with `$relative`. |
| `.lock($attributes; $locked)` → cs.Draw.Shape | Attributes by the lock names: `"deletion", "size", "location", "fillColor"`…; [`"all"`] for all. |
| `.toFront()` → cs.Draw.Shape | In front of all others. |
| `.toBack()` → cs.Draw.Shape | Behind all others. |
| `.hide($hidden)` → cs.Draw.Shape | Hides it, or shows it with False. |
| `.delete()` | Deletes it. |
<!-- END drawkit -->

![Curves from points](images/lesson4_curves.png)

<!-- BEGIN lesson lesson4_curves -->
```4d
var $points : Collection
var $i : Integer
var $angle; $radius : Real
$area.clear()
$points:=[]
For ($i; 0; 9)  // a star
	$angle:=($i*36-90)*Degree
	$radius:=Mod($i; 2)=0 ? 1.4 : 0.6
	$points.push({x: 2+($radius*Cos($angle)); y: 2+($radius*Sin($angle))})
End for
$area.polygon($points; True).fill("#FFD766").stroke("#B7791F"; 2)
// c1 and c2 are the control points of the curve that ends at x, y
$area.polygon([{x: 5.5; y: 3.2}; \
	{x: 5.5; y: 1.4; c1: {x: 2.8; y: 1.8}; c2: {x: 4.4; y: 0}}; \
	{x: 5.5; y: 3.2; c1: {x: 6.6; y: 0}; c2: {x: 8.2; y: 1.8}}]; True).fill("#F6B8C1").stroke("#C2334D"; 2)
```
<!-- END lesson -->

## cs.Draw.Selection

Several objects, from `.all()`, `.named()`, `.selected()` or `.where()`. It is your own list: the user's selection does not change. `.ids` holds the IDs.

<!-- BEGIN drawkit Selection -->
| Function | |
|:--|:--|
| `.length` → Integer | How many members. |
| `.at($index)` → cs.Draw.Shape | The member at an index from 0, or Null. |
| `.each($formula)` → cs.Draw.Selection | Calls `$formula` for each member, with the Shape as `$1`. |
| `.bounds` → Object | The union of the members' bounds, or Null. |
| `.type` → Text | The common type, or `""` when they differ. |
| `.data` → Collection | The `data` of each member. |
| `.exists` → Boolean | True when the set has members and all of them exist. |
| `.where($attribute; $value)` → cs.Draw.Selection | The members with a value of an attribute: `"name", "refnum", "type"`, or any property of DR Get object, with a path such as `"fill.pattern"`. |
| `.group()` → cs.Draw.Shape | Makes one group and returns it. |
| `.align($horizontal; $vertical)` → cs.Draw.Selection | `"left", "center", "right"` and `"top", "middle", "bottom"`; `""` leaves that direction. |

These do to every member what they do to a shape: `toFront`, `toBack`, `fill`, `stroke`, `font`, `justify`, `endmarks`, `name`, `refnum`, `moveTo`, `moveBy`, `resize`, `rotate`, `lock`, `hide`, `delete`.
<!-- END drawkit -->

![Steps found by name](images/lesson5_named.png)

<!-- BEGIN lesson lesson5_flow -->
```4d
var $names; $colors : Collection
var $i : Integer
var $y : Real
$area.clear()
$names:=["Request"; "Review"; "Approve"; "Archive"]
$colors:=["#DCEBFA"; "#FDF3D0"; "#E2F3E4"; "#ECECF1"]
For ($i; 0; 3)
	$y:=0.5+($i*1.3)
	$area.rectangle(2.5; $y; 2.4; 0.8; 0.15).fill($colors[$i]).stroke("#334E68"; 1.5).name("Step")
	$area.text($names[$i]; 2.5; $y+0.27; 2.4).font("Helvetica"; 15; "bold"; "#243B53").justify("center")
	If ($i<3)
		$area.line(3.7; $y+0.8; 3.7; $y+1.3).stroke("#334E68"; 1.5).endmarks("end"; "arrow")
	End if
End for
$area.polygon([{x: 4.9; y: 2.2}; {x: 6; y: 2.2}; {x: 6; y: 0.9}; {x: 4.9; y: 0.9}]; False).fill("#FFFFFF"; 1).stroke("#C2334D"; 1.5)
$area.line(5.1; 0.9; 4.9; 0.9).stroke("#C2334D"; 1.5).endmarks("end"; "arrow")
$area.text("rejected"; 6.1; 1.45; 0.9).font("Helvetica"; 11; "italic"; "#C2334D")
```
<!-- END lesson -->

<!-- BEGIN lesson lesson5_named -->
```4d
// Run "A flow chart" first.
$area.named("Step").stroke("#7B3FA0"; 3)
```
<!-- END lesson -->

## cs.Draw.Style

A shared object, `cs.Draw.Style.me`, that turns names into the numbers the commands take.

<!-- BEGIN drawkit Style -->
| Function | |
|:--|:--|
| `.color($value)` → Integer | A color from `"#RRGGBB"` (or `"RRGGBB"`), `{red; green; blue}` (0-255), `{index}` (1-256, the 4D palette) or a Longint color. -1 for anything else, without an error. |
| `.rgb($color)` → Object | `{red; green; blue; hex}` of a color. |
| `.font($name)` → Integer | The session's number for an installed font family, or -1. |
| `.textStyle($value)` → Integer | A style sum from a number, a name or a collection of names: `"bold", "italic", "underline", "outline", "shadow", "plain"`. |
<!-- END drawkit -->

## cs.Draw.Window

A drawing in its own window. It replaces `Open external window`, which 4D 21 no longer has.

```4d
$window:=cs.Draw.Window.new({title: "Plan"; left: 80; top: 80; width: 900; height: 600})
$window.area.rectangle(1; 1; 6; 4)
```

The window belongs to the process that opens it, which must keep running: a process with a form on screen, or a worker.

<!-- BEGIN drawkit Window -->
| Function | |
|:--|:--|
| `.close()` | None |
<!-- END drawkit -->
