//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
lesson5_flow($area)
var $saved : Object
$saved:=tutorial_pdf("printed.pdf")
$area.print()
tutorial_pdf_end($saved)
return "Output/printed.pdf: shapes and text, not a picture of them."
