# Command contracts

Every one of the 142 commands in the 2004 reference is listed, followed by 6 extensions. The first manifest entry is the plugin area `_4D Draw` (selector 1); commands follow in this order from selector 2.

**How to read the table.** *Adapted* means the call works with the difference stated. *Main process only* means `threadSafe: false`. The Errors column lists the codes the command may raise, besides 8 and 51 (memory), 69 (not allowed in this process) and 32767. `<0` stands for the file codes -36, -43, -49 and -54. Every scoped command also follows the shared scope rules in the Specification tab.


## Area Control

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR ADD TO BACKGROUND (area; scope) | `(&L;&L)` | 1, 2, 37, 57, 74 | Sets background on scope, deselects it. Already-background objects are unchanged. |
| DR DO COMMAND (area; command) | `(&L;&L)` | 1, 6, 69 | Adapted. Runs a menu code (Legacy codes tab) or tool code 1-9. Dialog commands open a panel and return at once. Never calls the DR ON MENU method. |
| DR Error {(message)} → Integer | `(&T):L` | none | Returns the code of the last DR command in this 4D process and its message. Does not reset it. 0 when that command succeeded. Out: message. |
| DR EVENT FILTER (area; mask) | `(&L;&L)` | 1 | mask is a bit sum; -1 all, 0 none. Default mask is 8. area -1 sets the default for new areas. |
| DR EXPERT COMMAND (area; command; status) | `(&L;&L;&L)` | 1, 6, 58 | status 0 enables, 1 disables. Takes effect while expert mode is on. DR DO COMMAND still runs a disabled item. |
| DR EXPERT MODE (area; mode) | `(&L;&L)` | 1, 58 | Adapted. 0/1 expert mode; 666/667 start/flush one print job per process. 667 with nothing queued is a no-op. |
| DR GET AREA BOUNDARY (area; left; top; right; bottom) | `(&L;&8;&8;&8;&8)` | 1 | Visible document rectangle, base units from the origin. Offscreen area: the document rectangle. Out: left, top, right, bottom. |
| DR Get update mode (area) → Integer | `(&L):L` | 1 | 0 off, 1 on. |
| DR GET MOUSE (area; horizontal; vertical) | `(&L;&8;&8)` | 1 | Main process only. Pointer position now, base units from the origin, button state ignored. Sets OK. Offscreen area: OK=0, outputs unchanged. Out: horizontal, vertical. |
| DR Get zoom (area) → Number | `(&L):8` | 1 | Percent, 100 = actual size. |
| DR LAST CLICK (area; horizontal; vertical) | `(&L;&8;&8)` | 1, 34 | Position of the last mouse-down, not mouse-up. Error 34 when nothing was clicked. Out: horizontal, vertical. |
| DR Last event (area) → Longint | `(&L):L` | 1 | One event code; 0 when none has occurred. |
| DR MENU STATUS (area; command; checked; active; name) | `(&L;&L;&L;&L;&T)` | 1, 6 | Adapted. checked, active 0/1; name in the area's interface language. 7006: checked=1 while values are shown. Out: checked, active, name. |
| DR ON ERROR (method) | `(&T)` | none | Installs a per-process method: $1 area (0 if none), $2 code, $3 text. \"\" removes it. Not called re-entrantly. |
| DR ON EVENT (method) | `(&T)` | none | Main process only. Global method: $1 area, $2 event, $3 table (-1 external window), $4 autosave field (0 none). Runs before the object method. |
| DR ON MENU (area; method) | `(&L;&T)` | 1 | Main process only. The method replaces the default action; it calls DR DO COMMAND to perform it. $3 is the modifier sum. area -1 = all areas. |
| DR REDRAW (area) | `(&L)` | 1 | Forces one redraw even when update mode is 0. |
| DR RELEASE BACKGROUND (area) | `(&L)` | 1, 75 | Clears background on every object; z-order and position are unchanged. |
| DR REMOVE FROM BACKGROUND (area; objectID) | `(&L;&L)` | 1, 2 | Clears background on one object; error 2 when it does not exist. An object not in the background is unchanged. |
| DR SCROLL DOCUMENT (area; horizontal; vertical; mode) | `(&L;&8;&8;&L)` | 1, 58 | mode 0: puts the point at the view's top left. mode 1: offsets the view. Clamped to the scrollable range. |
| DR SET ENTERABLE (area; mode{; buttonMode}) | `(&L;&L;&L)` | 1, 58 | mode 0: scroll and copy only. Language commands still work. buttonMode 0 allows the button display under 300 x 150 pt. |
| DR SET UPDATE MODE (area; mode) | `(&L;&L)` | 1, 58 | 0 suspends drawing of the area; 1 resumes and redraws once. |
| DR ZOOM (area; zoom; horizontal; vertical; placement) | `(&L;&8;&8;&8;&L)` | 1, 58, 80 | Adapted. Range 5-6400 percent. placement 0 centres the point, 1 puts it at top left. |

