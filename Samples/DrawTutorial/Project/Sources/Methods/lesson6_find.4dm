//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// Run "A floor plan" first. Colours the rooms with free seats, and reads the record behind each.
var $shape : cs.Draw.Shape
var $room : cs.RoomsEntity
var $free : Integer
var $i : Integer
For ($i; 0; $area.named("Room").length-1)
	$shape:=$area.named("Room").at($i)
	$room:=ds.Rooms.get(DR Get refnum($area.ref; $shape.id))
	If ($room.seats>$room.taken)
		$shape.fill("#BFE8C5")
		$free+=$room.seats-$room.taken
	Else 
		$shape.fill("#ECECF1")
	End if 
End for 
return String($free)+" free seats, in the green rooms."
