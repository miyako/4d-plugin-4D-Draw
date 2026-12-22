//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// Run "A live plan" first. The record changes, and the drawing shows it.
var $room : cs.RoomsEntity
$room:=ds.Rooms.query("name = :1"; "Open space").first()
$room.taken:=$room.free=0 ? 9 : $room.seats
$room.save()
$area.showData("rooms"; ds.Rooms.all())
return $room.name+": "+String($room.free)+" free. Run it again to change it back."
