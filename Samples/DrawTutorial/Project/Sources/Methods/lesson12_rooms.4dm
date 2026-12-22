//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// See-through rooms over the plan, coloured by the records.
var $room : cs.RoomsEntity
var $left; $top; $width; $height : Real
var $box; $name : cs.Draw.Shape
lesson12_place($area)
For each ($room; ds.Rooms.query("seats > 0"))
	$left:=1+DR Scale to base($area.ref; $room.x)
	$top:=1+DR Scale to base($area.ref; $room.y)
	$width:=DR Scale to base($area.ref; $room.width)
	$height:=DR Scale to base($area.ref; $room.height)
	$box:=$area.rectangle($left; $top; $width; $height).fill("#A7DDB5").opacity(0.5; 0).rules([\
		{set: "fill.color"; when: [{field: "free"; op: "="; value: 0}]; value: "#F29C94"}])
	$name:=$area.text($room.name; $left; $top+($height/2)-0.4; $width).font("Arial"; 12; "bold"; "#1F2933").justify("center").rules([\
		{set: "text"; value: "{name}: {free} free"}])
	cs.Draw.Selection.new($area; [$box.id; $name.id]).group().link("rooms"; $room.ID)
End for each 
$area.showData("rooms"; ds.Rooms.all())
return "The plan stays as it is. Only the shapes on it are linked to records."
