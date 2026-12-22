//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// The same with the commands of 4D Draw. Code written for the 2004 plug-in looks like this.
var $id : Integer
var $text : Text
DR NEW DRAWING($area.ref)
$id:=DR Draw rectangle($area.ref; 0.5; 0.5; 3.5; 2.5; 0; 0)
DR SET FILL ATTRIBUTES($area.ref; $id; 3; 0x00DCEBFA)  // pattern 3 is solid
DR SET LINE ATTRIBUTES($area.ref; $id; -1; 0x001F6FB4; 2)
DR SET NAME($area.ref; $id; "Box")
$id:=DR Draw oval($area.ref; 4; 0.5; 7; 2.5; 0)
DR SET FILL ATTRIBUTES($area.ref; $id; 3; 0x00FDE8D4)
DR SET LINE ATTRIBUTES($area.ref; $id; -1; 0x00C9621A; 2)
$id:=DR Draw text($area.ref; 0.5; 3; 7; 3; "Drawn with DR commands"; 0; 0)
DR SET TEXT ATTRIBUTES($area.ref; $id; DR Font number("Helvetica"); 24; 1; 1; -1; -1)
return "The last error code is "+String(DR Error($text))+"."
