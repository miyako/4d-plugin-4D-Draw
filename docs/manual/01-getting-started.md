# Getting started

## Install

1. Copy `Draw.bundle` to the `Plugins` folder of your project, beside `Project`. Create the folder if needed.
2. To use the classes, copy `DrawKit.4dbase` to the `Components` folder.
3. Restart 4D.

`DR` commands and the plug-in area **4D Draw** are now available. The classes are in `cs.Draw`.

On macOS and Windows the same `Draw.bundle` folder is used: it holds both programs.

## Draw something

Run this method. It draws in an offscreen area, which nobody sees, and saves a picture on the desktop.

```4d
var $area : cs.Draw.Area
$area:=cs.Draw.Area.new()
$area.rectangle(1; 1; 3; 2).fill("#DCEBFA").stroke("#1F6FB4"; 2)
$area.text("Hello"; 1; 1.8; 3).font("Helvetica"; 28; "bold").justify("center")
$area.save(Folder(fk desktop folder).file("hello.png"))
$area.close()
```

Positions are in inches from the top left corner of the page. [Units](02-concepts.md#units) shows how to use centimetres.

## Put an area on a form

1. In the form editor, add a **Plug-in Area**.
2. In its properties, set **Type** to **4D Draw**.
3. Give it a variable, for example `drawArea`. The variable must be a Longint: `var drawArea : Integer`.

Run the form. The area has menus and tools, and the user can draw.

The variable holds the area reference. Pass it to any `DR` command, or to `cs.Draw.Area.new(drawArea)`.

```4d
Case of 
	: (FORM Event.code=On Load)
		SET TIMER(1)  // the area is ready after On Load
	: (FORM Event.code=On Timer)
		SET TIMER(0)
		DR OPEN DOCUMENT(drawArea; File("/RESOURCES/plan.4dw").platformPath; 0)
End case 
```

## Two ways to write it

Every example can be written with classes or with commands. They draw the same objects, and you can mix them: `$area.ref` is the reference the commands need.

![Five objects](images/lesson1_shapes.png)

With the DrawKit classes:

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

With the commands:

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

## Learn by doing

The [tutorial project](../../Samples/DrawTutorial/README.md) has 10 lessons. Each step shows its code beside the drawing it makes.
