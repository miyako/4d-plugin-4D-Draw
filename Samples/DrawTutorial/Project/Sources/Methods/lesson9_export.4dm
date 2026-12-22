//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
lesson5_flow($area)
var $folder : 4D.Folder
$folder:=tutorial_output()
$area.save($folder.file("flow.png"); {scale: 3; background: "#FFFFFF"})
$area.save($folder.file("flow.svg"))
$area.save($folder.file("flow.pdf"))
return "flow.png, flow.svg and flow.pdf are in the Output folder. The PNG and the SVG hold the drawing too: open one with File > Open."
