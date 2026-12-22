# Legacy codes

These tables fix the numeric values that existing 4D code passes. They come from the appendixes of the 2004 reference; corrections are marked.

## Attribute and lock codes

One number identifies an attribute everywhere: in arrays, binds, `DR SELECT BY ATTRIBUTE` and locks. The `DR LOCK` mask is always 2 to the power of the attribute number.

| Code | Attribute | Ideal type | Can be set | Can be searched | Lock mask |
|---:|:----------|:-------|:------|:------|---:|
| 0 | id | Longint | no | no | 1 (deletion) |
| 1 | object type | Integer | no | yes | 2 (ungroup) |
| 2 | refnum | Longint | yes | yes |  |
| 3 | name | Text | yes | yes | 8 (name) |
| 4 | lock code | Longint | yes | no |  |
| 5 | width | Real | yes | no | 32 (size) |
| 6 | height | Real | yes | no |  |
| 7 | left | Real | yes | no | 128 (location) |
| 8 | right | Real | yes | no |  |
| 9 | top | Real | yes | no |  |
| 10 | bottom | Real | yes | no |  |
| 11 | rotation | Integer | yes | yes | 2048 (rotation) |
| 12 | fill pattern | Integer | yes | yes | 4096 (fill pattern) |
| 13 | fill color | Longint | yes | yes | 8192 (fill color) |
| 14 | line pattern | Integer | yes | yes | 16384 (line pattern) |
| 15 | line color | Longint | yes | yes | 32768 (line color) |
| 16 | line width | Real | yes | yes | 65536 (line width) |
| 17 | endmark kind | Integer | yes | no | 131072 (endmarks) |
| 18 | endmark end | Integer | yes | no |  |
| 19 | text font | Integer | yes | yes | 524288 (text font) |
| 20 | text size | Integer | yes | yes | 1048576 (text size) |
| 21 | text style | Integer | yes | yes | 2097152 (text style) |
| 22 | text justification | Integer | yes | yes | 4194304 (text justification) |
| 23 | text characters | Text | yes | no | 8388608 (text editing) |
| 24 | corner rounding | Real | yes | yes | 16777216 (corner rounding) |
| 25 | area | Real | no | no | 33554432 (shape) |
| 26 | perimeter | Real | no | no |  |
| 27 | visible | Integer | yes | yes |  |
| 28 | background | Integer | yes | yes |  |

## Object, unit and event codes

| Object type | Code |
|:----|---:|
| text | 1 |
| picture | 3 |
| bitmap | 4 |
| rectangle | 5 |
| polygon | 6 |
| oval | 7 |
| arc | 8 |
| line | 9 |
| group | 10 |

| Unit | Code | Points | Allowed as base unit |
|:----|---:|---:|:---|
| inch | 1 | 72 | yes |
| foot | 2 | 864 |  |
| yard | 3 | 2592 |  |
| mile | 4 | 4.56192e+06 |  |
| millimeter | 5 | 2.83465 |  |
| centimeter | 6 | 28.3465 | yes |
| decimeter | 7 | 283.465 |  |
| meter | 8 | 2834.65 |  |
| decameter | 9 | 28346.5 |  |
| kilometer | 10 | 2.83465e+06 |  |
| point | 11 | 1 | yes |

The manual prints double-click as 2043. That value is not a single bit and collides with other events, so the code is 2048. Existing 4D code that passes 2043 must be changed to 2048.

| Event | Code |
|:----|---:|
| area created | 1 |
| area deleted | 2 |
| area activated | 4 |
| area deactivated | 8 |
| object created | 16 |
| object deleted | 32 |
| command click | 64 |
| object moved | 128 |
| object resized | 256 |
| object rotated | 512 |
| selection changed | 1024 |
| double click | 2048 |
| object reshaped | 4096 |

## Error codes

Codes marked *reserved* keep their message but are never raised by this version.

