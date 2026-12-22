//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
var $a; $b; $c; $group : cs.Draw.Shape
$area.clear()
$a:=$area.rectangle(0.5; 0.7; 1.5; 1).fill("#DCEBFA")
$b:=$area.oval(2.6; 1.3; 1; 1).fill("#FDE8D4")
$c:=$area.rectangle(4.2; 0.5; 1.2; 1.6).fill("#E2F3E4")
$group:=$area.all().align(""; "bottom").group()
$group.name("Skyline").lock(["deletion"]; True)
return "One "+$group.type+", aligned at the bottom. It is locked against deletion: press Backspace to see."
