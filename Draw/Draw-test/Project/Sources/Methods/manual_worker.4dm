//%attributes = {"invisible":true}
// Shown in the manual. Run by test_manual.
// manual:begin
// In any process, preemptive ones included
var $area : cs.Draw.Area
var $picture : Picture
$area:=cs.Draw.Area.new()
$area.rectangle(0.5; 0.5; 3; 2).fill("#DCEBFA")
$area.text("Made on the server"; 0.5; 1.3; 3).justify("center")
$picture:=$area.toPicture()
$area.close()
// manual:end
check(Picture size($picture)>0; "picture")