| Code | Message | Note |
|---:|:-------------------------|:-----|
| 1 | Invalid 4D Draw area reference. |  |
| 2 | Invalid object ID. |  |
| 3 | Invalid font. |  |
| 4 | Invalid select action. |  |
| 5 | Invalid object index. |  |
| 6 | Invalid command number. |  |
| 7 | Invalid value in DR SELECT BY ATTRIBUTE. |  |
| 8 | Insufficient memory. |  |
| 9 | Invalid alignment code. |  |
| 10 | Invalid display code. |  |
| 11 | Invalid ungroup level. |  |
| 12 | Invalid color index. |  |
| 13 | Invalid RGB value. |  |
| 14 | The Clipboard does not contain a picture. |  |
| 15 | Invalid degree amount. |  |
| 16 | Default cannot be set for this attribute. |  |
| 17 | Invalid array type. |  |
| 18 | Invalid array size. |  |
| 19 | Invalid pattern index. |  |
| 20 | Invalid line width. |  |
| 21 | Invalid corner rounding amount. |  |
| 22 | Invalid attribute code. |  |
| 23 | Hot link was not found. | reserved |
| 24 | Invalid table or field number. |  |
| 25 | Invalid endmark type. |  |
| 26 | Invalid endmark end. |  |
| 27 | Invalid text justification. |  |
| 28 | Object(s) specified do not have this attribute. |  |
| 29 | Multiple values. |  |
| 30 | Picture was not created. |  |
| 31 | Invalid field type. |  |
| 32 | Invalid Scope in DR AREA TO AREA. |  |
| 33 | Objects were not copied. | reserved |
| 34 | Last point clicked has not been set. |  |
| 35 | DR Draw text requires at least one character. |  |
| 36 | Source and destination areas must be different. |  |
| 37 | There are no selected objects. |  |
| 38 | All of these objects have this attribute locked. |  |
| 39 | Could not get picture. |  |
| 40 | Could not set picture. |  |
| 41 | Invalid object boundary. | reserved |
| 42 | Invalid Bind ID. |  |
| 43 | This bind is currently in use. |  |
| 44 | This attribute already exists in this bind. |  |
| 45 | A hot link with that name and type already exists. | reserved |
| 46 | There are no objects in this document. |  |
| 47 | This operation cannot be performed on this type of object. |  |
| 48 | Text can only be edited at actual size. | reserved |
| 49 | Invalid polygon vertex number. |  |
| 50 | Polygons must have at least 3 vertices. |  |
| 51 | Not enough memory to complete operation. |  |
| 52 | Invalid file type. |  |
| 53 | The version of this 4D Draw document is no longer supported. |  |
| 54 | This 4D Draw document was created with a later version. |  |
| 55 | User cancelled dialog. |  |
| 56 | Not in text editing mode. |  |
| 57 | Invalid scope. |  |
| 58 | One or more values are out of range. |  |
| 59 | Not enough objects to create a group. |  |
| 60 | Invalid character positions. |  |
| 61 | Cannot edit rotated or flipped text. |  |
| 62 | Invalid coordinate(s). |  |
| 63 | Invalid document size. |  |
| 64 | Invalid object size. |  |
| 65 | Invalid hot link type. | reserved |
| 66 | Adding to this hot link would generate recursion in the hot link chain. | reserved |
| 67 | Invalid color value. |  |
| 68 | This operation would cause objects to be moved outside the document. |  |
| 69 | This command is disabled. |  |
| 70 | Invalid scaling values. |  |
| 71 | This object has editing locked. |  |
| 72 | This operation would cause the maximum number of objects to be exceeded. |  |
| 73 | All groups are locked. |  |
| 74 | There are no foreground objects. |  |
| 75 | There are no background objects. |  |
| 76 | Bitmapped image is too large. |  |
| 77 | There are no visible objects. |  |
| 78 | There are no invisible objects. |  |
| 79 | There are no files. |  |
| 80 | Zoom percentage is out of range. |  |
| 81 | Pathname exceeds 255 characters. | reserved |
| 82 | This polygon needs a starting point. |  |
| 32767 | Miscellaneous error. |  |
| -36 | Input/output error. |  |
| -43 | File not found. |  |
| -49 | File is already open. |  |
| -54 | Permission denied. |  |

## Menu and tool codes

