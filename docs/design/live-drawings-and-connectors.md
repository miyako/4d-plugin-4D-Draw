# Live drawings and connectors

Design for 4D Draw 1.1. Status: **implemented and tested on macOS**, not yet on Windows. 23 December 2026.

Where the plugin differs from this design, [the manual](../manual/08-styles-connectors-data.md) is right:

- `data.source` is optional: an object without one uses the row of the group around it. Without a key, the reference number is the key.
- `level` shows the rest of the shape at 15% opacity, and does not work for arcs.
- `DR SET OBJECT` also takes `style`. A property that fits none of the objects gives 28.
- Attaching a line to itself, to its own group or to a connector gives 58.
- The Data panel edits rules with one condition. Others can be moved and removed there.

Today a drawing goes out of date as soon as its records change, and a line comes loose as soon as a
box moves. This design fixes both:

- **Live drawings.** An object knows its record and has rules such as "green when seats are free".
  Your code hands over the records; the drawing takes its colours and texts from them.
- **Connectors.** A line stays attached to the two objects it joins, and is routed again when either
  one moves.

It adds two commands, one version of the file format and a few DrawKit functions. The 148 existing
commands, and files that don't use the new features, stay exactly as they are.

## What it looks like

```4d
// Once, when the plan is drawn
For each ($room; ds.Rooms.all())
	$shape:=$area.rectangle($room.x; $room.y; $room.width; $room.height)
	$shape.link("rooms"; $room.ID).rules([\
		{set: "fill.color"; when: [{field: "free"; op: ">"; value: 0}]; value: "#BFE8C5"}; \
		{set: "fill.color"; value: "#ECECF1"}])
End for each 

// Whenever the records may have changed
$area.showData("rooms"; ds.Rooms.all())
```

`free` is a computed attribute of the `Rooms` entity class: `return This.seats-This.taken`.

```4d
$line:=$area.connect($order; $approve; {route: "elbow"; endmarks: "end"})
$approve.moveBy(2; 0)  // the line follows
```

## Principles

1. **Your code supplies the data.** The plugin never queries the database for a live drawing. It
   works the same with ORDA, a remote datastore, a REST result or `drawctl`.
2. **A drawing contains no code.** Rules are comparisons, not 4D formulas, so a drawing from an
   unknown source is safe to show. Calculations belong in a computed attribute.
3. **Data changes the look, never the geometry.** Objects keep their position and size, so
   selecting, aligning, connecting and undo don't depend on today's data.
4. **Data is never saved.** The file holds the rules and the keys. This is the existing rule for
   evaluated values.

## Live drawings

### Linking an object to a record

An object gets a `data` property:

| Key | Type | Default | Meaning |
|:--|:--|:--|:--|
| `source` | text, required | | A name you choose, such as `"rooms"` |
| `key` | number or text | The object's reference number | Finds the row. Text keys make UUID primary keys work |
| `rules` | array, up to 64 | none | See below |

A member of a group that has no `data.source` of its own uses the row of the nearest group around
it. A room made of a rectangle and two labels therefore needs its key only once, on the group.

### Rules

| Key | Meaning |
|:--|:--|
| `set` | The property to set, from the next table |
| `when` | Conditions that must all be true. Left out: always |
| `value` | A fixed value |
| `field` | Take the value from this column of the row |
| `scale` | With `field`: `{"from": [0, 50, 100], "to": ["#2E9E5B", "#F2C94C", "#D64545"]}` turns a number into a colour or another number. Linear between the stops, limited to the ends |

Exactly one of `value` or `field` is required. For each property, the first rule that applies wins,
so a last rule without `when` is the "else". A rule whose column is missing, or whose value doesn't
fit the property, doesn't apply.

| Property | Values | Applies to |
|:--|:--|:--|
| `fill.color`, `line.color`, `text.color` | `"#RRGGBB"` | Objects with a fill, a line, or text |
| `fill.pattern`, `line.pattern` | 1–36 | The same |
| `fill.opacity`, `line.opacity` | 0–1 | The same |
| `line.width` | Points | Objects with a line |
| `text` | Text with placeholders: `"{name}: {area;##0.0} m²"` | Text objects |
| `level` | 0–1: how much of the shape is filled, from the bottom | Rectangle, oval, closed polygon |
| `hidden` | True or false | Every object |

