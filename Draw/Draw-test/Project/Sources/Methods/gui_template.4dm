//%attributes = {"invisible":true}
// A template beside the database starts an area's drawing, and Save as Template writes it.
var drawArea; second : Integer
var $form : Object
var $window; $area; $id : Integer
var $file : 4D.File
$file:=Folder(fk database folder).file("drawArea_.4DW")
$area:=DR New offscreen area
$id:=DR Draw rectangle($area; 0.28; 0.28; 2.78; 1.67; 0; 0)
$id:=DR Draw text($area; 0.28; 1.94; 4.17; 2.5; "From the template"; 0; 0)
DR SAVE DOCUMENT($area; File($file.path).platformPath; "4DW"; 0)
DR DELETE OFFSCREEN AREA($area)
$form:=New object("step"; 0; "mode"; "template"; "written"; $file.exists)
$window:=Open form window("draw_form"; Plain form window; 60; 60)
DIALOG("draw_form"; $form)
CLOSE WINDOW($window)
$form.saved:=JSON Parse($file.getText()).objects.length
$file.delete()
gui_result("gui_template"; $form)
