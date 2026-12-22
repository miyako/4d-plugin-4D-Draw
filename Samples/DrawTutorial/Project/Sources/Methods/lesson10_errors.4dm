//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
var $text; $result : Text
$area.clear()
DR DELETE($area.ref; 99)
$result:="DR Error: "+String(DR Error($text))+" "+$text
// DrawKit collects errors and goes on
$area.rectangle(1; 1; 2; 1).fill("nonsense").stroke("#C2334D"; 3)
$result+=Char(Line feed)+"cs.Draw: "+$area.errors[0].message+" The line colour was still set."
$area.clearErrors()
return $result
