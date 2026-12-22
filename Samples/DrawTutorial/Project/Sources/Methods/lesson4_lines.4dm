//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
var $i : Integer
$area.clear()
For each ($i; [0; 1; 2; 3; 4])
	$area.line(0.5; 0.6+($i*0.5); 3; 0.6+($i*0.5)).stroke("#1F2933"; [0.25; 1; 2; 4; 6][$i])
End for each 
$area.line(4; 0.6; 7; 0.6).stroke("#1F6FB4"; 2).endmarks("end"; "arrow")
$area.line(4; 1.1; 7; 1.1).stroke("#1F6FB4"; 2).endmarks("both"; "arrow")
$area.line(4; 1.6; 7; 1.6).stroke("#C9621A"; 1).endmarks("both"; "bar")
$area.text("3 in"; 4; 1.62; 3).font("Helvetica"; 11; "plain"; "#C9621A").justify("center")
$area.line(4; 2.6; 7; 2.1).stroke("#2E8540"; 4; 12)
return "Widths of 0.25 to 6 points, arrows, a dimension line, and a line with a pattern."
