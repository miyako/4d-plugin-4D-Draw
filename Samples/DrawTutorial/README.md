# Tutorial project

Twelve lessons for 4D Draw. Each step shows its code beside the drawing it makes. The drawing is live: change it with the mouse, the tools and the menus.

| Lesson | Steps |
|:--|:--|
| 1. A first drawing | with DrawKit, with DR commands, patterns |
| 2. Units and scale | one to fifty, areas and lengths |
| 3. Text | styles, frames |
| 4. Lines and curves | lines and arrows, polygons and curves |
| 5. Arrange objects | a flow chart, change by name, align and group |
| 6. Drawings from data | a floor plan, from object to record, with arrays |
| 7. The editor | everything on, a viewer, in Japanese, open a panel |
| 8. Fields in a drawing | a label, show values, next record, print merge to PDF |
| 9. Save and export | save and open, export, in a field, print to PDF |
| 10. Errors and speed | two ways to check, draw once |
| 11. Styles, connectors and live data | styles, connectors, a live plan, change a record |

## Open it

You need 4D 21 LTS and a copy of the whole repository, because the project uses DrawKit from its source.

1. Create the folder `Samples/DrawTutorial/Plugins` and copy `Draw.bundle` there.
2. Open `Project/DrawTutorial.4DProject` in 4D.

The window opens by itself. To open it again, run the method `tutorial_open`.

Each step is a project method, `lesson<number>_<name>`. Copy one into your own project to start from it. Files that lessons write go to `Output`.

## Check it

`tutorial_check` runs every step that needs no window, compiles the project and prints `PASS` or `FAIL`. It also writes each drawing to `Output/check`, from which `tools/render_images.py` makes the pictures of the manual. In this folder:

```bash
"/Applications/4D 21.3 LTS (100719)/tool4d.app/Contents/MacOS/tool4d" --opening-mode interpreted --startup-method=tutorial_check --create-data "--data=$PWD/Data/check.4DD" "--project=$PWD/Project/DrawTutorial.4DProject"
```

`tutorial_form_check` runs all steps in the window, in 4D, and writes a picture of each lesson to the `Logs` folder beside the data file:

```bash
open -n -a "/Applications/4D 21.3 LTS (100719)/4D.app" --args --project "$PWD/Project/DrawTutorial.4DProject" --opening-mode interpreted --user-param tutorial_form_check
```
