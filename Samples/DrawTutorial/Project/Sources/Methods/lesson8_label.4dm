//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// Positions are 0, 0: the field goes to the start of the text.
var $id : Integer
$area.clear().units("cm"; "cm"; 1)
ALL RECORDS([Rooms])
ORDER BY([Rooms]; [Rooms]name)
$area.rectangle(1; 1; 12; 7; 0.4).fill("#FFFFFF").stroke("#1F6FB4"; 3)
$area.rectangle(1; 1; 12; 1.6; 0.4).fill("#1F6FB4").stroke("#1F6FB4"; 3)
$id:=$area.text(" "; 1.5; 3.2; 11).font("Helvetica"; 30; "bold"; "#243B53").id
DR INSERT FIELD($area.ref; $id; 0; 0; Table(->[Rooms]); Field(->[Rooms]name); "")
$id:=$area.text(" seats"; 1.5; 5; 11).font("Helvetica"; 16).id
DR INSERT FIELD($area.ref; $id; 0; 0; Table(->[Rooms]); Field(->[Rooms]seats); "")
$id:=$area.text(" m²"; 1.5; 6; 11).font("Helvetica"; 16).id
DR INSERT EXPRESSION($area.ref; $id; 0; 0; "[Rooms]width*[Rooms]height"; "##0.0")
return "References to [Rooms]. The next step shows the values of the current record."
