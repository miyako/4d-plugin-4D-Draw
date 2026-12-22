//%attributes = {}
// Creates the sample data on first run, or again with $reset: the rooms of a small office.
#DECLARE($reset : Boolean)
var $room : Object
var $entity : cs.RoomsEntity
If ($reset)
	ds.Rooms.all().drop()
End if 
If (ds.Rooms.all().length=0)
	For each ($room; [\
		{name: "Reception"; x: 0; y: 0; width: 4; height: 3; seats: 2; taken: 2; color: "#FDF3D0"}; \
		{name: "Meeting room"; x: 4; y: 0; width: 5; height: 3; seats: 10; taken: 10; color: "#DCEBFA"}; \
		{name: "Kitchen"; x: 9; y: 0; width: 3; height: 3; seats: 4; taken: 4; color: "#FDE8D4"}; \
		{name: "Corridor"; x: 0; y: 3; width: 12; height: 1.5; seats: 0; taken: 0; color: "#F7F9FB"}; \
		{name: "Open space"; x: 0; y: 4.5; width: 6.5; height: 4.5; seats: 12; taken: 9; color: "#E2F3E4"}; \
		{name: "Studio"; x: 6.5; y: 4.5; width: 3; height: 4.5; seats: 3; taken: 2; color: "#F3E3F7"}; \
		{name: "Archive"; x: 9.5; y: 4.5; width: 2.5; height: 4.5; seats: 0; taken: 0; color: "#ECECF1"}])
		$entity:=ds.Rooms.new()
		$entity.fromObject($room)
		$entity.save()
	End for each 
End if 
