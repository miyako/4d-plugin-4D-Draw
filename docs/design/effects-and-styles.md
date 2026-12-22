# Effects and styles

Design for 4D Draw 1.1. Status: **implemented and tested on macOS**, not yet on Windows. 23 December 2026.
It shares file format 2 and `DR SET OBJECT` with
[live drawings and connectors](live-drawings-and-connectors.md).

A customer judges a product by its screens before knowing what it does. Today a drawing made with
the defaults has square corners, thin black lines and flat colours, and looks like 2004. The aim is
that **an ordinary developer gets an attractive drawing without being a designer.**

![The same objects with today's defaults and with effects](effects-before-after.png)

*Made with a prototype on the plugin's own drawing engine, not with the plugin.*

Where the plugin differs from this design, [the manual](../manual/08-styles-connectors-data.md) is right:

- The Styles panel shows a style on the drawing first, with OK and Cancel, and does not remember the last one.
- A see-through shape has no shadow under itself.
- Shadows are not cached: 1,000 cards with rules draw in about 30 ms on an Apple silicon Mac, within the goal.
- Gradients in imported SVG files are not kept. Picture adjustments can be set in code only.

## Two parts

1. **Effects**: gradients, soft shadows, dashes, round line ends and picture adjustments.
2. **Styles**: ready-made combinations of them, applied with one click or one call. This is the part
   that sells. Effects alone would only move the design work to the developer.

## Effects

| Effect | Property | Applies to |
|:--|:--|:--|
| Gradient | `fill.gradient` | Rectangle, oval, arc, closed polygon |
| Shadow or glow | `shadow` | Every object except a group |
| Dashes | `line.dash` | Every object with a line |
| Line ends and corners | `line.cap`, `line.join` | The same |
| Picture adjustments | `picture.adjust`, `picture.cornerRadius` | Pictures |

### Gradient

```json
"gradient": {"kind": "linear", "angle": 270, "stops": [{"at": 0, "shade": 0.22}, {"at": 1, "shade": -0.12}]}
```

- `kind` is `linear` or `radial`. `angle` is counter-clockwise in degrees, like every angle in
  4D Draw, so 270 runs from top to bottom.
- 2 to 8 stops. Each has either a `color`, or a **`shade`** from -1 (black) to 1 (white) that is mixed
  into the object's own fill colour.
- Shades keep the fill colour in charge. Existing code that sets it, and live rules such as "green
  when seats are free", work on an object with a gradient and recolour all of it.
- A gradient needs fill pattern 3 (solid). Any other pattern is drawn as before.

### Shadow

```json
"shadow": {"dx": 0, "dy": 3, "blur": 10, "color": "#102A43", "opacity": 0.25}
```

- Lengths are in points. A glow is a shadow with a light colour and no offset.
- It follows the shape. Without a fill it follows the line; for text, the letters; for a picture,
  its frame.
- It always falls the same way on the page, even when the object is turned.
- It doesn't count for selecting, aligning, size or connectors. It does count for the edges of an
  exported picture, so that it isn't cut off.

### Lines and pictures

- `dash` is a list of 2 to 8 lengths in points, `cap` is `butt` or `round`, `join` is `miter` or
  `round`.
- `adjust` has `brightness`, `contrast` and `saturation` from -1 to 1, `tint` (a colour) and `blur`
  in points. The original picture is kept in the file, so everything can be undone later.

### Left out on purpose

Bevels, 3D, reflections, blend modes and frosted glass. They go out of fashion quickly, and they
can't be written to SVG or PDF without turning objects into bitmaps.

## Styles

A style is a named set of properties. **Applying one sets those properties and keeps no link**, so
drawings stay self-contained and nothing changes behind the user's back.

| Built-in style | Look |
|:--|:--|
| Classic | Today's look. Stays the default for existing code |
| Flat | No outline, round corners |
| Card | Flat, with a gentle gradient and a soft shadow |
| Outline | Coloured line, pale fill |
| Glass | See-through fill, thin light line |
| Blueprint | White lines and text on blue |

A **palette** is a separate choice: 8 colours with matching text and line colours, checked for
readable contrast. Each style works with each palette.

- **Editor.** A **Styles** panel shows the selection in each style; one click applies it.
- **DrawKit.** `$area.selected().style("card")`, `$area.style("card"; "ocean")` for objects drawn
  from now on, and `cs.Draw.Style.palette("ocean")` for the colours.
- **Your own.** A style is an object, so a company look can live in the database:
  `$shape.style({corner: 9; fill: {…}; shadow: {…}})`.
- Existing code and new documents keep the classic look. The `DR` commands must not change what
  they draw. The editor remembers the last style used in an area until it closes.

## Results in each format

| | Gradient | Shadow | Picture adjustments |
|:--|:--|:--|:--|
| Screen, PNG, JPEG | Yes | Yes | Yes |
| PDF | Stays vector | The shadow is a small bitmap; shape and text stay vector | A new bitmap |
| SVG | Standard gradient | Standard blur filter | A new bitmap |
| Print on macOS | As PDF | As PDF | As PDF |
| Print on Windows | At printer resolution | The same | The same |

Dark appearance: gradient colours adapt like other colours. Shadows don't.

## How it fits the code

- `Fill`, `Line`, `Picture` and `Object` get optional members; objects without effects cost nothing.
- `Scene` carries gradient and shadow, so screen, PDF, SVG and print keep using one description.
- `Painter` in `Skia.cpp` draws the shadow first, with a **mask blur on the shape only**, then the
  shape. It must not use Skia's drop shadow filter; the next section shows why.
- `Svg.cpp` writes gradients and filters. `inkBounds()` and the culling in `paint()` include shadows.
- `SvgImport.cpp` can keep linear and radial gradients, which it doesn't today.
- `DR SET OBJECT` accepts the new properties. The fill, line and shape locks cover them.

Live rules may also set `shadow.color` and `shadow.opacity`, for example to make an overdue task glow.

## What was tested

A prototype with the plugin's Skia build, on this Mac. 1,000 rounded rectangles with text on a
2,400 × 1,600 pixel canvas:

| | Time | In PDF |
|:--|--:|:--|
| Flat | 23 ms | Vector |
| Gradient | 60 ms | Vector |
| Gradient and shadow, **mask blur** | 109 ms | Shape and gradient vector, shadow a bitmap |
| Gradient and shadow, Skia's drop shadow filter | 1,414 ms | **The whole shape becomes a bitmap** |

- Text stayed text in all four.
- 109 ms misses the goal of 33 ms for 1,000 objects. Blurred shadows must therefore be cached per
  size, and left out while dragging if a frame takes too long.
- Rounded rectangles are Skia's fastest case for blurs. Other shapes, and Windows, were not measured.
- Not tested: how 4D itself shows an SVG with a blur filter. If it doesn't, pictures given to 4D as
  SVG need the shadow as a bitmap. PNG is the default there.

## Tests to write

| | Test | Expected |
|:--|:--|:--|
| 1 | Every built-in style with every palette | Text contrast at least 4.5:1; a stored picture to compare with |
| 2 | One live drawing in PNG, PDF and SVG | The same look |
| 3 | PDF of 100 cards | Text can be selected; no bitmap except shadows |
| 4 | Fill colour set by command, bind and live rule on a gradient | The whole gradient changes colour |
| 5 | A shadow at the edge of an exported object | Not cut off |
| 6 | A drawing without effects | Still version 1, pixels unchanged |

## Order of work

1. Gradient, shadow, dashes and line ends in the core and every format, set from code.
2. Styles and palettes in DrawKit, then the Styles panel.
3. Picture adjustments.
4. Gallery pictures, brochure and site, which should then show the new look.

## Decision for the owner

**Should the editor's tools draw in "Card" style by default in new projects?** Proposed: no for 1.1.
Users of 4D Draw 2004 expect the classic look, and an area option can turn it on.