`level` gives progress bars and tank levels. It clips the fill and leaves the frame alone, which is
why there are no rules for width or height.

A condition is `{field, op, value}`. The operators are `=`, `#`, `<`, `<=`, `>`, `>=`, `in` (with an
array) and `empty`. Two numbers compare as numbers and two texts compare exactly, including case.
Different types never match. Dates arrive as `"2026-12-23"`, so they compare correctly as text.

A `text` rule replaces the whole text in the object's main style; styled parts are for fixed text.
Placeholders use the display formats that references use. `{{` writes a brace. The text wraps at
the object's width and may run past its lower edge, because the frame doesn't grow.

### Handing over the rows

```
DR SET DATA (area; data)
```

`data` has one property per source: `{rooms: [{ID: 1; name: "Reception"; free: 0}; …]}`.

- A source replaces its earlier rows completely. `Null` removes it. Other sources are untouched.
- The key column is `ID`. For another one, use `{rooms: {key: "code"; rows: […]}}`.
- If a key occurs twice, the last row counts. Extra columns are ignored.
- It redraws once, is not an undo step and doesn't mark the drawing as changed.
- More than 100,000 rows in a source gives error 72. A wrong shape gives 58. Either way, the area
  keeps the rows it had.

An object whose row is missing shows its normal look. Nothing refreshes by itself: call it again
after saving a record, or from `On Timer`.

**DrawKit** does the rest. `$area.showData("rooms"; $selection)` accepts an entity selection or a
collection. For an entity selection it reads from the drawing which keys and columns are needed,
queries only those, using the dataclass's primary key, and calls `DR SET DATA`.

### Where the live look appears

| Place | Look |
|:--|:--|
| Screen, print, PDF, SVG, PNG, saved picture | Live |
| `DR Get text`, attribute 23 | Live, because they return the text as displayed |
| Every other attribute, `DR Get object`, `DR Get document`, the file | Normal |
| While a text is being edited | Normal |

- The area option `showData` (default true) switches the live look off, like the menu item
  **Show Data**. It isn't saved.
- An object hidden by a rule can't be clicked. Turn **Show Data** off to reach it.
- **Printing a form.** 4D creates a new area to print, so the form must supply the rows again in
  `On Printing Detail`. `DR PRINT` and `DR PRINT MERGE` use the rows of their area.

### In the editor

- **Object > Data…** opens a panel with the source, the key and a list of rules. It offers the
  columns of the rows the area has, and shows the current row of the selected object.
- With several objects selected, OK writes the rules to all of them and leaves their keys alone.
- If a rule controls a property, the attributes panel says so next to it. Otherwise a user would
  change a colour and see nothing happen.

## Connectors

A connector is a **line object** with a `connector` property. Its type stays 9, so line attributes,
endmarks, names, locks, layers and searches work on it already.

| Key | Type | Default | Meaning |
|:--|:--|:--|:--|
| `from`, `to` | `{object, port, gap}` | Free end | What each end is attached to |
| `route` | `"straight"`, `"elbow"`, `"curve"` | `"straight"` | |
| `bend` | 0–1 | 0.5 | Where the middle part of an elbow lies between the two ends |
| `points` | array | | The route as last calculated, written by the plugin |

- `object` is the ID of any object except another connector. It may be inside a group.
- `port` is `"auto"`, `"top"`, `"right"`, `"bottom"`, `"left"` or `"center"`, or `{x, y}` from 0 to 1
  in the object's frame. Ports turn and flip with the object.
- `gap` is the distance from the object in points; the default is 0.
- An end without an object stays where the line's `endpoints` put it.

### Routes

**Straight.** Between the two ports. `auto` and `center` aim at the centre and stop at the visible
outline, so a line to an oval ends on the oval.

**Elbow.** Horizontal and vertical parts only:

1. Leave each port at a right angle for 12 pt, or half the space between the objects if that is less.
2. Join the two points with up to three more parts, using these positions: the `bend` position, the
   middle of the space between the objects, and a line just outside both objects on each side.
3. Drop routes that turn back on themselves or cross either object.
4. Take the fewest bends, then the shortest, then the first in a fixed order.

