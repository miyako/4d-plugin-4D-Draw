//%attributes = {"invisible":true}
#DECLARE($area : Integer)
var $id : Integer
gui_shot("gui_full_1")
$id:=DR Draw oval($area; 3.06; 0.28; 5.56; 1.67)
DR DO COMMAND($area; 1011)  // back to the form
