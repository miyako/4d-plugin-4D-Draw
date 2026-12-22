# Styles, connectors and live data

Give shapes a finished look, join them with lines that follow, and let records decide the colours. All of it works in the editor and in code, and prints and exports like everything else.

A drawing that uses any of this is saved as **file version 2**. Without it, files stay version 1.

## Styles

A style sets the fill, line, corners, shadow and text colour in one step. Then it is forgotten: the drawing keeps only the attributes, and you can change each of them.

![Six styles and one of your own](images/lesson11_styles.png)

<!-- BEGIN lesson lesson11_styles -->
```4d
var $styles; $palettes : Collection
var $i : Integer
var $x; $y : Real
$area.clear()
$styles:=["classic"; "flat"; "card"; "outline"; "glass"; "blueprint"]
$palettes:=["ocean"; "forest"; "ocean"; "berry"; "sunset"; "slate"]
For ($i; 0; 5)
	$x:=0.4+(($i%3)*2.4)
	$y:=0.5+(($i\3)*1.5)
	$area.style($styles[$i]; $palettes[$i]; 1)  // for what is drawn from now on
	$area.rectangle($x; $y; 2; 1; 0)
	$area.text($styles[$i]; $x; $y+0.33; 2).font("Arial"; 18; "bold").justify("center")
End for
$area.style("")
// Your own style is an object. Shades change with the fill colour.
$area.oval(0.4; 3.6; 2; 1).style({fill: {color: "#F2A541"; gradient: {kind: "radial"; stops: [{at: 0; shade: 0.5}; {at: 1; shade: -0.1}]}}; \
	line: {color: "#B4371F"; width: 2; dash: [6; 3]}; shadow: {dy: 4; blur: 12; opacity: 0.35}})
$area.text("Your own"; 0.4; 3.95; 2).font("Arial"; 16; "bold"; "#5B2333").justify("center")
```
<!-- END lesson -->

- `Area.style()` sets the look of what you draw **from now on**. `Shape.style()` and `Selection.style()` change what is there.
- A palette has 8 colours: 1 to 5 are strong, 6 to 8 are pale. `pastel` has only pale ones. Without a palette, each object keeps its own colour.
- Texts turn white or dark, whichever is easier to read on the shape under them.
- `blueprint` always has the same blue.

In the editor, select objects and choose **Object > Styles**. The drawing shows each style as you try it.

![The Styles panel](images/styles-en.png)

### Single effects

`Shape.set()`, or `DR SET OBJECT`, sets one effect at a time. Null removes it.

```4d
$shape.set({shadow: {dy: 3; blur: 10; opacity: 0.25}})
$shape.set({fill: {gradient: {kind: "linear"; angle: 270; stops: [{at: 0; shade: 0.2}; {at: 1; shade: -0.1}]}}})
$shape.set({line: {dash: [6; 3]; cap: "round"}})
$shape.set({shadow: Null})
```

| Property | Values |
|:--|:--|
| `shadow` | `dx`, `dy`, `blur` in points; `color`; `opacity` 0 to 1 |
| `fill.opacity`, `line.opacity` | 0, see-through, to 1 |
| `fill.gradient` | `kind`: `linear` or `radial`. `angle`: 270 runs from top to bottom. `stops`: 2 to 8, each with `at` from 0 to 1 and either a `color` or a `shade` |
| `line.dash` | 2 to 8 lengths in points: dash, gap, dash, gap… |
| `line.cap`, `line.join` | `butt` or `round`; `miter` or `round` |
| `picture.adjust` | `brightness`, `contrast`, `saturation` from -1 to 1; `tint`, a colour; `blur` in points. The original picture is kept |
| `picture.cornerRadius` | Points |

A **shade** lightens (up to 1) or darkens (down to -1) the object's own fill colour. Change the colour and the whole gradient follows. A gradient needs fill pattern 3, solid.

## Connectors

A connector is a line attached to one or two objects. Move an object and the line follows.

