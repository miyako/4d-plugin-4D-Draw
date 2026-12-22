//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
var $l : cs.Draw.Shape
var $surface; $length : Real
$area.clear().units("cm"; "m"; 1)
$l:=$area.polygon([{x: 1; y: 1}; {x: 9; y: 1}; {x: 9; y: 4}; {x: 5; y: 4}; {x: 5; y: 8}; {x: 1; y: 8}]; True).fill("#DCEBFA").stroke("#1F6FB4"; 2)
// In base units: cm² and cm. At 1 cm = 1 m the numbers are also m² and m.
$surface:=DR Calculate area($area.ref; $l.id)
$length:=DR Calculate perimeter($area.ref; $l.id)
$area.text(String($surface)+" m²"; 1.5; 2; 6).font("Helvetica"; 24; "bold"; "#1F6FB4")
$area.text("Perimeter "+String($length)+" m"; 1.5; 3.2; 6).font("Helvetica"; 12)
return "Exact values, curves and rotated objects included."
