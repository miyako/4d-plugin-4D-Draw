//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// Pattern 1 is none, 2 white, 3 solid. 4 to 36 are the patterns of the 2004 plug-in.
var $i; $column; $row : Integer
$area.clear()
For ($i; 1; 36)
	$column:=Mod($i-1; 6)
	$row:=($i-1)\6
	$area.rectangle(0.4+($column*1.15); 0.4+($row*1.1); 0.95; 0.7).fill("#1F4E79"; $i).stroke("#1F4E79"; 0.5)
	$area.text(String($i); 0.4+($column*1.15); 1.13+($row*1.1); 0.95).font("Helvetica"; 9; "plain"; "#52606D").justify("center")
End for 
return "The 36 patterns, sharp at every zoom and in print."
