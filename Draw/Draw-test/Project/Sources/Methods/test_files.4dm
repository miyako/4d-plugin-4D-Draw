//%attributes = {"invisible":true}
var $area; $other; $w; $h : Integer
var $folder : 4D.Folder
var $type; $s : Text
var $picture; $svg : Picture
var $blob : Blob
var $before : Text
$folder:=Folder(Temporary folder; fk platform path).folder("draw_tests")
$folder.create()
$area:=DR New offscreen area
DR SET RULER($area; 1; 1; 1; 1; 8)
check(DR Draw rectangle($area; 1; 1; 3; 2; 0; 0)>0; "rectangle")
check(DR Draw text($area; 1; 3; 3; 4; "Grüße 日本")>0; "text")
$before:=JSON Stringify(DR Get document($area))
For each ($type; ["4DW"; "PNG"; "SVG"; "PDF"; "JPEG"])
	DR SAVE DOCUMENT($area; $folder.file("drawing."+Lowercase($type)).platformPath; $type; 0)
	check(DR Error($s)=0; "save "+$type)
	check($folder.file("drawing."+Lowercase($type)).size>100; "file "+$type)
End for each 
$other:=DR New offscreen area
For each ($type; ["4DW"; "PNG"; "SVG"])
	DR NEW DRAWING($other)
	DR OPEN DOCUMENT($other; $folder.file("drawing."+Lowercase($type)).platformPath; 0)
	check(DR Error($s)=0; "open "+$type)
	check(JSON Stringify(DR Get document($other))=$before; "same drawing from "+$type)
End for each 
DR OPEN DOCUMENT($other; $folder.file("missing.4dw").platformPath; 0)
check(DR Error($s)=-43; "missing file")

// Pictures: a PNG that holds the drawing, readable by 4D
$picture:=DR Area to picture($area; -1)
PICTURE PROPERTIES($picture; $w; $h)
check(($w>100) & ($h>100); "picture "+String($w)+"x"+String($h))
DR NEW DRAWING($other)
DR PICTURE TO AREA($other; $picture)
check(DR Error($s)=0; "from picture")
check(DR Count($other; -1)=2; "objects from the picture")
DR SET AREA OPTIONS($area; New object("pictureFormat"; "svg"))
$svg:=DR Area to picture($area; -1)
ARRAY TEXT($formats; 0)
GET PICTURE FORMATS($svg; $formats)
check($formats{1}=".svg"; "SVG picture")  // tool4d cannot measure it; form_test does
DR NEW DRAWING($other)
DR PICTURE TO AREA($other; $svg)
check(DR Count($other; -1)=2; "objects from the SVG picture")
CONVERT PICTURE($picture; ".jpg")
DR NEW DRAWING($other)
DR PICTURE TO AREA($other; $picture)
check(DR Count($other; -1)=1; "a photo becomes one picture")

$blob:=DR Export to blob($area; -1; "pdf"; New object)
check(BLOB size($blob)>500; "blob "+String(BLOB size($blob)))
$folder.file("bare.4dw").create()
DR DELETE OFFSCREEN AREA($area)
DR DELETE OFFSCREEN AREA($other)
$folder.delete(Delete with contents)
