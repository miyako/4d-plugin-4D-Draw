//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// Run "A label" first. 7006 switches between names and values.
DR DO COMMAND($area.ref; 7006)
return "The current record is "+[Rooms]name+"."
