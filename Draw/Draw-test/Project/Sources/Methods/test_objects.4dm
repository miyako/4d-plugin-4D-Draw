//%attributes = {"invisible":true}
var $area; $a; $b; $text; $first; $last; $color; $pattern : Integer
var $l; $t; $r; $bottom; $x; $y : Real
var $object; $document : Object
var $s : Text
$area:=DR New offscreen area
DR SET RULER($area; 1; 1; 1; 1; 8)
$a:=DR Draw rectangle($area; 1; 1; 2; 3; 0; 0)
$b:=DR Draw oval($area; 3; 1; 4; 2)
check(($a>0) & ($b>$a); "objects")

// Text in both directions, and positions in UTF-16 units (T1)
$text:=DR Draw text($area; 1; 4; 4; 5; "A😀日本")
check($text>0; "text")
DR SET HIGHLIGHT($area; $text; 1; 2)
DR GET HIGHLIGHT($area; $first; $last)
check(($first=1) & ($last=3); "highlight "+String($first)+"-"+String($last))
check(DR Get text($area; -3)="😀"; "emoji")
check(DR Get text($area; $text)="A😀日本"; "whole text")

// Reals come back as reals: &8 and :8 are right
DR SCALE($area; $a; 1; 1; 0.25; 0.5)
DR GET BOUNDARY($area; $a; $l; $t; $r; $bottom)
check((Abs($r-1.25)<0.0001) & (Abs($bottom-2)<0.0001); "boundary "+String($r)+" "+String($bottom))
check(Abs(DR Calculate area($area; $a)-0.25)<0.0001; "area")

// Arrays
ARRAY REAL($h; 4)
ARRAY REAL($v; 4)
$h{1}:=5
$h{2}:=6
$h{3}:=6
$h{4}:=5
$v{1}:=5
$v{2}:=5
$v{3}:=6.5
$v{4}:=6.5
$b:=DR Array to polygon($area; $h; $v)
check($b>0; "polygon")
check(Abs(DR Calculate area($area; $b)-1.5)<0.0001; "polygon area")
ARRAY REAL($widths; 0)
DR ATTRIBUTE TO ARRAY($area; -1; 4; $widths)
check(Size of array($widths)=4; "one value per object: "+String(Size of array($widths)))
ARRAY LONGINT($ids; 0)
DR ATTRIBUTE TO ARRAY($area; -1; 0; $ids)
check(Size of array($ids)=4; "integer array")
ARRAY TEXT($names; 4)
$names{1}:="un"
$names{2}:="deux"
$names{3}:="三"
$names{4}:="quatre"
DR ARRAY TO ATTRIBUTE($area; -1; 3; $names)
check(DR Error($s)=0; "names")
ARRAY TEXT($back; 0)
DR ATTRIBUTE TO ARRAY($area; -1; 3; $back)
check($back{3}="三"; "names back")

// Objects
$object:=DR Get object($area; $a)
check($object.type="rectangle"; JSON Stringify($object))
$document:=DR Get document($area)
check(($document.objects.length=4) & ($document.format="com.4d.draw"); "document")
var $copy : Integer
$copy:=DR New offscreen area
DR SET DOCUMENT($copy; $document; 0)
check(DR Error($s)=0; "set document")
check(JSON Stringify(DR Get document($copy))=JSON Stringify($document); "same document")
DR SET DOCUMENT($copy; New object("a"; 1); 0)
check(DR Error($s)=52; "not a document")
check(DR Count($copy; -1)=4; "unchanged")
DR SET AREA OPTIONS($copy; New object("language"; "ja"; "undoLevels"; 5))
check(DR Get area options($copy).language="ja"; "options")

// The menu's name in the area's language, and undo
var $checked; $active : Integer
DR MENU STATUS($copy; 2001; $checked; $active; $s)
check($s="取り消し@"; $s)
DR SELECT($copy; -1; 1)
DR DO COMMAND($copy; 2006)
check(DR Count($copy; -1)=0; "clear")
DR DO COMMAND($copy; 2001)
check(DR Count($copy; -1)=4; "undo")

DR DELETE OFFSCREEN AREA($copy)
DR DELETE OFFSCREEN AREA($area)
check(DR Error($s)=0; "deleted")
