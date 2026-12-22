# Migrating from 4D Draw 2004

This guide is for projects that used the 4D Draw plug-in of 4D 2004 and now run, or will run, in 4D 21 LTS or later.

**In short:** your `DR` code runs as it is. Drawings saved by the old plug-in do not open, so export them from the old 4D first. A few things behave differently, and this page lists them all.

1. [What stays the same](#what-stays-the-same)
2. [Before you leave the old 4D](#before-you-leave-the-old-4d)
3. [Install](#install)
4. [Old drawings](#old-drawings)
5. [What works differently](#what-works-differently)
6. [External windows](#external-windows)
7. [Moving to the classes](#moving-to-the-classes)
8. [New things worth using](#new-things-worth-using)
9. [Checklist](#checklist)
10. [Questions](#questions)

## What stays the same

- All 142 commands, with their names, parameters and codes. [Compatibility](../compatibility.md) lists each one.
- The area type `_4D Draw`. Form areas keep working, with their object and variable names.
- Fields that load and save by themselves: an area `Plan` still uses the field `Plan_`.
- Error codes 1 to 79.
- Menu codes for `DR DO COMMAND`, `DR EXPERT COMMAND` and `DR ON MENU`.
- The 36 patterns, points, inches and centimetres, and angles.

## Before you leave the old 4D

The old plug-in is the only program that reads old drawings, so do this while it still runs.

1. Find where drawings are kept: `.4DW` files, templates, picture fields whose names end in `_`, BLOB fields.
2. Export them with [the method below](#old-drawings).
3. Keep a printed or PDF copy of a few important drawings, to compare.
4. Keep the old data file.

## Install

1. Convert the project to 4D 21 as usual.
2. Remove the old 4D Draw from `Plugins` and copy `Draw.bundle` there. Copy `DrawKit.4dbase` to `Components` if you want the classes.
3. Open the project and compile it.

The compiler may warn "Missing parameter in the plug-in procedure call" where old code leaves out the last parameters. The code works. Pass 0 or "" to silence the warning.

## Old drawings

The format of the old files was never published, so this plug-in cannot read them. `DR OPEN DOCUMENT` answers error 53, and so does `DR FIELD TO AREA` for a field that holds one. A picture field with an old drawing still shows its picture, if 4D can show PICT; new versions of 4D cannot on every system.

### Move them with two methods

The first runs in the **old** 4D and writes a drawing as a text file. The second runs in 4D 21 and builds it again.

What comes across: text, rectangles, rounded rectangles, ovals, arcs, lines, polygons and curves, with position, rotation, colours, patterns, line widths, endmarks, names, reference numbers, page size and units.

What does not:

| Lost | Instead |
|:--|:--|
| Groups | The objects come across, ungrouped |
| Pictures | A grey box marks the place. Place the picture again |
| Different styles in one text | The text gets one style. Mixed values become the default |
| Field and expression references | They come across as the text shown when you export. Show names before exporting, then insert them again |
| Binds, locks | Set them again in code |

**In the old 4D:** open or load the drawing in an area, then call `draw_export(area;path)`.

<!-- BEGIN sample draw_export -->
<a id="sample-port"></a>

```4d
// draw_export (area; path)   For the old 4D: uses only what 4D 2004 has.
C_LONGINT($1; $area)
C_TEXT($2; $path)
$area:=$1
$path:=$2
C_LONGINT($copy; $i; $k; $id; $type; $n; $a; $b; $c; $d; $e; $f)
C_TEXT($line; $t; $tab)
C_REAL($x1; $y1; $x2; $y2; $w)
C_TIME($file)
$tab:=Char(9)
$file:=Create document($path)
$copy:=DR New offscreen area
DR NEW DRAWING($copy)
DR AREA TO AREA($area; $copy; 3)
DR LOCK($copy; -1; -1; 0)
DR UNGROUP($copy; -1; -1)
ARRAY REAL($h; 0)
ARRAY REAL($v; 0)
ARRAY INTEGER($z; 0)
DR GET DOCUMENT SIZE($copy; $x1; $y1)
DR GET RULER($copy; $a; $b; $x2; $y2; $c)
SEND PACKET($file; "size"+$tab+String($a)+$tab+String($x1)+$tab+String($y1)+Char(13))
For ($i; 1; DR Count($copy; -1))
	$id:=DR Get ID($copy; -1; $i)
	$type:=DR Get object type($copy; $id)
	$line:=String($type)+$tab+String(DR Get rotation($copy; $id))+$tab+String(DR Get refnum($copy; $id))+$tab+DR Get name($copy; $id)
	DR ROTATE($copy; $id; 0; 0)  // positions are those of the object before rotation
	DR GET BOUNDARY($copy; $id; $x1; $y1; $x2; $y2)
	If ($type=9)
		DR GET LINE SPECS($copy; $id; $x1; $y1; $x2; $y2)
	End if
	$line:=$line+$tab+String($x1)+$tab+String($y1)+$tab+String($x2)+$tab+String($y2)
	$a:=0
	$b:=0
	If (($type#9) & ($type#3) & ($type#4))
		DR GET FILL ATTRIBUTES($copy; $id; $a; $b)
	End if
	$c:=0
	$d:=0
	$w:=0
	If (($type#1) & ($type#3) & ($type#4))
		DR GET LINE ATTRIBUTES($copy; $id; $c; $d; $w)
	End if
	$line:=$line+$tab+String($a)+$tab+String($b)+$tab+String($c)+$tab+String($d)+$tab+String($w)
	Case of
		: ($type=1)
			DR GET TEXT ATTRIBUTES($copy; $id; $a; $b; $c; $d; $e; $f)
			$t:=Replace string(DR Get text($copy; $id); $tab; " ")
			$t:=Replace string($t; Char(13); "¶")
			$line:=$line+$tab+DR Font name($a)+$tab+String($b)+$tab+String($c)+$tab+String($d)+$tab+String($e)+$tab+String($f)+$tab+$t
		: ($type=5)
			$line:=$line+$tab+String(DR Get corner rounding($copy; $id))
		: ($type=6)
			DR POLYGON TO ARRAY($copy; $id; $h; $v; $z)
			For ($k; 1; Size of array($h))
				$line:=$line+$tab+String($h{$k})+$tab+String($v{$k})+$tab+String($z{$k})
			End for
		: ($type=8)
			DR GET ARC SPECS($copy; $id; $a; $b; $x1; $y1; $x2; $y2)
			$line:=$line+$tab+String($a)+$tab+String($b)+$tab+String($x1)+$tab+String($y1)+$tab+String($x2)+$tab+String($y2)
		: ($type=9)
			DR GET ENDMARKS($copy; $id; $a; $b)
			$line:=$line+$tab+String($a)+$tab+String($b)
	End case
	SEND PACKET($file; $line+Char(13))
End for
CLOSE DOCUMENT($file)
DR DELETE OFFSCREEN AREA($copy)
```
<!-- END sample -->

**In 4D 21:**

<!-- BEGIN sample draw_import -->
<a id="sample-port"></a>

```4d
// Rebuilds a drawing from the file of draw_export. $encoding: "macintosh" or "windows-1252"
// for a file written by 4D 2004, "UTF-8" for one written by a later version.
#DECLARE($area : cs.Draw.Area; $file : 4D.File; $encoding : Text)
var $line; $decimal : Text
var $f : Collection
var $r : Collection  // the fields as numbers
var $i; $id : Integer
var $shape : cs.Draw.Shape
var $n : 4D.Function
GET SYSTEM FORMAT(Decimal separator; $decimal)
$n:=Formula(Num(Replace string($1.value; ","; "."); "."))
$area.clear()
For each ($line; Split string($file.getText($encoding; Document with CR); Char(Carriage return); sk ignore empty strings))
	$f:=Split string($line; Char(Tab))
	If ($f[0]="size")
		$area.units({k1: "in"; k6: "cm"; k11: "pt"}["k"+$f[1]]; {k1: "in"; k6: "cm"; k11: "pt"}["k"+$f[1]])
		$area.size($n.call(Null; {value: $f[2]}); $n.call(Null; {value: $f[3]}))
		continue
	End if
	$r:=$f.map($n)
	$shape:=Null
	Case of
		: ($r[0]=1)
			$shape:=$area.text(Replace string($f[19]; "¶"; Char(Carriage return)); $r[4]; $r[5]; $r[6]-$r[4]; $r[17]=1 ? $r[7]-$r[5] : 0)
			$shape.font(DR Font number($f[13])>0 ? $f[13] : ""; $r[14]; $r[15]; $r[9]).justify(["left"; "center"; "right"][$r[16]])
		: ($r[0]=5)
			$shape:=$area.rectangle($r[4]; $r[5]; $r[6]-$r[4]; $r[7]-$r[5]; $r[13])
		: ($r[0]=6)
			DR START POLYGON($area.ref)
			$i:=13
			While ($i<$f.length)
				If ($r[$i+2]=1)  // two control points, then the end of the curve
					DR POLYGON CURVE($area.ref; $r[$i]; $r[$i+1]; $r[$i+3]; $r[$i+4]; $r[$i+6]; $r[$i+7]; 0)
					$i+=9
				Else
					DR POLYGON LINE($area.ref; $r[$i]; $r[$i+1]; 0)
					$i+=3
				End if
			End while
			$shape:=$area.shape(DR End polygon($area.ref))
		: ($r[0]=7)
			$shape:=$area.oval($r[4]; $r[5]; $r[6]-$r[4]; $r[7]-$r[5])
		: ($r[0]=8)
			$shape:=$area.arc($r[17]; $r[18]; $r[15]; $r[16]; $r[13]; $r[14])
		: ($r[0]=9)
			$shape:=$area.line($r[4]; $r[5]; $r[6]; $r[7])
			$shape.endmarks(["none"; "start"; "end"; "both"][$r[14]]; $r[13]=2 ? "bar" : "arrow")
		Else   // a picture: a box marks its place
			$shape:=$area.rectangle($r[4]; $r[5]; $r[6]-$r[4]; $r[7]-$r[5]).fill("#DDDDDD")
	End case
	If ($shape#Null)
		If ($r[8]>0) & ($r[0]#1)
			DR SET FILL ATTRIBUTES($area.ref; $shape.id; $r[8]; $r[9])
		End if
		If ($r[10]>0)
			DR SET LINE ATTRIBUTES($area.ref; $shape.id; $r[10]; $r[11]; $r[12])
		End if
		$shape.name($f[3]).refnum($r[2])
		If ($r[1]#0)
			$shape.rotate($r[1])
		End if
	End if
End for each
```
<!-- END sample -->

```4d
$area:=cs.Draw.Area.new()
draw_import($area; File("/DATA/plan.txt"); "macintosh")
$area.save(File("/DATA/plan.4dw"))
$area.close()
```

These two methods are tested together in 4D 21: a drawing with every kind of object above comes back the same. `draw_export` uses only commands of 4D 2004, but **it has not been run in 4D 2004 itself**. Try it on a copy, with one drawing, and compare.

### Templates

An old template is a drawing too. Export it, build it in 4D 21, and save it with **File > Save as Template**.

## What works differently

### You will notice

| In 2004 | Now |
|:--|:--|
| Files are binary | Files are JSON. The extension is still `.4dw` |
| `DR SAVE DOCUMENT` writes PICT and PNTG | Error 52. Use `PNG`, `SVG`, `PDF` or `JPEG` |
| Dialogs are windows, and the code waits | Panels open inside the area, and `DR DO COMMAND` returns at once |
| A panel can open at any time | A panel that makes no sense now answers 69: Text Specifications with no text selected, for example |
| The coordinates panel accepts numbers | It only shows them. Double-click the object to type values |
| Text can be edited only at 100% | At any zoom. Error 48 never occurs |
| Prints as QuickDraw or GDI | Vectors on macOS, at least 300 dpi on Windows |
| `DR Font number` gives the system's number | A number for this session only. **Do not store it**: store the font's name |
| `DR AREA TO FIELD` of a picture field stores PICT | Stores PNG or SVG with the drawing inside |

### You may notice

- Names can have 255 characters; the limit was 31.
- Text positions count UTF-16 characters. An emoji is two, and a selection never cuts one in half.
- `DR COLOR TO RGB` gives the same values on both systems.
- An expression in a drawing from an outside file is not evaluated until you allow it. See [Expressions and safety](../manual/04-database.md#expressions-and-safety).
- A command that fails changes nothing.
- Areas smaller than 300 × 150 points show a button.
- Plug-in areas on printed forms need `SET PRINT OPTION(Legacy printing layer option; 1)` on Windows.

### Where the 2004 manual contradicts itself

| About | This plug-in |
|:--|:--|
| `DR SELECT` action 1 | Selects |
| The double-click event | 2048 |
| `DR ATTRIBUTE TO ARRAY`, no value | -32000 |
| `DR OPEN DOCUMENT`, file already open | -49 |
| Index colours magenta and yellow | Each has the colour its name says |
| `DR POLYGON CURVE` | A true Bézier curve, which passes slightly away from where the manual's text puts its middle |

## External windows

`Open external window` is no longer a command of 4D. It becomes `_O_Open external window` when you convert, and gives error 33. This is the one place where old code must change.

Before:

```4d
C_LONGINT(vDraw)
vDraw:=Open external window(50;50;850;650;8;"Plan";"_4D Draw")
DR OPEN DOCUMENT(vDraw;"plan.4DW";0)
```

After:

```4d
vWindow:=cs.Draw.Window.new({title: "Plan"; left: 50; top: 50; width: 800; height: 600})
vWindow.area.open(File("/DATA/plan.4dw"))
```

`vWindow.area.ref` is the area reference for your other `DR` commands. The process must keep running while the window is open.

## Moving to the classes

You do not have to. If you like, change one method at a time: both work on the same area.

Commands:

<!-- BEGIN lesson lesson1_commands -->
```4d
// The same with the commands of 4D Draw. Code written for the 2004 plug-in looks like this.
var $id : Integer
var $text : Text
DR NEW DRAWING($area.ref)
$id:=DR Draw rectangle($area.ref; 0.5; 0.5; 3.5; 2.5; 0; 0)
DR SET FILL ATTRIBUTES($area.ref; $id; 3; 0x00DCEBFA)  // pattern 3 is solid
DR SET LINE ATTRIBUTES($area.ref; $id; -1; 0x001F6FB4; 2)
DR SET NAME($area.ref; $id; "Box")
$id:=DR Draw oval($area.ref; 4; 0.5; 7; 2.5; 0)
DR SET FILL ATTRIBUTES($area.ref; $id; 3; 0x00FDE8D4)
DR SET LINE ATTRIBUTES($area.ref; $id; -1; 0x00C9621A; 2)
$id:=DR Draw text($area.ref; 0.5; 3; 7; 3; "Drawn with DR commands"; 0; 0)
DR SET TEXT ATTRIBUTES($area.ref; $id; DR Font number("Helvetica"); 24; 1; 1; -1; -1)
```
<!-- END lesson -->

Classes:

<!-- BEGIN lesson lesson1_shapes -->
```4d
// Lengths are in inches from the top left corner of the page.
$area.clear()
$area.rectangle(0.5; 0.5; 3; 2).fill("#DCEBFA").stroke("#1F6FB4"; 2).name("Box")
$area.oval(4; 0.5; 3; 2).fill("#FDE8D4").stroke("#C9621A"; 2)
$area.rectangle(0.5; 3; 3; 2; 0.4).fill("#E2F3E4").stroke("#2E8540"; 2)
$area.arc(5.5; 4; 1.5; 1; 30; 300).fill("#F3E3F7").stroke("#7B3FA0"; 2)
$area.text("Hello, 4D Draw"; 0.5; 5.4; 6.5).font("Helvetica"; 28; ["bold"]; "#1F2933").justify("center")
```
<!-- END lesson -->

| Commands | Classes |
|:--|:--|
| `DR New offscreen area`, `DR DELETE OFFSCREEN AREA` | `cs.Draw.Area.new()`, `.close()` |
| `DR Draw rectangle`: left, top, right, bottom | `.rectangle()`: left, top, **width, height** |
| `DR SET FILL ATTRIBUTES` with pattern 3 | `.fill("#DCEBFA")` |
| `DR SET LINE ATTRIBUTES` | `.stroke(colour; width; pattern)` |
| `DR SET TEXT ATTRIBUTES` with a font number | `.font("Helvetica"; 12; "bold")` |
| `DR SELECT BY ATTRIBUTE`, then scope 0 | `.named()`, `.all().where()` |
| `DR SET UPDATE MODE` off and on | `.batch(Formula(...))` |
| `DR Error` after each command | `.errors` at the end |

See [The DrawKit classes](../manual/06-drawkit.md).

## New things worth using

- **Export** to PNG, SVG and PDF. A PNG or SVG can still be edited in 4D Draw.
- **Undo** of 100 steps, or as many as you set.
- **Object fields**: a drawing as an object, which ORDA can query.
- **Preemptive processes**: draw on the server, many at once.
- **Pages of any size**, text in any script, dark appearance, five languages.
- **`DR Get object`**: everything about one object in one call.

## Checklist

- [ ] Old drawings and templates exported, a few compared
- [ ] `Open external window` replaced
- [ ] No font numbers stored in fields, files or constants
- [ ] No export to PICT or PNTG
- [ ] No code that expects a dialog to be finished after `DR DO COMMAND`
- [ ] `Legacy printing layer option` set before printing forms, on Windows
- [ ] Compiled without errors
- [ ] One print, one print merge and one save tested on each system you use

## Questions

**Can I use old and new 4D Draw together?** No. They have the same commands. Use one per project.

**Does it need a licence?** The plug-in is open source under the MIT licence and asks for no key.

**Can 4D 2004 open the new files?** No. Give it a picture.

**My code checks for `Char(13)` in text. Must I change it?** No. Text you get from a drawing has carriage returns, as before.
