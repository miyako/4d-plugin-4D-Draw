//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// Each [Rooms] record becomes a rectangle with a label. The reference number is the record's ID.
var $room : cs.RoomsEntity
var $left; $top; $width; $height : Real
$area.clear().units("cm"; "m"; 0.75)
For each ($room; ds.Rooms.all())
	$left:=1+DR Scale to base($area.ref; $room.x)
	$top:=1+DR Scale to base($area.ref; $room.y)
	$width:=DR Scale to base($area.ref; $room.width)
	$height:=DR Scale to base($area.ref; $room.height)
	$area.rectangle($left; $top; $width; $height).fill($room.color).stroke("#334E68"; 2.5).name("Room").refnum($room.ID)
	$area.text($room.name; $left; $top+0.4; $width).font("Helvetica"; 12; "bold"; "#243B53").justify("center")
	$area.text(String($room.width*$room.height; "##0.0")+" m²"; $left; $top+1; $width).font("Helvetica"; 10; "plain"; "#52606D").justify("center")
End for each 
return String($area.named("Room").length)+" rooms at 1:75."
