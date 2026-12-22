//%attributes = {"invisible":true}
// R8: a drawing kept in a picture, BLOB, text or object field comes back the same.
var $area; $other; $f; $t; $method : Integer
var $s; $before : Text
var $id : Integer
$area:=DR New offscreen area
$other:=DR New offscreen area
DR SET RULER($area; 1; 1; 1; 1; 8)
$id:=DR Draw rectangle($area; 1; 1; 3; 2; 0; 0)
$id:=DR Draw text($area; 1; 3; 3; 4; "日本語 €")
$before:=JSON Stringify(DR Get document($area))
$t:=Table(->[Drawings])
CREATE RECORD([Drawings])
For each ($f; [Field(->[Drawings]plan_); Field(->[Drawings]json); Field(->[Drawings]data); Field(->[Drawings]text)])
	DR AREA TO FIELD($area; -2; $t; $f; 0)
	check(DR Error($s)=0; "to field "+String($f))
End for each 
SAVE RECORD([Drawings])
var $key : Integer
$key:=[Drawings]ID
UNLOAD RECORD([Drawings])
QUERY([Drawings]; [Drawings]ID=$key)
check(Records in selection([Drawings])=1; "record")
For each ($f; [Field(->[Drawings]plan_); Field(->[Drawings]json); Field(->[Drawings]data); Field(->[Drawings]text)])
	DR NEW DRAWING($other)
	DR FIELD TO AREA($other; $t; $f)
	check(DR Error($s)=0; "from field "+String($f))
	check(JSON Stringify(DR Get document($other))=$before; "same drawing from field "+String($f))
End for each 
// Method 1 keeps only the picture.
DR AREA TO FIELD($area; -2; $t; Field(->[Drawings]plan_); 1)
DR FIELD TO AREA($other; $t; Field(->[Drawings]plan_))
check(DR Count($other; -1)=1; "picture only")
// -1: the method of the area's own preferences
DR SET PREFERENCES($area; -1; -1; -1; -1; -1; -1; 1)
DR AREA TO FIELD($area; -2; $t; Field(->[Drawings]plan_); -1)
check(DR Error($s)=0; "own method "+$s)
DR FIELD TO AREA($other; $t; Field(->[Drawings]plan_))
check(DR Count($other; -1)=1; "own method: picture only")
DR AREA TO FIELD($area; -2; $t; Field(->[Drawings]ID); 0)
check(DR Error($s)=31; "a number field cannot hold a drawing")
DR AREA TO FIELD($area; -2; 99; 1; 0)
check(DR Error($s)=24; "no such table")
DELETE RECORD([Drawings])
DR DELETE OFFSCREEN AREA($area)
DR DELETE OFFSCREEN AREA($other)
