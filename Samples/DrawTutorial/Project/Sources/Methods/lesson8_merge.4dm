//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// One page per record of the selection.
lesson8_label($area)
var $saved : Object
$saved:=tutorial_pdf("merge.pdf")
DR PRINT MERGE($area.ref; Table(->[Rooms]); 0; 0)
tutorial_pdf_end($saved)
return String(Records in selection([Rooms]))+" pages in Output/merge.pdf."
