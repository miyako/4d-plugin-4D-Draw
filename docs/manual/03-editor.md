# The editor

![The editor](images/editor-en.png)

## Select and change

| Do this | To |
|:--|:--|
| Click, Shift-click | Select an object; add or remove one |
| Drag from an empty place | Select the objects inside the rectangle. With Command (Ctrl on Windows), also those it touches |
| Option-drag (Alt) from an empty place | Select what the line crosses |
| Drag an object | Move it |
| Drag a handle | Resize. Shift keeps the proportions |
| Double-click | Open its attributes |
| Arrow keys | Move by one pixel. With Control on macOS or Shift on Windows, by one grid step |
| Command or Ctrl + arrow keys | Resize the same way |
| **Object > Rotate** | Show round handles to turn the object. Shift turns by 15° |
| **Object > Reshape** | Show the points of a polygon. Command-click (Ctrl) adds one, Command-Option-click (Ctrl-Alt) removes one |

A shape with no fill is selected by its outline.

## Draw on a plan

**File > Place PDF Page…** puts one page of a PDF behind the drawing, in its real size. Choose the page, then **OK**.

![The Place PDF Page panel](images/pdf-en.png)

The page is a locked picture: it doesn't move while you draw on it, and a drag that starts on it selects the shapes inside the rectangle. To move or remove it, click it, clear its locks in **Object > Lock…**, and then drag or delete it. [More about PDF pages](05-files-and-printing.md#a-pdf-page-as-background).

## Draw

Choose a tool, then drag. The tool returns to the pointer after one object; double-click a tool to keep it.

- **Shift** makes squares, circles and lines at 45°.
- **H** or **V** locks one direction. `DR SET GLOBAL PREFERENCES` changes the keys.
- **Polygon**: click each corner. Click the first corner again to close it. Press Enter or double-click to leave it open.
- **Connector**: drag from one object to another. The line [stays attached](08-styles-connectors-data.md#connectors).
- **Freehand**: drag. End where you began to close the shape. **Object > Smooth** rounds it.

## Write

Choose the text tool and click a text to edit it, or an empty place to start one. Input methods for Japanese, Chinese and Korean work in place. Select characters to give them their own font, size, style or colour.

A **variable** frame is as tall as its text. A **fixed** frame hides what does not fit. **Text > Specifications** switches between them.

![Text wraps to its frame](images/lesson3_frames.png)

Rotated text must be turned back to 0° before it is edited.

## Panels

Commands that need more than a click open a panel inside the area.

![The Attributes panel](images/panel-en.png)

**Object > Styles** gives the selection a [ready-made look](08-styles-connectors-data.md#styles). **Object > Data** ties it to [your records](08-styles-connectors-data.md#live-data).

**OK** is one undo step. **Cancel** changes nothing. An empty value means the selected objects differ; leave it empty to keep them different.

## Decide what the user gets

`DR DISPLAY OPTIONS` shows and hides parts of the editor, by [sum](reference/codes.md#display-items):

<!-- BEGIN lesson lesson7_editor -->
```4d
lesson5_flow($area)
DR SET ENTERABLE($area.ref; 1; 0)
DR DISPLAY OPTIONS($area.ref; 1+8+16+32+64+2048; 1)  // rulers, coordinates, menus, tools, scroll bars, zoom
DR SELECT($area.ref; -1; 0)
DR SELECT($area.ref; $area.named("Step").at(1).id; 1)
```
<!-- END lesson -->

For a drawing the user may look at but not change:

<!-- BEGIN lesson lesson7_viewer -->
```4d
lesson5_flow($area)
DR DISPLAY OPTIONS($area.ref; 1+8+16+32; 0)
DR SET ENTERABLE($area.ref; 0; 0)
```
<!-- END lesson -->

| To | Use |
|:--|:--|
| Remove single menu items | `DR EXPERT MODE` and `DR EXPERT COMMAND` |
| Replace what a menu item does | `DR ON MENU`. Your method gets the area, the code and the modifier keys, and calls `DR DO COMMAND` when the item should do its normal work |
| Run a menu item from code | `DR DO COMMAND` with its [code](reference/codes.md#menu-and-tool-codes) |
| Protect an object, or one of its attributes | `DR LOCK` |
| Set what new areas start with | The same commands with area -1, or a template |

## Small areas and the full window

An area smaller than 300 × 150 points shows a button. It opens the drawing in a large window. The second value of `DR SET ENTERABLE` turns this off. **File > Go to Full Page** opens the same window for any area.

## Templates

**File > Save as Template** saves the drawing beside the project as `<area name>_.4DW`. An area with that name then starts with it.

## Languages

The editor speaks English, Japanese, French, German and Spanish. It follows 4D unless you set the `language` [option](02-concepts.md#area-options).

![The editor in Japanese, dark](images/editor-ja.png)
