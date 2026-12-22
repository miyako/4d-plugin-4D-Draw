//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// Drawn once. Each group is linked to a record, and its members have the rules.
var $room : cs.RoomsEntity
var $left; $top; $width; $height : Real
var $box; $name; $seats; $bar : cs.Draw.Shape
$area.clear().units("cm"; "m"; 0.75)
For each ($room; ds.Rooms.all())
	$left:=1+DR Scale to base($area.ref; $room.x)
	$top:=1+DR Scale to base($area.ref; $room.y)
	$width:=DR Scale to base($area.ref; $room.width)-0.15
	$height:=DR Scale to base($area.ref; $room.height)-0.15
	$box:=$area.rectangle($left; $top; $width; $height; 0.2).style("card"; "slate"; 6).rules([\
		{set: "fill.color"; when: [{field: "seats"; op: "="; value: 0}]; value: "#E2E8F0"}; \
		{set: "fill.color"; when: [{field: "free"; op: ">"; value: 0}]; value: "#A7DDB5"}; \
		{set: "fill.color"; value: "#F9C6C0"}])
	$name:=$area.text($room.name; $left; $top+0.3; $width).font("Arial"; 12; "bold"; "#1F2933").justify("center")
	$seats:=$area.text("?"; $left; $top+0.9; $width).font("Arial"; 10; "plain"; "#1F2933").justify("center").rules([\
		{set: "hidden"; when: [{field: "seats"; op: "="; value: 0}]; value: True}; \
		{set: "text"; value: "{free} of {seats} free"}])
	$bar:=$area.rectangle($left+$width-0.35; $top+0.2; 0.18; $height-0.4; 0.08).style("flat"; "ocean"; 1).rules([\
		{set: "hidden"; when: [{field: "seats"; op: "="; value: 0}]; value: True}; \
		{set: "level"; field: "used"}])
	cs.Draw.Selection.new($area; [$box.id; $name.id; $seats.id; $bar.id]).group().link("rooms"; $room.ID)
End for each 
$area.showData("rooms"; ds.Rooms.all())
return "The drawing holds no numbers, only the rules."
