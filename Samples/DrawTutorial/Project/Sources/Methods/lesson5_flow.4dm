//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
var $names; $colors : Collection
var $i : Integer
var $y : Real
$area.clear()
$names:=["Request"; "Review"; "Approve"; "Archive"]
$colors:=["#DCEBFA"; "#FDF3D0"; "#E2F3E4"; "#ECECF1"]
For ($i; 0; 3)
	$y:=0.5+($i*1.3)
	$area.rectangle(2.5; $y; 2.4; 0.8; 0.15).fill($colors[$i]).stroke("#334E68"; 1.5).name("Step")
	$area.text($names[$i]; 2.5; $y+0.27; 2.4).font("Helvetica"; 15; "bold"; "#243B53").justify("center")
	If ($i<3)
		$area.line(3.7; $y+0.8; 3.7; $y+1.3).stroke("#334E68"; 1.5).endmarks("end"; "arrow")
	End if 
End for 
$area.polygon([{x: 4.9; y: 2.2}; {x: 6; y: 2.2}; {x: 6; y: 0.9}; {x: 4.9; y: 0.9}]; False).fill("#FFFFFF"; 1).stroke("#C2334D"; 1.5)
$area.line(5.1; 0.9; 4.9; 0.9).stroke("#C2334D"; 1.5).endmarks("end"; "arrow")
$area.text("rejected"; 6.1; 1.45; 0.9).font("Helvetica"; 11; "italic"; "#C2334D")
return String($area.named("Step").length)+" objects are named Step. The next step finds them by that name."
