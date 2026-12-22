//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// batch draws the area once, when the formula ends.
var $start : Integer
$start:=Milliseconds
$area.clear().batch(Formula(tutorial_mosaic($1)))
return String($area.all().length)+" objects in "+String(Milliseconds-$start)+" ms."