`auto` tries all four sides of an object. If no route is left, which happens only when the objects
overlap, the first candidate is used even though it crosses. For a rotated object, sides and
crossing use its upright boundary. Other objects are not avoided.

**Curve.** One Bezier curve that leaves each port at a right angle.

### When things change

| Action | Result |
|:--|:--|
| An attached object moves, turns, is resized or is reshaped | The connector is routed again, in the same undo step |
| Both ends and the connector move, turn or flip together | The route goes with them unchanged, so a group still turns as one body |
| An attached object is deleted | That end stays where it is, free. Undo attaches it again |
| Copy, duplicate, append, `DR AREA TO AREA` | An end stays attached if its object is copied too, to the copy. Otherwise it becomes free |
| Group, ungroup, change the order | Attachments stay |
| An attached object is hidden, normally or by a rule | The connector isn't drawn |
| `DR MOVE`, `DR SET LINE SPECS` or a resize applied to the connector alone | The ends it moves become free |
| The connector's position is locked | It still follows. The lock stops direct changes only |
| A drawing is opened | The saved `points` are used. Nothing is routed until something moves, so a later version of the plugin can't alter old drawings |

A connector's own rotation is always 0; turning it changes its points. Following an object raises no
event, because the user moved the object and not the line.

### In the editor

- A **Connector** tool. Objects show their ports under the pointer; dragging from one to another
  connects them. Dropping on empty space leaves a free end.
- Dragging an end of an existing connector attaches it elsewhere. Dragging the middle of an elbow
  sets `bend`.
- Connectors follow **while** an object is dragged, not only afterwards.
- The attributes panel has route, ports and gap. The menus reach everything, as the specification
  requires for keyboard use.

## Commands

Both go at the end of the manifest, so existing command numbers don't change.

| Command | Errors | Contract |
|:--|:--|:--|
| `DR SET DATA (area; data)` | 1, 58, 72 | As above |
| `DR SET OBJECT (area; scope; properties)` | 1, 2, 37, 38, 47, 57, 58 | Merges `properties` into each object of the scope. `Null` removes one. One undo step; on an error nothing changes |

`DR SET OBJECT` accepts `data`, `connector`, `fill.opacity`, `line.opacity` and the
[effects](effects-and-styles.md), spelled as in the
document schema. Anything else gives 58: the existing commands already set it. Setting `connector`
on an object that isn't a line gives 47, an unknown object in `from` or `to` gives 2.

The specification says that new features go into options objects, not into more commands. That is why
there are only two: each takes an object, and later features can extend it without a third.

Locks count as for the existing commands: the fill and line colour locks cover opacity, and the
location lock covers `connector`. `data` can't be locked.

Opacity is included because files and every output format support it already, but no command, menu
or DrawKit function sets it.

### DrawKit

| Function | Does |
|:--|:--|
| `Area.showData($source; $rows)` | See "Handing over the rows" |
| `Area.connect($from; $to; $options) : cs.Shape` | `DR Draw line`, then `DR SET OBJECT` |
| `Shape.link($source; $key)`, `Shape.rules($rules)` | Set `data`. The name `data` is taken: it returns the object |
| `Shape.opacity($fill; $line)` | |
| The same three on `Selection` | |

## File format 2

The schema gets the optional object properties `data` and `connector`, and those of
[effects and styles](effects-and-styles.md). Both designs must be settled before version 2 is fixed.

- **The plugin writes the lowest version that can hold the drawing.** Without any of the new
  properties that is version 1, so 1.0 can still open it.
- 1.0 answers version 2 with error 54, "created with a later version". It does so today.
- A version 1 file that contains the new properties is still refused with 52.
- On load, an attachment to an object that doesn't exist, or to a connector, gives 52. So does an
  invalid rule. `drawctl validate` names the place.

## How it fits the code

