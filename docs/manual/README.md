# 4D Draw manual

4D Draw puts drawings in 4D: plans, labels, diagrams, maps, sketches. People draw them with the mouse in a form. Code draws them with commands or classes. A drawing prints as vectors, goes into a field, and exports as PNG, SVG, PDF or JPEG.

This plug-in runs in **4D 21 LTS or later**, on macOS (Apple silicon and Intel) and Windows (64-bit). It keeps the command language of the 4D Draw that came with 4D 2004, so old code runs. If you have such code, start with the [migration guide](../migration/README.md).

![A floor plan drawn from records](images/lesson6_plan.png)

## Chapters

1. [Getting started](01-getting-started.md): install the plug-in and make a first drawing
2. [Concepts](02-concepts.md): areas, objects, scope, units, colours, errors
3. [The editor](03-editor.md): what the user can do, and how to change that
4. [Working with records](04-database.md): fields in drawings, drawings in fields, print merge
5. [Files, pictures and printing](05-files-and-printing.md)
6. [The DrawKit classes](06-drawkit.md): `cs.Draw`
7. [Troubleshooting](07-troubleshooting.md)
8. [Styles, connectors and live data](08-styles-connectors-data.md)

## Reference

- [Commands](reference/README.md): all 150, by theme
- [Codes](reference/codes.md): attributes, units, events, patterns, menus
- [Error codes](reference/errors.md)
- [Compatibility](../compatibility.md) with the 2004 plug-in, command by command

The code in this manual runs in the plug-in's tests. The pictures are drawings made by that code.