![A flow chart with connectors](images/lesson11_connectors.png)

<!-- BEGIN lesson lesson11_connectors -->
```4d
var $step : Object
var $steps : Object
var $line : Object
$area.clear()
$steps:={}
For each ($step; [{name: "Order"; x: 0.4; y: 0.5; color: 1}; {name: "In stock?"; x: 2.9; y: 0.5; color: 3}; {name: "Ship"; x: 5.4; y: 0.5; color: 2}; \
	{name: "Buy"; x: 2.9; y: 2.3; color: 5}; {name: "Invoice"; x: 5.4; y: 3.4; color: 1}])
	$area.style("card"; "ocean"; $step.color)
	$steps[$step.name]:=$area.rectangle($step.x; $step.y; 1.7; 0.8; 0).name($step.name)
	$area.text($step.name; $step.x; $step.y+0.26; 1.7).font("Arial"; 15; "bold").justify("center")
End for each
$area.style("")
For each ($line; [{from: "Order"; to: "In stock?"}; {from: "In stock?"; to: "Ship"}; {from: "In stock?"; to: "Buy"}; {from: "Buy"; to: "Ship"; leave: "right"; arrive: "left"}; {from: "Ship"; to: "Invoice"}])
	// Without a port the line chooses its sides. It doesn't avoid other objects.
	$area.connect($steps[$line.from]; $steps[$line.to]; {route: "elbow"; endmarks: "end"; \
		from: {port: $line.leave=Null ? "auto" : $line.leave}; to: {port: $line.arrive=Null ? "auto" : $line.arrive; gap: 2}}).stroke("#3C4F65"; 1.5)
End for each
```
<!-- END lesson -->

| Option | Values |
|:--|:--|
| `route` | `straight`, `elbow` or `curve` |
| `endmarks`, `kind` | As for `.endmarks()` |
| `from`, `to` | `port`: `auto`, `top`, `right`, `bottom`, `left`, `center`. `gap`: points between the line and the object |
| `bend` | 0 to 1: where an elbow turns, 0.5 is the middle |

- `auto` picks the sides that face each other, and again after each move.
- A line does not avoid other objects. Choose the ports if it crosses one.
- Pass `{x; y}` instead of a shape for a free end.
- Delete an object, and its lines stay where they are.

With commands, draw a line and attach it:

```4d
$line:=DR Draw line($area; 0; 0; 1; 1; 0)
DR SET OBJECT($area; $line; {connector: {from: {object: $a}; to: {object: $b}; route: "elbow"}})
```

In the editor, choose the **Connector** tool and drag from one object to another. Drag an end to attach it elsewhere, or the middle of an elbow to move its bend. **Object > Connector** has the rest.

## Live data

A **live** drawing holds rules instead of values. Your code hands over the rows, and the drawing shows them.

![A plan that shows free seats](images/lesson11_live.png)

<!-- BEGIN lesson lesson11_live -->
```4d
// Drawn once. Each group is linked to a record, and its members have the rules.
var $room : cs.RoomsEntity
var $left; $top; $width; $height : Real
var $box; $name; $seats; $bar : cs.Draw.Shape
$area.clear().units("cm"; "m"; 0.75)
For each ($room; ds.Rooms.all())
	$left:=1+DR Scale to base($area.ref; $room.x)
	$top:=1+DR Scale to base($area.ref; $room.y)
	$width:=DR Scale to base($area.ref; $room.width)-0.15
	$height:=DR Scale to base($area.ref; $room.height)-0.15
	$box:=$area.rectangle($left; $top; $width; $height; 0.2).style("card"; "slate"; 6).rules([\
		{set: "fill.color"; when: [{field: "seats"; op: "="; value: 0}]; value: "#E2E8F0"}; \
		{set: "fill.color"; when: [{field: "free"; op: ">"; value: 0}]; value: "#A7DDB5"}; \
		{set: "fill.color"; value: "#F9C6C0"}])
	$name:=$area.text($room.name; $left; $top+0.3; $width).font("Arial"; 12; "bold"; "#1F2933").justify("center")
	$seats:=$area.text("?"; $left; $top+0.9; $width).font("Arial"; 10; "plain"; "#1F2933").justify("center").rules([\
		{set: "hidden"; when: [{field: "seats"; op: "="; value: 0}]; value: True}; \
		{set: "text"; value: "{free} of {seats} free"}])
	$bar:=$area.rectangle($left+$width-0.35; $top+0.2; 0.18; $height-0.4; 0.08).style("flat"; "ocean"; 1).rules([\
		{set: "hidden"; when: [{field: "seats"; op: "="; value: 0}]; value: True}; \
		{set: "level"; field: "used"}])
	cs.Draw.Selection.new($area; [$box.id; $name.id; $seats.id; $bar.id]).group().link("rooms"; $room.ID)
End for each
$area.showData("rooms"; ds.Rooms.all())
```
<!-- END lesson -->

