//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// Run "Show values" first.
NEXT RECORD([Rooms])
If (End selection([Rooms]))
	FIRST RECORD([Rooms])
End if 
DR DO COMMAND($area.ref; 7006)
DR DO COMMAND($area.ref; 7006)
return "Now "+[Rooms]name+"."