## Area Options

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR COORDINATES (area; panelItems; mode) | `(&L;&L;&L)` | 1, 10, 58 | panelItems is a bit sum of 1-128; mode 0 hide, 1 show, 2 toggle. |
| DR DISPLAY OPTIONS (area; options; mode) | `(&L;&L;&L)` | 1, 10, 58 | options is a bit sum of 1-2048 or -1; option n of DR SET DISPLAY is bit 2^(n-1). |
| DR Get display (area; optionNum) → Integer | `(&L;&L):L` | 1, 10 | optionNum 1-12. Returns 0/1. |
| DR GET DOCUMENT SIZE (area; width; height) | `(&L;&8;&8)` | 1 | Base units. Out: width, height. |
| DR Get draw mode (area) → Integer | `(&L):L` | 1 | 0 edge, 1 centre. |
| DR GET GLOBAL PREFERENCES (write; read{; selection{; grid{; horLock{; vertLock}}}}) | `(&L;&L;&L;&L;&T;&T)` | none | Returns the session values, never the -1/0 'no change' codes. Out: write, read, selection, grid, horLock, vertLock. |
| DR GET PREFERENCES (area; order; pict; lockAlerts; autoScroll; variable; confirm; saveMethod) | `(&L;&L;&L;&L;&L;&L;&L;&L)` | 1 | The manual marks pict as input; it is an output. 1 pict default 0, others as documented. Out: order, pict, lockAlerts, autoScroll, variable, confirm, saveMethod. |
| DR SET DISPLAY (area; optionNum; display) | `(&L;&L;&L)` | 1, 10, 58 | optionNum 1-12; display 0 hide, 1 show, 2 toggle. |
| DR SET DOCUMENT SIZE (area; width; Height) | `(&L;&8;&8)` | 1, 63 | Adapted. 0 \< size \<= 7776 pt (108 in) each way. Objects outside keep their position. |
| DR SET DRAW MODE (area; mode) | `(&L;&L)` | 1, 58 | 0 edge (default), 1 centre. |
| DR SET GLOBAL PREFERENCES (write; read{; selection{; grid{; horLock{; vertLock}}}}) | `(&L;&L;&L;&L;&T;&T)` | 58 | write/read -1 no change; others 0 or \"\" no change. Lock keys: one character each. |
| DR SET PREFERENCES (area; order; picts; lockAlerts; autoScroll; variable; confirm{; saveMethod}) | `(&L;&L;&L;&L;&L;&L;&L;&L)` | 1, 58 | Accepts -1 for order too (the manual's own example does). Omitted saveMethod = 0. |

## Areas

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR AREA TO AREA (source; destination; scope) | `(&L;&L;&L)` | 1, 32, 36 | 1 settings (replaced), 2 objects (appended with new IDs), 3 both. |
| DR AREA TO FIELD (area; scope; table; field{; saveMethod}) | `(&L;&L;&L;&L;&L)` | 1, 2, 24, 31, 37, 40, 57 | Adapted. Main process only. Assigns the field; the caller saves the record. Picture, BLOB, Text or Object field; see Persistence. |
| DR Area to picture (area; scope) → Picture | `(&L;&L):P` | 1, 2, 30, 37, 57 | Adapted. PNG at 2x with the document embedded. -2 whole page with settings; other scopes crop to the objects' ink bounds. |
| DR DELETE OFFSCREEN AREA (area) | `(&L)` | 1 | Error 1 for an area shown on a form or window. |
| DR FIELD TO AREA (area; table; field) | `(&L;&L;&L)` | 1, 24, 31, 39, 52, 53, 54 | Adapted. Main process only. Replaces the area. A picture without a document becomes one picture object at (0,0). |
| DR NEW DRAWING (area) | `(&L)` | 1 | No confirmation. Resets objects, settings and undo history. The area ID is kept. |
| DR New offscreen area → Longint | `:L` | 8 | Starts from the default area (-1). |
| DR OPEN DOCUMENT (area; document; mode) | `(&L;&T;&L)` | 1, 51, 52, 53, 54, 55, 69, \<0 | Adapted. Native .4dw (JSON), PNG or SVG. mode is honoured for every type. \"\" shows the open dialog. |
| DR PICTURE TO AREA (area; picture) | `(&L;&P)` | 1, 39, 52 | Adapted. As DR FIELD TO AREA for a picture expression. |
| DR SAVE DOCUMENT (area; document; type; scope) | `(&L;&T;&T;&L)` | 1, 37, 52, 55, 69, \<0 | Adapted. Types: \"\"/4DW/4DRW native; PNG, SVG, PDF, JPEG. PCT/PICT/PNT/PNTG: error 52. scope is 0 all, 1 selected. |

## Binding

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR ACTIVATE BIND (area; bindID; direction) | `(&L;&L;&L)` | 1, 42, 58 | Main process only. direction applies once at activation; the bind then works both ways. A second bind on the area: error 43. |
| DR ADD TO BIND (bindID; attribute; table; field) | `(&L;&L;&L;&L)` | 22, 24, 31, 42, 44 | One field per attribute and one attribute per field. An active bind changes only after reactivation. |
| DR DEACTIVATE BIND (area) | `(&L)` | 1 | Main process only. No-op when none is active. |
| DR DELETE BIND (bindID) | `(&L)` | 42, 43 | Error 43 while the bind is active in any area. |
| DR New bind → Longint | `:L` | 8 | Bind IDs are per process and never reused. |
| DR REMOVE FROM BIND (bindID; attribute) | `(&L;&L)` | 22, 42 | Error 22 when the attribute is not in the bind. |

## Get Attributes

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR GET ARC SPECS (area; scope; start; length; radiusH; radiusV; centerH; centerV) | `(&L;&L;&L;&L;&8;&8;&8;&8)` | 1, 2, 47, 57 | First arc for -1/0. -32000 in every output on error. Out: start, length, radiusH, radiusV, centerH, centerV. |
| DR Get attribute lock (area; scope; attributeNum) → Integer | `(&L;&L;&L):L` | 1, 2, 22, 29, 57 | attributeNum from the lock table; mixed: -32000, error 29. |
| DR GET BOUNDARY (area; scope; left; top; right; bottom) | `(&L;&L;&8;&8;&8;&8)` | 1, 2, 37, 46, 57 | Union of geometric bounds (after rotation, without line width). -32000 on error. Out: left, top, right, bottom. |
| DR Get corner rounding (area; scope) → Number | `(&L;&L):8` | 1, 2, 28, 29, 57 | Base units. Mixed: -32000, error 29. |
| DR GET ENDMARKS (area; scope; type; point) | `(&L;&L;&L;&L)` | 1, 2, 28, 29, 57 | Lines in scope only. Each mixed output is -32000. Out: type, point. |
| DR GET FILL ATTRIBUTES (area; scope; pattern; color) | `(&L;&L;&L;&L)` | 1, 2, 28, 29, 57 | Each mixed output is -32000. Out: pattern, color. |
| DR Get handle state (area; scope) → Integer | `(&L;&L):L` | 1, 2, 29, 57 | 0 hidden, 1 shown. Mixed: -32000. |
| DR GET HIGHLIGHT (area; first; last) | `(&L;&L;&L)` | 1, 56 | UTF-16 positions. -32000 when no text is being edited. Out: first, last. |
| DR Get ID (area; scope; index) → Longint | `(&L;&L;&L):L` | 1, 2, 5, 57 | index is an input. 1 = farthest back. scope\>0 must be a group. |
| DR GET LINE ATTRIBUTES (area; scope; pattern; color; width) | `(&L;&L;&L;&L;&8)` | 1, 2, 28, 29, 57 | width in points. Each mixed output is -32000. Out: pattern, color, width. |
| DR GET LINE SPECS (area; scope; startH; startV; endH; endV) | `(&L;&L;&8;&8;&8;&8)` | 1, 2, 47, 57 | First line for -1/0. Out: startH, startV, endH, endV. |
| DR Get name (area; scope) → String | `(&L;&L):T` | 1, 2, 29, 57 | Mixed: \"\*\*\*\*\*\", error 29. Missing ID: \"\". |
| DR Get object type (area; scope) → Integer | `(&L;&L):L` | 1, 2, 29, 57 | Mixed: -32000. |
| DR GET POLYGON VERTEX (area; scope; number; vertexH; vertexV) | `(&L;&L;&L;&8;&8)` | 1, 2, 47, 49, 57 | number starts at 1 and counts Bezier control points. Out: vertexH, vertexV. |
| DR Get refnum (area; scope) → Longint | `(&L;&L):L` | 1, 2, 29, 57 | Also accepts -2 (default). |
| DR Get rotation (area; scope) → Integer | `(&L;&L):L` | 1, 2, 29, 57 | 0-359, counter-clockwise; stored fractions are rounded. |
| DR Get text (area; scope) → Text | `(&L;&L):T` | 1, 2, 47, 56, 57 | Text as displayed (values or \<\<references\>\>). Missing ID: \"\*\*\*\*\*\". |
| DR GET TEXT ATTRIBUTES (area; scope; font; size; style; justification; frame; expansion) | `(&L;&L;&L;&L;&L;&L;&L;&L)` | 1, 2, 28, 29, 56, 57 | -3 at a caret: the character to its left. Mixed: -32000. Out: font, size, style, justification, frame, expansion. |
| DR Get text width (area; scope) → Integer | `(&L;&L):L` | 1, 2, 28, 56, 57 | Widest laid-out line in scale units, rounded up. |

## Import and Export

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR ARRAY TO ATTRIBUTE (area; scope; attribute; array) | `(&L;&L;&L;&Y)` | 1, 2, 16, 17, 18, 22, 28, 38, 57 | Element i goes to object i, back to front. Extra elements are ignored. One undo step. |
| DR Array to polygon (area; arrayH; arrayV) → Longint | `(&L;&Y;&Y):L` | 1, 17, 18, 50, 62 | Uses the shorter length. Last = first closes it. |
| DR ATTRIBUTE TO ARRAY (area; scope; attribute; array) | `(&L;&L;&L;&Y)` | 1, 2, 17, 22, 57 | Resizes the array. Not applicable: -32000 or \"\*\*\*\*\*\" (the manual's '32000' is a misprint). Out: array. |
| DR POLYGON TO ARRAY (area; scope; arrayH; arrayV{; bezier}) | `(&L;&L;&Y;&Y;&Y)` | 1, 2, 17, 47, 57 | Resizes to the vertex count. bezier: 1 control point, 0 vertex. Out: arrayH, arrayV, bezier. |

## Object Creation

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR Draw arc (area; start; length; radiusH; radiusV; centerH; centerV) → Longint | `(&L;&L;&L;&8;&8;&8;&8):L` | 1, 15, 62, 64 | Filled wedge. start 0-359, length 1-359, counter-clockwise. |
| DR Draw line (area; startH; startV; endH; endV; mode) → Longint | `(&L;&8;&8;&8;&8;&L):L` | 1, 58, 62 | Default line attributes and endmarks. Zero length is allowed. |
| DR Draw oval (area; startH; startV; endH; endV; mode) → Longint | `(&L;&8;&8;&8;&8;&L):L` | 1, 58, 62, 64 | Corners are normalised. |
| DR Draw rectangle (area; startH; startV; endH; endV; mode; round) → Longint | `(&L;&8;&8;&8;&8;&L;&8):L` | 1, 21, 58, 62, 64 | round is the corner radius in base units, clamped to half the short side when drawn. |
| DR Draw text (area; startH; startV; endH; endV; text{; frame{; expansion}}) → Longint | `(&L;&8;&8;&8;&8;&T;&L;&L):L` | 1, 35, 58, 62 | Default text attributes. Variable frame: height follows the text. |
| DR End polygon (area) → Longint | `(&L):L` | 1, 50, 82 | 82 without DR START POLYGON; 50 under 3 vertices, and the pending polygon is discarded. |
| DR Objects to bitmap (area; scope; option) → Longint | `(&L;&L;&L):L` | 1, 2, 37, 57, 58, 76 | Adapted. Returns a picture object (type 3) at the area's bitmapDpi (default 300). 0 black and white, 1 transparent, 2 white. |
| DR PLACE PICTURE (area; picture; location) | `(&L;&P;&L)` | 1, 34, 39, 58 | Adapted. 0 last click (centre of view if none), 1 centre of view, 2 origin. The original bytes are kept. |
| DR POLYGON CURVE (area; x1; y1; x2; y2; targetX; targetY; mode) | `(&L;&8;&8;&8;&8;&8;&8;&L)` | 1, 58, 62, 82 | Adapted. Appends a cubic Bezier: two control points and an end vertex. Relative mode: from the previous vertex. |
| DR POLYGON LINE (area; vertexH; vertexV; mode) | `(&L;&8;&8;&L)` | 1, 58, 62, 82 | The first vertex is always absolute. |
| DR START POLYGON (area) | `(&L)` | 1 | Restarts any pending polygon. |

## Object Manipulation

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR ADD TO BITMAP (area; scope; objectID) | `(&L;&L;&L)` | 1, 2, 37, 47, 57, 76 | Adapted. Merges scope into picture object objectID, whose bounds grow to fit. The ID is kept. |
| DR ALIGN (area; scope; horizontal; vertical) | `(&L;&L;&L;&L)` | 1, 9, 37, 57 | Reference is the extreme edge, or the centre of the union. -1 and 0 only. |
| DR Count (area; scope) → Integer | `(&L;&L):L` | 1, 2, 57 | Top-level objects; a group counts as one. |
| DR DELETE (area; scope) | `(&L;&L)` | 1, 2, 37, 38, 57 | Deletion-locked objects are skipped; 38 when all are. |
| DR GROUP (area; scope) | `(&L;&L)` | 1, 38, 57, 59 | -1 and 0 only. Selects the new group. Under 2 objects: nothing changes, error 59. |
| DR HIDE (area; scope; mode) | `(&L;&L;&L)` | 1, 2, 37, 57, 58, 77, 78 | 1 hides, 0 shows. Hidden objects stay selected, as documented. |
| DR LOCK (area; scope; code; action) | `(&L;&L;&L;&L)` | 1, 2, 22, 37, 57, 58 | code is a sum of 2^attributeNum, or -1. action 0 unlock, 1 lock, 2 toggle. |
| DR MOVE (area; scope; moveH; moveV; mode) | `(&L;&L;&8;&8;&L)` | 1, 2, 37, 38, 57, 58, 68 | mode 0 moves the top left of the scope's union bounds to the point; mode 1 offsets. |
| DR ROTATE (area; scope; amount; mode) | `(&L;&L;&L;&L)` | 1, 2, 15, 37, 38, 57, 58 | Each object about its own centre. amount -359 to 359. Counter-clockwise. |
| DR SCALE (area; scope; anchorH; anchorV; amountH; amountV) | `(&L;&L;&L;&L;&8;&8)` | 1, 2, 9, 37, 38, 57, 70 | Per object. anchor 0 leaves that dimension alone. Multipliers \> 0, up to 8 per call. |
| DR SIZE (area; scope; anchorH; anchorV; width; height; mode) | `(&L;&L;&L;&L;&8;&8;&8)` | 1, 2, 9, 37, 38, 57, 58, 64 | Per object. mode is an integer code. Result must stay \> 0. |
| DR UNGROUP (area; scope; level) | `(&L;&L;&L)` | 1, 2, 11, 37, 57, 73 | level 1, 2... or -1. Ungrouped children are selected. |

## Object Selection

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR SELECT (area; scope; action) | `(&L;&L;&L)` | 1, 2, 4, 37, 57 | action 1 selects (the manual's prose says 'deselects', a misprint). |
| DR SELECT BY ATTRIBUTE (area; conjunction; code; value) | `(&L;&L;&L;&T)` | 1, 7, 22, 58 | Numbers use '.' and match within 1e-6. Names match exactly, case-insensitive. |
| DR SELECT BY REGION (area; method; action; left; top; right; bottom) | `(&L;&L;&L;&8;&8;&8;&8)` | 1, 4, 58, 62 | 0 enclosed, 1 intersected. Visible foreground objects only. |

## Printing

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR PRINT (area; message{; printDialog}) | `(&L;&L;&L)` | 1, 46, 55 | Adapted. Main process only. message 1 makes the job cancellable (55). Uses 4D's current printer and destination. |
| DR PRINT BACKGROUND (area; message; printDialog) | `(&L;&L;&L)` | 1, 55, 75 | Adapted. Main process only. Background objects only. |
| DR PRINT FOREGROUND (area; message; printDialog) | `(&L;&L;&L)` | 1, 55, 74 | Adapted. Main process only. Foreground objects only. |
| DR PRINT MERGE (area; tableNum; message; printDialog) | `(&L;&L;&L;&L)` | 1, 24, 55, 79 | Adapted. Main process only. One document copy per record of the current selection. Table 0 opens the panel. The current record is restored. |

## References

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR INSERT EXPRESSION (area; scope; first; last; expression{; format}) | `(&L;&L;&L;&L;&T;&T)` | 1, 2, 47, 57, 60, 71 | Adapted. UTF-16 positions. Evaluated only under the expression policy. |
| DR INSERT FIELD (area; scope; first; last; table; field{; format}) | `(&L;&L;&L;&L;&L;&L;&T)` | 1, 2, 24, 31, 47, 57, 60, 71 | UTF-16 positions. Picture and BLOB fields: error 31. |
| DR Place field (area; tableNum; fieldNum; format; location) → Longint | `(&L;&L;&L;&T;&L):L` | 1, 24, 31, 34, 58 | Main process only. Picture field: picture object with a live reference; any other: text object. |
| DR SET FORMAT (area; scope; format) | `(&L;&L;&T)` | 1, 2, 56, 57 | Name, number or custom numeric format. No reference in scope: no-op. |

## Rulers

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR ARRAY BASE TO SCALE (area; baseArray; scaleArray) | `(&L;&Y;&Y)` | 1, 17 | In-place use (same array twice) is supported. Out: scaleArray. |
| DR ARRAY SCALE TO BASE (area; scaleArray; baseArray) | `(&L;&Y;&Y)` | 1, 17 | In-place use is supported. Out: baseArray. |
| DR Base to scale (area; value) → Real | `(&L;&8):8` | 1 | value x scaleV / baseV. |
| DR GET ORIGIN (area; horizontal; vertical) | `(&L;&8;&8)` | 1 | From the top left of the printable surface. Out: horizontal, vertical. |
| DR GET RULER (area; baseU; scaleU; baseV; scaleV; divisions) | `(&L;&L;&L;&8;&8;&L)` | 1 | baseU is always 1, 6 or 11. Out: baseU, scaleU, baseV, scaleV, divisions. |
| DR GET RULER OPTIONS (area; rulerLines; notation; grid) | `(&L;&L;&L;&8)` | 1 | grid in scale units. Out: rulerLines, notation, grid. |
| DR Scale to base (area; value) → Real | `(&L;&8):8` | 1 | value x baseV / scaleV. |
| DR SET ORIGIN (area; horizontal; vertical; mode) | `(&L;&8;&8;&L)` | 1, 58, 62 | Origin changes no stored coordinate. |
| DR SET RULER (area; baseU; scaleU; baseV; scaleV; divisions) | `(&L;&L;&L;&8;&8;&L)` | 1, 58 | baseU 1, 6 or 11; scaleU 1-11; baseV, scaleV \> 0; divisions 1-64. |
| DR SET RULER OPTIONS (area; rulerLines; notation; grid) | `(&L;&L;&L;&8)` | 1, 58 | -1 leaves a value alone; grid otherwise \> 0. |

## Set Attributes

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR SET ARC SPECS (area; scope; start; lenght) | `(&L;&L;&L;&L)` | 1, 2, 15, 38, 47, 57 | First arc for -1/0. |
| DR SET ATTRIBUTE LOCK (area; scope; attributeNum; lockState) | `(&L;&L;&L;&L)` | 1, 2, 22, 37, 57, 58 | Single-attribute form of DR LOCK. |
| DR SET CORNER ROUNDING (area; scope; amount) | `(&L;&L;&8)` | 1, 2, 21, 28, 37, 38, 57 | Rectangles in scope; error 28 when there are none. |
| DR SET ENDMARKS (area; scope; type; point) | `(&L;&L;&L;&L)` | 1, 2, 25, 26, 28, 37, 38, 57 | Lines in scope. |
| DR SET FILL ATTRIBUTES (area; scope; pattern; color) | `(&L;&L;&L;&L)` | 1, 2, 19, 28, 37, 38, 57, 67 | -1 leaves a value alone. On text, color is the text colour. |
| DR SET HANDLE STATE (area; scope; action) | `(&L;&L;&L)` | 1, 2, 37, 57, 58 | Saved with the document. |
| DR SET HIGHLIGHT (area; scope; first; last) | `(&L;&L;&L;&L)` | 1, 2, 47, 57, 60, 61 | Adapted. UTF-16 positions, widened to whole clusters and references. Works at any zoom; 48 is never raised. |
| DR SET LINE ATTRIBUTES (area; scope; pattern; color; width) | `(&L;&L;&L;&L;&8)` | 1, 2, 19, 20, 28, 37, 38, 57, 67 | Single area. The manual's {; area2; ...} form contradicts its own table and is not offered. |
| DR SET LINE SPECS (area; scope; startH; startV; endH; endV) | `(&L;&L;&8;&8;&8;&8)` | 1, 2, 38, 47, 57, 62 | First line for -1/0. |
| DR SET NAME (area; scope; name) | `(&L;&L;&T)` | 1, 2, 37, 38, 57 | Adapted. Up to 255 UTF-16 units (31 before). |
| DR SET POLYGON VERTEX (area; scope; number; vertexH; vertexV) | `(&L;&L;&L;&8;&8)` | 1, 2, 38, 47, 49, 57, 62 | Moves one vertex; the frame is recomputed. |
| DR SET REFNUM (area; scope; refNum) | `(&L;&L;&L)` | 1, 2, 37, 57 | Default 0. |
| DR SET TEXT (area; scope; characters) | `(&L;&L;&T)` | 1, 2, 38, 47, 56, 57, 71 | First text object for -1/0. Removes references it overwrites. |
| DR SET TEXT ATTRIBUTES (area; scope; font; size; style; just{; frame{; expansion}}) | `(&L;&L;&L;&L;&L;&L;&L;&L)` | 1, 2, 3, 16, 27, 28, 37, 38, 56, 57 | -1 leaves a value alone. Omitted frame/expansion = 0, as documented. -3 cannot set justification, frame or expansion. |

## Utilities

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR Calculate area (area; scope) → Real | `(&L;&L):8` | 1, 2, 37, 57 | Sum per object, square base units. Missing ID returns -3, as documented. |
| DR Calculate perimeter (area; scope) → Real | `(&L;&L):8` | 1, 2, 37, 57 | Sum per object, base units. Missing ID returns -32000. |
| DR Clipboard to picture → Picture | `:P` | 14 | Adapted. Main process only. PNG, TIFF, PDF (macOS) or DIB from the clipboard, returned as PNG or SVG. |
| DR Color to index (color) → Integer | `(&L):L` | 67 | Nearest palette entry; ties take the lowest index. |
| DR COLOR TO RGB (color; red; green; blue) | `(&L;&L;&L;&L)` | 67 | Adapted. Each 8-bit component x 257 on both platforms. Out: red, green, blue. |
| DR Font name (fontNumber) → String | `(&L):T` | none | Adapted. \"\" for an unknown number. 1 is the application font. |
| DR Font number (fontName) → Integer | `(&T):L` | none | Adapted. Per-session number for any installed family; -1 and error 3 when it is not installed. |
| DR Index to color (index) → Longint | `(&L):L` | 12 | Adapted. 1-256, 4D palette order: 1 white, 8 light blue, 16 black. |
| DR PICTURE TO CLIPBOARD (picture) | `(&P)` | 39 | Adapted. Main process only. Writes PNG, and SVG when the source has it. |
| DR RGB to color (red; green; blue) → Longint | `(&L;&L;&L):L` | 13 | Adapted. Components 0-65535; the high byte is used. |

## Extensions

| Command | Manifest syntax | Errors | Contract |
|:----------------------|:-----------------|:-------|:-----------------------------|
| DR SET AREA OPTIONS (area; options) | `(&L;&J)` | 1, 58 | Merges documented keys into the area options. Unknown key: 58, nothing changed. |
| DR Get area options (area) → Object | `(&L):J` | 1 | All option keys with current values. |
| DR Export to blob (area; scope; format; options) → BLOB | `(&L;&L;&T;&J):O` | 1, 2, 37, 46, 52, 57, 58 | format png, svg, pdf, jpeg or 4dw. Options: see Rendering and export. |
| DR Get document (area) → Object | `(&L):J` | 1 | The native document as an object (schema: document). |
| DR SET DOCUMENT (area; document; mode) | `(&L;&J;&L)` | 1, 52, 54, 58 | mode 0 replaces, 1 appends objects with new IDs. Invalid document: 52, area unchanged. |
| DR Get object (area; scope) → Object | `(&L;&L):J` | 1, 2, 37, 57 | One object as in the document schema. |