| Menu | Item | Code |
|:----|:--------------|:----|
| File | New... | 1001 |
| File | Open... | 1002 |
| File | Save | 1003 |
| File | Save as... | 1004 |
| File | Save as Template | 1006 |
| File | Page Setup | 1008 |
| File | Print | 1009 |
| File | Go to Full Page | 1011 |
| File | Print Merge | 1012 |
| File | Import... | 1013 |
| File | Export Selection as... | 1014 |
| Edit | Undo | 2001 |
| Edit | Cut | 2003 |
| Edit | Copy | 2004 |
| Edit | Paste | 2005 |
| Edit | Clear | 2006 |
| Edit | Duplicate | 2007 |
| Edit | Select All | 2009 |
| Text | Font menu | 3001 |
| Text | Individual font names | 8001-8999 |
| Text | Size menu | 3002 |
| Text | Individual font sizes | 9001-9999 |
| Text | Style menu | 3003 |
| Text | Plain | 10001 |
| Text | Bold | 10002 |
| Text | Italic | 10003 |
| Text | Underline | 10004 |
| Text | Outline | 10005 |
| Text | Shadow | 10006 |
| Text | Justification menu | 3004 |
| Text | Left | 11001 |
| Text | Center | 11002 |
| Text | Right | 11003 |
| Text | Specifications... | 3005 |
| Object | Fill Pattern menu | 4001 |
| Object | Individual fill patterns | 12001-12036 |
| Object | Fill Color menu | 4002 |
| Object | Individual fill colors | 13001-13256 |
| Object | Line Pattern menu | 4004 |
| Object | Individual line patterns | 14001-14036 |
| Object | Line Color menu | 4005 |
| Object | Individual line colors | 15001-15256 |
| Object | Line Width menu | 4007 |
| Object | Hairline | 16001 |
| Object | 1 pt. | 16002 |
| Object | 2 pts. | 16003 |
| Object | 4 pts. | 16004 |
| Object | 6 pts. | 16005 |
| Object | Other | 16006 |
| Object | Endmarks menu | 4008 |
| Object | No Endmarks | 17001 |
| Object | Start | 17002 |
| Object | End | 17003 |
| Object | Both Ends | 17004 |
| Object | Arrow endmark | 17006 |
| Object | Bar endmark | 17007 |
| Object | Smooth | 4010 |
| Object | Unsmooth | 4011 |
| Object | Reshape | 4012 |
| Object | Rotate | 4013 |
| Object | Round corners... | 4015 |
| Object | Lock | 4017 |
| Object | Attributes | 4018 |
| Object | Hide | 4020 |
| Object | Show All | 4021 |
| Arrange | Bring to Front | 5001 |
| Arrange | Send to Back | 5002 |
| Arrange | Move Forward | 5003 |
| Arrange | Move Backward | 5004 |
| Arrange | Align Objects | 5006 |
| Arrange | Align to Grid | 5007 |
| Arrange | Flip Horizontal | 5009 |
| Arrange | Flip Vertical | 5010 |
| Arrange | Group | 5011 |
| Arrange | Ungroup | 5012 |
| Arrange | Add to Background | 5014 |
| Layout | Actual Size | 6001 |
| Layout | Fit to Window | 6002 |
| Layout | Reduce | 6003 |
| Layout | Enlarge | 6004 |
| Layout | Display menu | 6006 |
| Layout | Rulers | 18001 |
| Layout | Ruler Lines | 18002 |
| Layout | Page Breaks | 18003 |
| Layout | Coordinates | 18004 |
| Layout | Menu Bar | 18005 |
| Layout | Tool Palette | 18006 |
| Layout | Scroll Bars | 18007 |
| Layout | Snap to Grid | 6008 |
| Layout | Drawing Size | 6010 |
| Layout | Set Up Rulers | 6011 |
| Layout | Set Preferences | 6012 |
| Layout | Release Background | 6014 |
| Database | Paste Field | 7001 |
| Database | Format | 7002 |
| Database | Reference | 7003 |
| Database | Unreference | 7004 |
| Database | Show Values/Show References | 7006 |
| Database | Binding | 7014 |
| Tools | Pointer | 1 |
| Tools | Text | 2 |
| Tools | Line | 3 |
| Tools | Rectangle | 4 |
| Tools | Round rectangle | 5 |
| Tools | Oval/Circle | 6 |
| Tools | Arc | 7 |
| Tools | Polygon | 8 |
| Tools | Freehand | 9 |

The manual prints individual line patterns as 14001-14256, but only 36 patterns exist. Codes above 14036 raise error 6.

## First 16 palette colours

The values at index 4, 7 and 8 match the red, blue and cyan rows of the manual's colour table, and index 8 is what the manual calls light blue. The manual's magenta and yellow rows are swapped.

| Index | RGB |
|---:|:---|
| 1 | #FFFFFF |
| 2 | #FCF305 |
| 3 | #FF6402 |
| 4 | #DD0806 |
| 5 | #F20884 |
| 6 | #4600A5 |
| 7 | #0000D4 |
| 8 | #02ABEA |
| 9 | #1FB714 |
| 10 | #006411 |
| 11 | #562C05 |
| 12 | #90713A |
| 13 | #C0C0C0 |
| 14 | #808080 |
| 15 | #404040 |
| 16 | #000000 |
