//%attributes = {}
// A floor plan as it could come from an architect: a PDF of walls and doors, at 1:75. Not a lesson.
#DECLARE() : 4D.File
var $plan : cs.Draw.Area
var $room : cs.RoomsEntity
var $door : Object
var $file : 4D.File
var $x; $y; $m : Real
$m:=1/0.75  // centimetres on paper for one metre
$plan:=cs.Draw.Area.new().units("cm"; "m"; 0.75).size(18; 15)
For each ($room; ds.Rooms.all())
	$plan.rectangle(1+($room.x*$m); 1+($room.y*$m); $room.width*$m; $room.height*$m).fill("#FFFFFF").stroke("#2B2B2B"; 4)
End for each 
For each ($door; [{x: 1.5; y: 3}; {x: 6; y: 3}; {x: 10; y: 3}; {x: 3; y: 4.5}; {x: 7.5; y: 4.5}; {x: 10.3; y: 4.5}])
	$x:=1+($door.x*$m)
	$y:=1+($door.y*$m)
	$plan.line($x; $y; $x+(0.9*$m); $y).stroke("#FFFFFF"; 6)
	$plan.arc($x; $y; 0.9*$m; 0.9*$m; $door.y=3 ? 0 : 270; 90).fill("#FFFFFF"; 1).stroke("#808080"; 0.75)
End for each 
$plan.text("Ground floor   1:75   12.00 m x 9.00 m"; 1; 13.6; 16).font("Arial"; 10; "plain"; "#555555")
$file:=tutorial_output().file("floor plan.pdf")
$plan.save($file)
$plan.close()
return $file
