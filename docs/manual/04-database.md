# Working with records

## Draw records

Give each object the record's ID as its reference number, and you can go back from the object to the record.

![Rooms from a table](images/lesson6_plan.png)

<!-- BEGIN lesson lesson6_plan -->
```4d
// Each [Rooms] record becomes a rectangle with a label. The reference number is the record's ID.
var $room : cs.RoomsEntity
var $left; $top; $width; $height : Real
$area.clear().units("cm"; "m"; 0.75)
For each ($room; ds.Rooms.all())
	$left:=1+DR Scale to base($area.ref; $room.x)
	$top:=1+DR Scale to base($area.ref; $room.y)
	$width:=DR Scale to base($area.ref; $room.width)
	$height:=DR Scale to base($area.ref; $room.height)
	$area.rectangle($left; $top; $width; $height).fill($room.color).stroke("#334E68"; 2.5).name("Room").refnum($room.ID)
	$area.text($room.name; $left; $top+0.4; $width).font("Arial"; 12; "bold"; "#243B53").justify("center")
	$area.text(String($room.width*$room.height; "##0.0")+" m²"; $left; $top+1; $width).font("Arial"; 10; "plain"; "#52606D").justify("center")
End for each
```
<!-- END lesson -->

Later, colour the rooms by what the records say:

![Rooms with free seats are green](images/lesson6_find.png)

<!-- BEGIN lesson lesson6_find -->
```4d
// Run "A floor plan" first. Colours the rooms with free seats, and reads the record behind each.
var $shape : cs.Draw.Shape
var $room : cs.RoomsEntity
var $free : Integer
var $i : Integer
For ($i; 0; $area.named("Room").length-1)
	$shape:=$area.named("Room").at($i)
	$room:=ds.Rooms.get(DR Get refnum($area.ref; $shape.id))
	If ($room.seats>$room.taken)
		$shape.fill("#BFE8C5")
		$free+=$room.seats-$room.taken
	Else
		$shape.fill("#ECECF1")
	End if
End for
```
<!-- END lesson -->

To keep a drawing up to date without colouring objects one by one, use [live data](08-styles-connectors-data.md#live-data).

For many objects, arrays are faster than one command per object:

<!-- BEGIN lesson lesson6_arrays -->
```4d
// Run "A floor plan" first. One call reads an attribute of every object, one call writes it.
var $i : Integer
ARRAY REAL($width; 0)
ARRAY LONGINT($color; 0)
DR SELECT BY ATTRIBUTE($area.ref; 0; 3; "Room")  // attribute 3 is the name
DR ATTRIBUTE TO ARRAY($area.ref; 0; 5; $width)  // 5 is the width
DR ATTRIBUTE TO ARRAY($area.ref; 0; 13; $color)  // 13 the fill colour
For ($i; 1; Size of array($width))
	$color{$i}:=$width{$i}>5 ? 0x00FFD766 : 0x00DCEBFA
End for
DR ARRAY TO ATTRIBUTE($area.ref; 0; 13; $color)
```
<!-- END lesson -->

## Fields and expressions in text

A text can hold **references**. They show either their name or the value for the current record. **Database > Show Values** switches, and so does code 7006.

![A label with references](images/lesson8_label.png)

<!-- BEGIN lesson lesson8_label -->
```4d
// Positions are 0, 0: the field goes to the start of the text.
var $id : Integer
$area.clear().units("cm"; "cm"; 1)
ALL RECORDS([Rooms])
ORDER BY([Rooms]; [Rooms]name)
$area.rectangle(1; 1; 12; 7; 0.4).fill("#FFFFFF").stroke("#1F6FB4"; 3)
$area.rectangle(1; 1; 12; 1.6; 0.4).fill("#1F6FB4").stroke("#1F6FB4"; 3)
$id:=$area.text(" "; 1.5; 3.2; 11).font("Arial"; 30; "bold"; "#243B53").id
DR INSERT FIELD($area.ref; $id; 0; 0; Table(->[Rooms]); Field(->[Rooms]name); "")
$id:=$area.text(" seats"; 1.5; 5; 11).font("Arial"; 16).id
DR INSERT FIELD($area.ref; $id; 0; 0; Table(->[Rooms]); Field(->[Rooms]seats); "")
$id:=$area.text(" m²"; 1.5; 6; 11).font("Arial"; 16).id
DR INSERT EXPRESSION($area.ref; $id; 0; 0; "[Rooms]width*[Rooms]height"; "##0.0")
```
<!-- END lesson -->

The user inserts them with **Database > Paste Field** and **Reference**. `DR Place field` makes a new object from a field, also from a picture field.

Values are read when they are shown, when a drawing opens, when the record changes and for each record of a merge. Formats are 4D's: a name, a number, or a pattern such as `###,##0.00`.

### Expressions and safety

An expression is 4D code. A drawing from someone else could hold one that does harm, so the option `expressions` decides:

| Value | Evaluates |
|:--|:--|
| `never` | Nothing |
| `trusted`, at first | Expressions inserted in this session, or loaded from a field or template of this database |
| `always` | Everything, also from files and the clipboard |

An expression that is not evaluated shows as `<<expression>>`.

## Print merge

`DR PRINT MERGE` prints the drawing once per record of the current selection. The current record is the same afterwards.

<!-- BEGIN lesson lesson8_merge -->
```4d
// One page per record of the selection.
lesson8_label($area)
var $saved : Object
$saved:=tutorial_pdf("merge.pdf")
DR PRINT MERGE($area.ref; Table(->[Rooms]); 0; 0)
tutorial_pdf_end($saved)
```
<!-- END lesson -->

`tutorial_pdf` sends 4D's print job to a PDF file. To print on paper, leave it out.

## Keep a drawing in a field

| Field type | What is stored | Good for |
|:--|:--|:--|
| Picture | A picture with the drawing inside | Lists and reports show it, and it can be edited again |
| Object | The drawing as an object | ORDA queries inside the drawing |
| Text, BLOB | The same as JSON | |

### By itself

Name the area after the field: an area with the variable `plan` on a table form uses the field **`plan_`** of that table. The drawing loads and saves with the record. No code is needed.

### With commands

<!-- BEGIN lesson lesson9_field -->
```4d
// plan_ is a picture field, notes an object field. A picture field shows the drawing in any list.
lesson5_flow($area)
READ WRITE([Rooms])
ALL RECORDS([Rooms])
DR AREA TO FIELD($area.ref; -2; Table(->[Rooms]); Field(->[Rooms]plan_); 0)
SAVE RECORD([Rooms])
$area.clear()
DR FIELD TO AREA($area.ref; Table(->[Rooms]); Field(->[Rooms]plan_))
```
<!-- END lesson -->

The command fills the field. You save the record.

With an object field and ORDA, use `$area.document`:

```4d
$room.notes:=$area.document
$room.save()
```

## Binds

A **bind** keeps fields and the selected object in step while a table form is open. Select an object and the fields show its attributes. Change a field and the object follows.

<!-- BEGIN sample manual_bind -->
<a id="sample-bind"></a>

```4d
var $bind; $table : Integer
$table:=Table(->[Drawings])
$bind:=DR New bind
DR ADD TO BIND($bind; 5; $table; Field(->[Drawings]width))  // attribute 5 is the width
DR ADD TO BIND($bind; 13; $table; Field(->[Drawings]fill))  // 13 is the fill colour
DR ACTIVATE BIND($area; $bind; 1)  // 1: start from the drawing, 2: start from the fields
```
<!-- END sample -->

Binds work on the current record of a classic table form. In forms built with ORDA, use `DR ON EVENT` and the classes.
