//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
var $words : Text
var $column : Integer
$words:="A variable frame is as tall as its text. Change the width and the lines wrap again."
$area.clear()
For ($column; 0; 2)
	$area.text($words; 0.5+($column*2.3); 0.6; 2).font("Georgia"; 13).justify(["left"; "center"; "right"][$column])
End for 
$area.text("Rotated text"; 1; 3.2; 3).font("Helvetica"; 22; "bold"; "#C9621A").rotate(20)
return "Drag a handle of a text: it wraps to the new width."