| Part | Change |
|:--|:--|
| `Object.h` | `std::shared_ptr<const DataLink> data` on `Object`; `std::optional<Connector>` on `Segment`. Objects with the same rules share them |
| `Live.h/.cpp` (new, core) | Rows, and `look(object, row)`: a pure function that returns the properties to override |
| `Route.h/.cpp` (new, core) | `route(from, to, connector)`: a pure function |
| `Document` | At the end of the outermost `transact()`, before the step closes: route the connectors whose objects changed. The same after `refresh()`, but outside undo, because an evaluated field can change the height of a text |
| `Snapshot` | A shared pointer to the rows, never written. Drawing, printing and export then see the same data without new parameters |
| `Scene.cpp` | Applies `look()` while building, and draws endmarks along the first and last part of a route |
| `Geometry.cpp` | Outline, hit test, length and bounds of a line use `points` when there are any |
| `Persistence.cpp`, `append()` | Version 2; attachments renumbered with the copies |
| `Editor.cpp`, `Panels.cpp`, `Paint.cpp` | Tool, handles, preview while dragging, Data panel |

Two traps found while reading the code:

- `transactMerging()` keeps typing small by joining changes to one object. A connector that follows a
  growing text alternates with it, so every keystroke would be kept. It must join per object.
- `load()` replaces the whole snapshot. The rows must be put back afterwards, or opening a drawing
  would lose them.

Nothing here is specific to macOS or Windows.

### Speed

Goals to measure, on the machines named in the specification:

| Case | Goal |
|:--|:--|
| `DR SET DATA`, 10,000 rows | 100 ms |
| Redraw, 1,000 objects with 3 rules each | 33 ms, as without rules |
| Drag an object with 50 connectors among 5,000 objects | 33 ms per frame |

## What was tested for this design

In tool4d 21.3 and a small prototype, not in the plugin:

- `toCollection()` returns computed attributes, with and without naming them.
- `ds.Rooms.getInfo().primaryKey` gives the key column.
- 10,000 rows with 5 columns are 0.7 MB. Passing them to a plugin command took 11 ms. This includes
  making the JSON but not reading it into a table.
- The elbow rule found a clean route for all 251,248 combinations of two separate rectangles and two
  sides, chosen at random, with 4 bends at most. With `auto` at both ends, 2 were enough. For
  overlapping rectangles about half had no clean route, hence the fallback.

## Tests to write

| | Test | Expected |
|:--|:--|:--|
| 1 | Each property and operator; first match; missing column; wrong type | The table above |
| 2 | Save, undo and `DR Get document` with rows present | No trace of the data |
| 3 | A version 1 drawing opened and saved by 1.1 | Still version 1, same content |
| 4 | Move, turn, resize, delete an attached object, then undo and redo | Route and attachment as before |
| 5 | Copy one end, both ends, a group | As in "When things change" |
| 6 | The random route test, in C++ | No failure for separate objects |
| 7 | Typing 1,000 characters into a connected text | One undo step holding one change per object |
| 8 | Broken files: loops, missing IDs, 65 rules, huge numbers | Error 52, no crash |
| 9 | Screen, PDF, SVG and PNG of the same live drawing | The same look |
| 10 | Print a form with live data | Rows supplied in `On Printing Detail` appear |

## Order of work

Each step can be released by itself.

1. **Format 2 and `DR SET OBJECT`**, with opacity, gradients and shadows.
2. **Connectors** in the core and from code, then in the editor.
3. **`DR SET DATA` and rules**, then `showData()`, then the Data panel.
4. Manual, tutorial lessons (a flow chart, a live floor plan), brochure and site.

It should start when the Windows build passes: steps 2 and 3 change files the Windows work may touch.

## Not included

- Labels on connectors. Until then, a text next to the line; it doesn't follow.
- Routing around other objects, and automatic layout of trees and charts.
- Reading records without code, and refreshing without a call.
- Symbols, barcodes, tooltips and links. The `data` property is meant to serve them later.

## Decisions for the owner

| | Question | Proposed |
|:--|:--|:--|
| 1 | Is this 1.1, or should 1.0 wait for it? | 1.1. 1.0 is a faithful replacement and needs no new format |
| 2 | Are two new commands acceptable? | Yes. Putting rows or attachments into `DR SET AREA OPTIONS` would mix content with settings |
| 3 | May rules contain 4D formulas? | No. It would bring back the trust question and one call into 4D per object |
| 4 | Must the first version have labels on connectors? | Ask users who draw flow charts. It is the likeliest thing to be missed |