When a record changes, hand over the rows again:

<!-- BEGIN lesson lesson11_refresh -->
```4d
// Run "A live plan" first. The record changes, and the drawing shows it.
var $room : cs.RoomsEntity
$room:=ds.Rooms.query("name = :1"; "Open space").first()
$room.taken:=$room.free=0 ? 9 : $room.seats
$room.save()
$area.showData("rooms"; ds.Rooms.all())
```
<!-- END lesson -->

1. **Link** an object to a source and a key: `.link("rooms"; $room.ID)`. Without a key, the reference number counts. Members of a group use the group's row.
2. Give it **rules**.
3. **Show** the data: `$area.showData("rooms"; ds.Rooms.all())`.

`showData` reads only the records and attributes that the drawing uses. It also takes a collection. With commands, use `DR SET DATA($area; {rooms: $rows})`; the key is the property `ID`, or another one with `{rooms: {key: "code"; rows: $rows}}`.

### Rules

```4d
{set: "fill.color"; when: [{field: "free"; op: ">"; value: 0}]; value: "#BFE8C5"}
{set: "fill.color"; field: "load"; scale: {from: [0; 50; 100]; to: ["#2E9E5B"; "#F2C94C"; "#D64545"]}}
{set: "text"; value: "{name}: {area;##0.0} m²"}
```

| Key | Meaning |
|:--|:--|
| `set` | What to change, from the next table |
| `when` | Conditions that must all be true. Left out: always |
| `value` | A fixed value, or |
| `field` | the column that holds the value |
| `scale` | With `field`: turns a number into a colour or another number |

For each attribute, **the first rule that applies counts**. End with a rule without `when` for "otherwise".

| `set` | Values |
|:--|:--|
| `fill.color`, `line.color`, `text.color`, `shadow.color` | `"#RRGGBB"` |
| `fill.pattern`, `line.pattern` | 1 to 36 |
| `fill.opacity`, `line.opacity`, `shadow.opacity` | 0 to 1 |
| `line.width` | Points |
| `text` | Text with `{column}` or `{column;format}`. `{{` writes a brace |
| `level` | 0 to 1: how much of the shape is filled, from the bottom. Not for arcs |
| `hidden` | True or False |

The operators are `=`, `#`, `<`, `<=`, `>`, `>=`, `in` (with a collection) and `empty`. A number never equals a text. Dates are texts such as `"2026-12-23"`, so they compare correctly.

Rules only compare. Put calculations in a computed attribute, as `free` in the tutorial:

```4d
// Class RoomsEntity
Function get free() : Integer
	return This.seats-This.taken
```

### What is saved

The rules are saved, the data is not. A drawing that opens without data shows its normal look. Live data changes colours and texts on screen, in print and in exports. It never changes positions or sizes, and it is not an undo step.

The area option `showData`, or **Database > Show Data**, turns the live look off.

In the editor, **Object > Data** edits the link and the rules of the selected objects. For the members of a group, set the rules before you group them, or in code.

![The Data panel](images/data-en.png)
