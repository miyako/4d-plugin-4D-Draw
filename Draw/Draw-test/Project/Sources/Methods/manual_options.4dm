//%attributes = {"invisible":true}
// Shown in the manual. Run by test_manual.
var $area : Integer
$area:=DR New offscreen area
// manual:begin
DR SET AREA OPTIONS($area; {language: "fr"; canvas: "adaptive"; expressions: "never"})
// manual:end
check(DR Error=0; "options")
check(DR Get area options($area).language="fr"; "language")
DR DELETE OFFSCREEN AREA($area)
