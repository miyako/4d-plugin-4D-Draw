//%attributes = {"invisible":true}
// Shown in the manual. Run by test_manual.
var $area : Integer
$area:=DR New offscreen area
// manual:begin
DR EVENT FILTER($area; 1024+128+256)  // selection changed, object moved, object resized
DR ON EVENT("on_draw_event")
// manual:end
check(DR Error=0; "events")
DR ON EVENT("")
DR DELETE OFFSCREEN AREA($area)
