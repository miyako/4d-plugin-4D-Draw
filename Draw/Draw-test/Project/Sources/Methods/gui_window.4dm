//%attributes = {"invisible":true}
// H3 and D1: 4D 21 no longer has Open external window; cs.Draw.Window takes its place. The form
// only keeps the process's events running.
var drawArea; second : Integer
var events : Collection
var $form : Object
var $window : Integer
events:=New collection
DR ON EVENT("gui_on_event")
DR EVENT FILTER(-1; -1)
$form:=New object("step"; 0; "mode"; "window")
$window:=Open form window("draw_form"; Plain form window; 40; 40)
DIALOG("draw_form"; $form)
CLOSE WINDOW($window)
OB REMOVE($form; "drawing")
$form.events:=events
gui_result("gui_window"; $form)
