//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
lesson5_flow($area)
var $file : 4D.File
$file:=tutorial_output().file("flow.4dw")
$area.save($file)
$area.clear()
$area.open($file)
return "Saved as "+$file.fullName+" ("+String($file.size)+" bytes of JSON) and opened again."
