//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// Run "A floor plan" first. One call reads an attribute of every object, one call writes it.
var $i : Integer
ARRAY REAL($width; 0)
ARRAY LONGINT($color; 0)
DR SELECT BY ATTRIBUTE($area.ref; 0; 3; "Room")  // attribute 3 is the name
DR ATTRIBUTE TO ARRAY($area.ref; 0; 5; $width)  // 5 is the width
DR ATTRIBUTE TO ARRAY($area.ref; 0; 13; $color)  // 13 the fill colour
For ($i; 1; Size of array($width))
	$color{$i}:=$width{$i}>5 ? 0x00FFD766 : 0x00DCEBFA
End for 
DR ARRAY TO ATTRIBUTE($area.ref; 0; 13; $color)
return "Rooms wider than 5 cm on paper are yellow. It is one undo step."
