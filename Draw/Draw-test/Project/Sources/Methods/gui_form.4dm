//%attributes = {"invisible":true}
// Editing in a form: selection, typing, deleting, undo, two areas, events, a panel. With DR_IME_TEST=1
// the text comes from real key events and an input method composition instead.
var drawArea; second : Integer
var imeTest : Boolean
var events : Collection
var $form : Object
var $window : Integer
events:=New collection
DR ON EVENT("gui_on_event")
DR EVENT FILTER(-1; -1)
$form:=New object("step"; 0; "note"; ""; "ime"; Bool(imeTest))
$window:=Open form window("draw_form"; Plain form window; 60; 60)
DIALOG("draw_form"; $form)
CLOSE WINDOW($window)
$form.events:=events
gui_result(imeTest ? "gui_ime" : "gui_form"; $form)
