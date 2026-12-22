# Compatibility with the 2004 plug-in

All 142 commands of the *4D Draw 2004 Language Reference* are here, with their names and parameters. This page says what each does now. The [migration guide](migration/README.md) explains what that means for your project.

| Status | Meaning |
|:--|:--|
| exact | Works as the 2004 manual says |
| adapted | Works, with the difference stated |
| cooperative only | Not in preemptive processes |

<!-- BEGIN compatibility -->
### Area Control

| Command | Status | What it does now |
|:--|:--|:--|
| [DR ADD TO BACKGROUND](manual/reference/area-control.md#dr-add-to-background) | exact | Sets background on scope, deselects it. Already-background objects are unchanged. |
| [DR DO COMMAND](manual/reference/area-control.md#dr-do-command) | adapted | Runs a menu code (see [Menu and tool codes](manual/reference/codes.md#menu-and-tool-codes)) or tool code 1-9. Dialog commands open a panel and return at once. Never calls the DR ON MENU method. |
| [DR Error](manual/reference/area-control.md#dr-error) | exact | Returns the code of the last DR command in this 4D process and its message. Does not reset it. 0 when that command succeeded. |
| [DR EVENT FILTER](manual/reference/area-control.md#dr-event-filter) | exact | mask is a bit sum; -1 all, 0 none. Default mask is 8. area -1 sets the default for new areas. |
| [DR EXPERT COMMAND](manual/reference/area-control.md#dr-expert-command) | exact | status 0 enables, 1 disables. Takes effect while expert mode is on. DR DO COMMAND still runs a disabled item. |
| [DR EXPERT MODE](manual/reference/area-control.md#dr-expert-mode) | adapted | 0/1 expert mode; 666/667 start/flush one print job per process. 667 with nothing queued is a no-op. |
| [DR GET AREA BOUNDARY](manual/reference/area-control.md#dr-get-area-boundary) | exact | Visible document rectangle, base units from the origin. Offscreen area: the document rectangle. |
| [DR Get update mode](manual/reference/area-control.md#dr-get-update-mode) | exact | 0 off, 1 on. |
| [DR GET MOUSE](manual/reference/area-control.md#dr-get-mouse) | exact, cooperative only | Pointer position now, base units from the origin, button state ignored. Sets OK. Offscreen area: OK=0, outputs unchanged. |
| [DR Get zoom](manual/reference/area-control.md#dr-get-zoom) | exact | Percent, 100 = actual size. |
| [DR LAST CLICK](manual/reference/area-control.md#dr-last-click) | exact | Position of the last mouse-down, not mouse-up. Error 34 when nothing was clicked. |
| [DR Last event](manual/reference/area-control.md#dr-last-event) | exact | One event code; 0 when none has occurred. |
| [DR MENU STATUS](manual/reference/area-control.md#dr-menu-status) | adapted | checked, active 0/1; name in the area's interface language. 7006: checked=1 while values are shown. |
| [DR ON ERROR](manual/reference/area-control.md#dr-on-error) | exact | Installs a per-process method: $1 area (0 if none), $2 code, $3 text. "" removes it. Not called re-entrantly. |
| [DR ON EVENT](manual/reference/area-control.md#dr-on-event) | exact, cooperative only | Global method: $1 area, $2 event, $3 table (-1 external window), $4 autosave field (0 none). Runs before the object method. |
| [DR ON MENU](manual/reference/area-control.md#dr-on-menu) | exact, cooperative only | The method replaces the default action; it calls DR DO COMMAND to perform it. $3 is the modifier sum. area -1 = all areas. |
| [DR REDRAW](manual/reference/area-control.md#dr-redraw) | exact | Forces one redraw even when update mode is 0. |
| [DR RELEASE BACKGROUND](manual/reference/area-control.md#dr-release-background) | exact | Clears background on every object; z-order and position are unchanged. |
| [DR REMOVE FROM BACKGROUND](manual/reference/area-control.md#dr-remove-from-background) | exact | Clears background on one object; error 2 when it does not exist. An object not in the background is unchanged. |
| [DR SCROLL DOCUMENT](manual/reference/area-control.md#dr-scroll-document) | exact | mode 0: puts the point at the view's top left. mode 1: offsets the view. Clamped to the scrollable range. |
| [DR SET ENTERABLE](manual/reference/area-control.md#dr-set-enterable) | exact | mode 0: scroll and copy only. Language commands still work. buttonMode 0 allows the button display under 300 x 150 pt. |
| [DR SET UPDATE MODE](manual/reference/area-control.md#dr-set-update-mode) | exact | 0 suspends drawing of the area; 1 resumes and redraws once. |
| [DR ZOOM](manual/reference/area-control.md#dr-zoom) | adapted | Range 5-6400 percent. placement 0 centres the point, 1 puts it at top left. |

### Area Options

| Command | Status | What it does now |
|:--|:--|:--|
| [DR COORDINATES](manual/reference/area-options.md#dr-coordinates) | exact | panelItems is a bit sum of 1-128; mode 0 hide, 1 show, 2 toggle. |
| [DR DISPLAY OPTIONS](manual/reference/area-options.md#dr-display-options) | exact | options is a bit sum of 1-2048 or -1; option n of DR SET DISPLAY is bit 2^(n-1). |
| [DR Get display](manual/reference/area-options.md#dr-get-display) | exact | optionNum 1-12. Returns 0/1. |
| [DR GET DOCUMENT SIZE](manual/reference/area-options.md#dr-get-document-size) | exact | Base units. |
| [DR Get draw mode](manual/reference/area-options.md#dr-get-draw-mode) | exact | 0 edge, 1 centre. |
| [DR GET GLOBAL PREFERENCES](manual/reference/area-options.md#dr-get-global-preferences) | exact | Returns the session values, never the -1/0 'no change' codes. |
| [DR GET PREFERENCES](manual/reference/area-options.md#dr-get-preferences) | exact | The manual marks pict as input; it is an output. 1 pict default 0, others as documented. |
| [DR SET DISPLAY](manual/reference/area-options.md#dr-set-display) | exact | optionNum 1-12; display 0 hide, 1 show, 2 toggle. |
| [DR SET DOCUMENT SIZE](manual/reference/area-options.md#dr-set-document-size) | adapted | 0 &lt; size &lt;= 7776 pt (108 in) each way. Objects outside keep their position. |
| [DR SET DRAW MODE](manual/reference/area-options.md#dr-set-draw-mode) | exact | 0 edge (default), 1 centre. |
| [DR SET GLOBAL PREFERENCES](manual/reference/area-options.md#dr-set-global-preferences) | exact | write/read -1 no change; others 0 or "" no change. Lock keys: one character each. |
| [DR SET PREFERENCES](manual/reference/area-options.md#dr-set-preferences) | exact | Accepts -1 for order too (the manual's own example does). Omitted saveMethod = 0. |

### Areas

| Command | Status | What it does now |
|:--|:--|:--|
| [DR AREA TO AREA](manual/reference/areas.md#dr-area-to-area) | exact | 1 settings (replaced), 2 objects (appended with new IDs), 3 both. |
| [DR AREA TO FIELD](manual/reference/areas.md#dr-area-to-field) | adapted, cooperative only | Assigns the field; the caller saves the record. Picture, BLOB, Text or Object field; see [Fields](manual/04-database.md). |
| [DR Area to picture](manual/reference/areas.md#dr-area-to-picture) | adapted | PNG at 2x with the document embedded. -2 whole page with settings; other scopes crop to the objects' ink bounds. |
| [DR DELETE OFFSCREEN AREA](manual/reference/areas.md#dr-delete-offscreen-area) | exact | Error 1 for an area shown on a form or window. |
| [DR FIELD TO AREA](manual/reference/areas.md#dr-field-to-area) | adapted, cooperative only | Replaces the area. A picture without a document becomes one picture object at (0,0). |
| [DR NEW DRAWING](manual/reference/areas.md#dr-new-drawing) | exact | No confirmation. Resets objects, settings and undo history. The area ID is kept. |
| [DR New offscreen area](manual/reference/areas.md#dr-new-offscreen-area) | exact | Starts from the default area (-1). |
| [DR OPEN DOCUMENT](manual/reference/areas.md#dr-open-document) | adapted | Native .4dw (JSON), PNG or SVG. mode is honoured for every type. "" shows the open dialog. |
| [DR PICTURE TO AREA](manual/reference/areas.md#dr-picture-to-area) | adapted | As DR FIELD TO AREA for a picture expression. |
| [DR SAVE DOCUMENT](manual/reference/areas.md#dr-save-document) | adapted | Types: ""/4DW/4DRW native; PNG, SVG, PDF, JPEG. PCT/PICT/PNT/PNTG: error 52. scope is 0 all, 1 selected. |

### Binding

| Command | Status | What it does now |
|:--|:--|:--|
| [DR ACTIVATE BIND](manual/reference/binding.md#dr-activate-bind) | exact, cooperative only | direction applies once at activation; the bind then works both ways. A second bind on the area: error 43. |
| [DR ADD TO BIND](manual/reference/binding.md#dr-add-to-bind) | exact | One field per attribute and one attribute per field. An active bind changes only after reactivation. |
| [DR DEACTIVATE BIND](manual/reference/binding.md#dr-deactivate-bind) | exact, cooperative only | No-op when none is active. |
| [DR DELETE BIND](manual/reference/binding.md#dr-delete-bind) | exact | Error 43 while the bind is active in any area. |
| [DR New bind](manual/reference/binding.md#dr-new-bind) | exact | Bind IDs are per process and never reused. |
| [DR REMOVE FROM BIND](manual/reference/binding.md#dr-remove-from-bind) | exact | Error 22 when the attribute is not in the bind. |

### Get Attributes

| Command | Status | What it does now |
|:--|:--|:--|
| [DR GET ARC SPECS](manual/reference/get-attributes.md#dr-get-arc-specs) | exact | First arc for -1/0. -32000 in every output on error. |
| [DR Get attribute lock](manual/reference/get-attributes.md#dr-get-attribute-lock) | exact | attributeNum from the lock table; mixed: -32000, error 29. |
| [DR GET BOUNDARY](manual/reference/get-attributes.md#dr-get-boundary) | exact | Union of geometric bounds (after rotation, without line width). -32000 on error. |
| [DR Get corner rounding](manual/reference/get-attributes.md#dr-get-corner-rounding) | exact | Base units. Mixed: -32000, error 29. |
| [DR GET ENDMARKS](manual/reference/get-attributes.md#dr-get-endmarks) | exact | Lines in scope only. Each mixed output is -32000. |
| [DR GET FILL ATTRIBUTES](manual/reference/get-attributes.md#dr-get-fill-attributes) | exact | Each mixed output is -32000. |
| [DR Get handle state](manual/reference/get-attributes.md#dr-get-handle-state) | exact | 0 hidden, 1 shown. Mixed: -32000. |
| [DR GET HIGHLIGHT](manual/reference/get-attributes.md#dr-get-highlight) | exact | UTF-16 positions. -32000 when no text is being edited. |
| [DR Get ID](manual/reference/get-attributes.md#dr-get-id) | exact | index is an input. 1 = farthest back. scope>0 must be a group. |
| [DR GET LINE ATTRIBUTES](manual/reference/get-attributes.md#dr-get-line-attributes) | exact | width in points. Each mixed output is -32000. |
| [DR GET LINE SPECS](manual/reference/get-attributes.md#dr-get-line-specs) | exact | First line for -1/0. |
| [DR Get name](manual/reference/get-attributes.md#dr-get-name) | exact | Mixed: "*****", error 29. Missing ID: "". |
| [DR Get object type](manual/reference/get-attributes.md#dr-get-object-type) | exact | Mixed: -32000. |
| [DR GET POLYGON VERTEX](manual/reference/get-attributes.md#dr-get-polygon-vertex) | exact | number starts at 1 and counts Bezier control points. |
| [DR Get refnum](manual/reference/get-attributes.md#dr-get-refnum) | exact | Also accepts -2 (default). |
| [DR Get rotation](manual/reference/get-attributes.md#dr-get-rotation) | exact | 0-359, counter-clockwise; stored fractions are rounded. |
| [DR Get text](manual/reference/get-attributes.md#dr-get-text) | exact | Text as displayed (values or &lt;&lt;references>>). Missing ID: "*****". |
| [DR GET TEXT ATTRIBUTES](manual/reference/get-attributes.md#dr-get-text-attributes) | exact | -3 at a caret: the character to its left. Mixed: -32000. |
| [DR Get text width](manual/reference/get-attributes.md#dr-get-text-width) | exact | Widest laid-out line in scale units, rounded up. |

### Import and Export

| Command | Status | What it does now |
|:--|:--|:--|
| [DR ARRAY TO ATTRIBUTE](manual/reference/import-and-export.md#dr-array-to-attribute) | exact | Element i goes to object i, back to front. Extra elements are ignored. One undo step. |
| [DR Array to polygon](manual/reference/import-and-export.md#dr-array-to-polygon) | exact | Uses the shorter length. Last = first closes it. |
| [DR ATTRIBUTE TO ARRAY](manual/reference/import-and-export.md#dr-attribute-to-array) | exact | Resizes the array. Not applicable: -32000 or "*****" (the manual's '32000' is a misprint). |
| [DR POLYGON TO ARRAY](manual/reference/import-and-export.md#dr-polygon-to-array) | exact | Resizes to the vertex count. bezier: 1 control point, 0 vertex. |

### Object Creation

| Command | Status | What it does now |
|:--|:--|:--|
| [DR Draw arc](manual/reference/object-creation.md#dr-draw-arc) | exact | Filled wedge. start 0-359, length 1-359, counter-clockwise. |
| [DR Draw line](manual/reference/object-creation.md#dr-draw-line) | exact | Default line attributes and endmarks. Zero length is allowed. |
| [DR Draw oval](manual/reference/object-creation.md#dr-draw-oval) | exact | Corners are normalised. |
| [DR Draw rectangle](manual/reference/object-creation.md#dr-draw-rectangle) | exact | round is the corner radius in base units, clamped to half the short side when drawn. |
| [DR Draw text](manual/reference/object-creation.md#dr-draw-text) | exact | Default text attributes. Variable frame: height follows the text. |
| [DR End polygon](manual/reference/object-creation.md#dr-end-polygon) | exact | 82 without DR START POLYGON; 50 under 3 vertices, and the pending polygon is discarded. |
| [DR Objects to bitmap](manual/reference/object-creation.md#dr-objects-to-bitmap) | adapted | Returns a picture object (type 3) at the area's bitmapDpi (default 300). 0 black and white, 1 transparent, 2 white. |
| [DR PLACE PICTURE](manual/reference/object-creation.md#dr-place-picture) | adapted | 0 last click (centre of view if none), 1 centre of view, 2 origin. The original bytes are kept. |
| [DR POLYGON CURVE](manual/reference/object-creation.md#dr-polygon-curve) | adapted | Appends a cubic Bezier: two control points and an end vertex. Relative mode: from the previous vertex. |
| [DR POLYGON LINE](manual/reference/object-creation.md#dr-polygon-line) | exact | The first vertex is always absolute. |
| [DR START POLYGON](manual/reference/object-creation.md#dr-start-polygon) | exact | Restarts any pending polygon. |

### Object Manipulation

| Command | Status | What it does now |
|:--|:--|:--|
| [DR ADD TO BITMAP](manual/reference/object-manipulation.md#dr-add-to-bitmap) | adapted | Merges scope into picture object objectID, whose bounds grow to fit. The ID is kept. |
| [DR ALIGN](manual/reference/object-manipulation.md#dr-align) | exact | Reference is the extreme edge, or the centre of the union. -1 and 0 only. |
| [DR Count](manual/reference/object-manipulation.md#dr-count) | exact | Top-level objects; a group counts as one. |
| [DR DELETE](manual/reference/object-manipulation.md#dr-delete) | exact | Deletion-locked objects are skipped; 38 when all are. |
| [DR GROUP](manual/reference/object-manipulation.md#dr-group) | exact | -1 and 0 only. Selects the new group. Under 2 objects: nothing changes, error 59. |
| [DR HIDE](manual/reference/object-manipulation.md#dr-hide) | exact | 1 hides, 0 shows. Hidden objects stay selected, as documented. |
| [DR LOCK](manual/reference/object-manipulation.md#dr-lock) | exact | code is a sum of 2^attributeNum, or -1. action 0 unlock, 1 lock, 2 toggle. |
| [DR MOVE](manual/reference/object-manipulation.md#dr-move) | exact | mode 0 moves the top left of the scope's union bounds to the point; mode 1 offsets. |
| [DR ROTATE](manual/reference/object-manipulation.md#dr-rotate) | exact | Each object about its own centre. amount -359 to 359. Counter-clockwise. |
| [DR SCALE](manual/reference/object-manipulation.md#dr-scale) | exact | Per object. anchor 0 leaves that dimension alone. Multipliers > 0, up to 8 per call. |
| [DR SIZE](manual/reference/object-manipulation.md#dr-size) | exact | Per object. mode is an integer code. Result must stay > 0. |
| [DR UNGROUP](manual/reference/object-manipulation.md#dr-ungroup) | exact | level 1, 2... or -1. Ungrouped children are selected. |

### Object Selection

| Command | Status | What it does now |
|:--|:--|:--|
| [DR SELECT](manual/reference/object-selection.md#dr-select) | exact | action 1 selects (the manual's prose says 'deselects', a misprint). |
| [DR SELECT BY ATTRIBUTE](manual/reference/object-selection.md#dr-select-by-attribute) | exact | Numbers use '.' and match within 1e-6. Names match exactly, case-insensitive. |
| [DR SELECT BY REGION](manual/reference/object-selection.md#dr-select-by-region) | exact | 0 enclosed, 1 intersected. Visible foreground objects only. |

### Printing

| Command | Status | What it does now |
|:--|:--|:--|
| [DR PRINT](manual/reference/printing.md#dr-print) | adapted, cooperative only | message 1 makes the job cancellable (55). Uses 4D's current printer and destination. |
| [DR PRINT BACKGROUND](manual/reference/printing.md#dr-print-background) | adapted, cooperative only | Background objects only. |
| [DR PRINT FOREGROUND](manual/reference/printing.md#dr-print-foreground) | adapted, cooperative only | Foreground objects only. |
| [DR PRINT MERGE](manual/reference/printing.md#dr-print-merge) | adapted, cooperative only | One document copy per record of the current selection. Table 0 opens the panel. The current record is restored. |

### References

| Command | Status | What it does now |
|:--|:--|:--|
| [DR INSERT EXPRESSION](manual/reference/references.md#dr-insert-expression) | adapted | UTF-16 positions. Evaluated only under the expression policy. |
| [DR INSERT FIELD](manual/reference/references.md#dr-insert-field) | exact | UTF-16 positions. Picture and BLOB fields: error 31. |
| [DR Place field](manual/reference/references.md#dr-place-field) | exact, cooperative only | Picture field: picture object with a live reference; any other: text object. |
| [DR SET FORMAT](manual/reference/references.md#dr-set-format) | exact | Name, number or custom numeric format. No reference in scope: no-op. |

### Rulers

| Command | Status | What it does now |
|:--|:--|:--|
| [DR ARRAY BASE TO SCALE](manual/reference/rulers.md#dr-array-base-to-scale) | exact | In-place use (same array twice) is supported. |
| [DR ARRAY SCALE TO BASE](manual/reference/rulers.md#dr-array-scale-to-base) | exact | In-place use is supported. |
| [DR Base to scale](manual/reference/rulers.md#dr-base-to-scale) | exact | value x scaleV / baseV. |
| [DR GET ORIGIN](manual/reference/rulers.md#dr-get-origin) | exact | From the top left of the printable surface. |
| [DR GET RULER](manual/reference/rulers.md#dr-get-ruler) | exact | baseU is always 1, 6 or 11. |
| [DR GET RULER OPTIONS](manual/reference/rulers.md#dr-get-ruler-options) | exact | grid in scale units. |
| [DR Scale to base](manual/reference/rulers.md#dr-scale-to-base) | exact | value x baseV / scaleV. |
| [DR SET ORIGIN](manual/reference/rulers.md#dr-set-origin) | exact | Origin changes no stored coordinate. |
| [DR SET RULER](manual/reference/rulers.md#dr-set-ruler) | exact | baseU 1, 6 or 11; scaleU 1-11; baseV, scaleV > 0; divisions 1-64. |
| [DR SET RULER OPTIONS](manual/reference/rulers.md#dr-set-ruler-options) | exact | -1 leaves a value alone; grid otherwise > 0. |

### Set Attributes

| Command | Status | What it does now |
|:--|:--|:--|
| [DR SET ARC SPECS](manual/reference/set-attributes.md#dr-set-arc-specs) | exact | First arc for -1/0. |
| [DR SET ATTRIBUTE LOCK](manual/reference/set-attributes.md#dr-set-attribute-lock) | exact | Single-attribute form of DR LOCK. |
| [DR SET CORNER ROUNDING](manual/reference/set-attributes.md#dr-set-corner-rounding) | exact | Rectangles in scope; error 28 when there are none. |
| [DR SET ENDMARKS](manual/reference/set-attributes.md#dr-set-endmarks) | exact | Lines in scope. |
| [DR SET FILL ATTRIBUTES](manual/reference/set-attributes.md#dr-set-fill-attributes) | exact | -1 leaves a value alone. On text, color is the text colour. |
| [DR SET HANDLE STATE](manual/reference/set-attributes.md#dr-set-handle-state) | exact | Saved with the document. |
| [DR SET HIGHLIGHT](manual/reference/set-attributes.md#dr-set-highlight) | adapted | UTF-16 positions, widened to whole clusters and references. Works at any zoom; 48 is never raised. |
| [DR SET LINE ATTRIBUTES](manual/reference/set-attributes.md#dr-set-line-attributes) | exact | Single area. The manual's {; area2; ...} form contradicts its own table and is not offered. |
| [DR SET LINE SPECS](manual/reference/set-attributes.md#dr-set-line-specs) | exact | First line for -1/0. |
| [DR SET NAME](manual/reference/set-attributes.md#dr-set-name) | adapted | Up to 255 UTF-16 units (31 before). |
| [DR SET POLYGON VERTEX](manual/reference/set-attributes.md#dr-set-polygon-vertex) | exact | Moves one vertex; the frame is recomputed. |
| [DR SET REFNUM](manual/reference/set-attributes.md#dr-set-refnum) | exact | Default 0. |
| [DR SET TEXT](manual/reference/set-attributes.md#dr-set-text) | exact | First text object for -1/0. Removes references it overwrites. |
| [DR SET TEXT ATTRIBUTES](manual/reference/set-attributes.md#dr-set-text-attributes) | exact | -1 leaves a value alone. Omitted frame/expansion = 0, as documented. -3 cannot set justification, frame or expansion. |

### Utilities

| Command | Status | What it does now |
|:--|:--|:--|
| [DR Calculate area](manual/reference/utilities.md#dr-calculate-area) | exact | Sum per object, square base units. Missing ID returns -3, as documented. |
| [DR Calculate perimeter](manual/reference/utilities.md#dr-calculate-perimeter) | exact | Sum per object, base units. Missing ID returns -32000. |
| [DR Clipboard to picture](manual/reference/utilities.md#dr-clipboard-to-picture) | adapted, cooperative only | PNG, TIFF, PDF (macOS) or DIB from the clipboard, returned as PNG or SVG. |
| [DR Color to index](manual/reference/utilities.md#dr-color-to-index) | exact | Nearest palette entry; ties take the lowest index. |
| [DR COLOR TO RGB](manual/reference/utilities.md#dr-color-to-rgb) | adapted | Each 8-bit component x 257 on both platforms. |
| [DR Font name](manual/reference/utilities.md#dr-font-name) | adapted | "" for an unknown number. 1 is the application font. |
| [DR Font number](manual/reference/utilities.md#dr-font-number) | adapted | Per-session number for any installed family; -1 and error 3 when it is not installed. |
| [DR Index to color](manual/reference/utilities.md#dr-index-to-color) | adapted | 1-256, 4D palette order: 1 white, 8 light blue, 16 black. |
| [DR PICTURE TO CLIPBOARD](manual/reference/utilities.md#dr-picture-to-clipboard) | adapted, cooperative only | Writes PNG, and SVG when the source has it. |
| [DR RGB to color](manual/reference/utilities.md#dr-rgb-to-color) | adapted | Components 0-65535; the high byte is used. |
<!-- END compatibility -->
