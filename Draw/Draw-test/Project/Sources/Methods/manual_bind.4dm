//%attributes = {"invisible":true}
// Shown in the manual. Run by test_manual.
var $area; $id : Integer
CREATE RECORD([Drawings])
$area:=DR New offscreen area
$id:=DR Draw rectangle($area; 1; 1; 3; 2; 0; 0)
DR SELECT($area; $id; 1)
// manual:begin
var $bind; $table : Integer
$table:=Table(->[Drawings])
$bind:=DR New bind
DR ADD TO BIND($bind; 5; $table; Field(->[Drawings]width))  // attribute 5 is the width
DR ADD TO BIND($bind; 13; $table; Field(->[Drawings]fill))  // 13 is the fill colour
DR ACTIVATE BIND($area; $bind; 1)  // 1: start from the drawing, 2: start from the fields
// manual:end
check(DR Error=0; "bind")
check([Drawings]width=2; "the field has the width")
DR DEACTIVATE BIND($area)
DR DELETE BIND($bind)
DR DELETE OFFSCREEN AREA($area)
UNLOAD RECORD([Drawings])
