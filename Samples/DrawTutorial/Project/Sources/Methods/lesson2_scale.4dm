//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// 1 cm on paper is 0.5 m in the room. Draw in centimetres, read in metres.
var $desk : cs.Draw.Shape
$area.clear().units("cm"; "m"; 0.5)
DR SET DISPLAY($area.ref; 1; 1)  // rulers
$area.rectangle(1; 1; 12; 8).fill("#F7F9FB").stroke("#1F2933"; 3).name("Room")
$desk:=$area.rectangle(2; 2; DR Scale to base($area.ref; 1.6); DR Scale to base($area.ref; 0.8)).fill("#E8D5B5").stroke("#8A6D3B"; 1)
$area.text("Desk 1.60 × 0.80 m"; 2; 3.8; 5).font("Helvetica"; 10)
return "The desk is "+String(DR Base to scale($area.ref; $desk.bounds.right-$desk.bounds.left))+" m wide. The rulers show metres."
