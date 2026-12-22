//%attributes = {"invisible":true}
// Edit in full window: a modal window on the same drawing. A second process ends it.
var drawArea; second : Integer
var $form : Object
var $window : Integer
$form:=New object("step"; 0; "mode"; "full")
$window:=Open form window("draw_form"; Plain form window; 60; 60)
DIALOG("draw_form"; $form)
CLOSE WINDOW($window)
gui_result("gui_full"; $form)
