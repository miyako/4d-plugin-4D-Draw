# Troubleshooting

| What you see | Why, and what to do |
|:--|:--|
| Nothing is drawn, `DR Error` is 1 | The area is not ready in `On Load`. Use a timer of 1 tick, as in [Getting started](01-getting-started.md#put-an-area-on-a-form) |
| `DR Error` is 1 in a form | The area's variable is not a Longint, or belongs to another process |
| I set a fill colour and nothing changed | The pattern is still 2, white. Pass pattern 3 |
| Everything is far too large | The area counts in inches. Call `DR SET RULER($area; 6; 6; 1; 1; 10)` for centimetres or `(11; 11; …)` for points |
| Error 69 with a PDF | `libpdfium.dylib` or `pdfium.dll` is missing from `Draw.bundle`. Copy the whole bundle again |
| Error -54 with a PDF | It needs a password, or the password is wrong: `$area.placePdf($file; {password: "…"})` |
| A button is where the drawing should be | The area is smaller than 300 × 150 points. Make it larger, or `DR SET ENTERABLE($area; 1; 1)` |
| `<<[Table]Field>>` instead of the value | Values are not shown: `DR DO COMMAND($area; 7006)`. Or the expression is [not trusted](04-database.md#expressions-and-safety) |
| Error 53 on opening an old file | It is a drawing of the 2004 plug-in. See the [migration guide](../migration/README.md#old-drawings) |
| Error 69 | The command needs a cooperative process, a form or a panel that is not available now |
| Error 54 | The drawing was made by a newer version of 4D Draw |
| Error 38 | Everything the command would change is locked |
| Two areas share a drawing at the start | Something was drawn into area -1, which every new area copies |
| A plug-in area is empty in print on Windows | `SET PRINT OPTION(Legacy printing layer option; 1)` before `PRINT SETTINGS` |
| The compiler warns "Missing parameter in the plug-in procedure call" | An optional parameter was left out. It works; pass 0 or "" to silence the warning |

To check an installation, run `DR New offscreen area`. A number above 0 means that the plug-in is loaded.

## Report a problem

Save the drawing as `.4dw` and note the version of 4D and of the plug-in, the system and the value of `DR Error`. Set the environment variable `DR_TRACE=1` before starting 4D from a terminal to log what each area receives.
