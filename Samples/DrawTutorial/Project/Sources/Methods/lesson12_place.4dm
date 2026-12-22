//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// The page becomes a locked picture behind everything. "resize" makes the drawing as large as the page.
var $file : 4D.File
$file:=tutorial_plan()  // a PDF as an architect would send it
$area.clear().units("cm"; "m"; 0.75)
$area.placePdf($file; {page: 1; resize: true})
return String($area.pdfPages($file).length)+" page in "+$file.fullName+". Try to move the plan: it is locked."
