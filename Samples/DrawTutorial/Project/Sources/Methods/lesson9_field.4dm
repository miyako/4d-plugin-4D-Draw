//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// plan_ is a picture field, notes an object field. A picture field shows the drawing in any list.
lesson5_flow($area)
READ WRITE([Rooms])
ALL RECORDS([Rooms])
DR AREA TO FIELD($area.ref; -2; Table(->[Rooms]); Field(->[Rooms]plan_); 0)
SAVE RECORD([Rooms])
$area.clear()
DR FIELD TO AREA($area.ref; Table(->[Rooms]); Field(->[Rooms]plan_))
return String(DR Count($area.ref; -1))+" objects came back from the picture field."
