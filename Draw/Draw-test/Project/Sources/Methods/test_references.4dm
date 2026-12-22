//%attributes = {"invisible":true}
// References, expressions, print merge and binds against real records.
var $area; $text; $t; $i; $bind; $current : Integer
var $s : Text
var $file : 4D.File
var sideEffect : Boolean
$t:=Table(->[Drawings])
TRUNCATE TABLE([Drawings])
For ($i; 1; 3)
	CREATE RECORD([Drawings])
	[Drawings]name:=["North"; "East"; "West"][$i-1]
	[Drawings]amount:=$i*1000.5
	[Drawings]due:=!2026-01-01!+$i
	[Drawings]at:=?01:02:03?
	SAVE RECORD([Drawings])
End for 
ALL RECORDS([Drawings])
ORDER BY([Drawings]; [Drawings]ID; >)
GOTO SELECTED RECORD([Drawings]; 2)

$area:=DR New offscreen area
DR SET RULER($area; 1; 1; 1; 1; 8)
$text:=DR Draw text($area; 1; 1; 6; 2; "Region ")
DR INSERT FIELD($area; $text; 7; 7; $t; Field(->[Drawings]name); "")
check(DR Error($s)=0; "insert field")
check(DR Get text($area; $text)="Region <<[Drawings]name>>"; DR Get text($area; $text))
DR DO COMMAND($area; 7006)
check(DR Get text($area; $text)="Region East"; "value: "+DR Get text($area; $text))
NEXT RECORD([Drawings])
DR DO COMMAND($area; 7006)
DR DO COMMAND($area; 7006)
check(DR Get text($area; $text)="Region West"; "next: "+DR Get text($area; $text))

// Expressions are evaluated by 4D; one that fails gives an empty value and no dialog.
$text:=DR Draw text($area; 1; 3; 6; 4; "x")
DR INSERT EXPRESSION($area; $text; 0; 1; "1+2*3"; "")
check(DR Error($s)=0; "insert expression")
check(DR Get text($area; $text)="9"; "4D's left-to-right result: "+DR Get text($area; $text))
$text:=DR Draw text($area; 1; 4; 6; 5; "x")
DR INSERT EXPRESSION($area; $text; 0; 1; "Uppercase([Drawings]name)+\"!\""; "")
check(DR Get text($area; $text)="WEST!"; DR Get text($area; $text))
$text:=DR Draw text($area; 1; 5; 6; 6; "x")
DR INSERT EXPRESSION($area; $text; 0; 1; "1+("; "")
check(DR Get text($area; $text)=""; "bad expression: "+DR Get text($area; $text))

// R12: a drawing from elsewhere does not run its expressions.
var $other : Integer
var $document : Object
$document:=DR Get document($area)
$other:=DR New offscreen area
DR SET DOCUMENT($other; JSON Parse(Replace string(JSON Stringify($document); "1+2*3"; "test_side_effect")); 0)
check(DR Error($s)=0; "set document")
DR DO COMMAND($other; 7006)
DR DO COMMAND($other; 7006)
sideEffect:=False
DR DO COMMAND($other; 7006)
check(Not(sideEffect); "an untrusted expression ran")
DR DELETE OFFSCREEN AREA($other)

// Print merge: three pages in one PDF, and the current record comes back.
GOTO SELECTED RECORD([Drawings]; 2)
$file:=Folder(Temporary folder; fk platform path).file("draw_merge.pdf")
If ($file.exists)
	$file.delete()
End if 
var $print : Object
$print:=pdf_destination_set($file.platformPath)
If ($print.ok)
	DR PRINT MERGE($area; $t; 0; 0)
	check(DR Error($s)=0; "merge "+$s)
	var $size : Integer
	$size:=pdf_wait($file.platformPath)
	check([Drawings]name="East"; "record restored")
	check($file.exists; "merged PDF")
	var $pdf : Text
	var $content : Blob
	$content:=$file.getContent()
	$pdf:=BLOB to text($content; UTF8 text without length)
	check(Position("/Count 3"; $pdf)>0; "three pages")
	$file.delete()
	DR PRINT($area; 0; 0)
	check(DR Error($s)=0; "print "+$s)
	$size:=pdf_wait($file.platformPath)
	check($file.exists; "printed PDF")
	$file.delete()
	// One job: pages collected between 666 and 667
	DR EXPERT MODE($area; 666)
	DR PRINT($area; 0; 0)
	DR PRINT($area; 0; 0)
	check(Not($file.exists); "still collecting")
	DR EXPERT MODE($area; 667)
	$size:=pdf_wait($file.platformPath)
	$content:=$file.getContent()
	$pdf:=BLOB to text($content; UTF8 text without length)
	check(Position("/Count 2"; $pdf)>0; "one job of two pages")
	$file.delete()
End if 
pdf_destination_restore($print)

// H7: a bind between the selection and fields
var $a; $b : Integer
$a:=DR Draw rectangle($area; 1; 6; 2; 7; 0; 0)
$b:=DR Draw rectangle($area; 3; 6; 5; 7; 0; 0)
$bind:=DR New bind
DR ADD TO BIND($bind; 5; $t; Field(->[Drawings]width))
check(DR Error($s)=0; "add to bind "+$s)
DR ADD TO BIND($bind; 13; $t; Field(->[Drawings]fill))
check(DR Error($s)=0; "add to bind "+$s)
DR SELECT($area; -1; 0)
DR SELECT($area; $a; 1)
DR ACTIVATE BIND($area; $bind; 0)
check(DR Error($s)=58; "direction 0 "+$s)
DR ACTIVATE BIND($area; $bind; 1)
check(DR Error($s)=0; "activate "+$s)
check([Drawings]width=1; "width "+String([Drawings]width))
DR SELECT($area; $b; 1)
check([Drawings]width=-32000; "mixed "+String([Drawings]width))
DR DEACTIVATE BIND($area)
[Drawings]width:=3
DR SELECT($area; -1; 0)
DR SELECT($area; $a; 1)
DR ACTIVATE BIND($area; $bind; 2)
ARRAY REAL($w; 0)
DR ATTRIBUTE TO ARRAY($area; $a; 5; $w)
check($w{1}=3; "the field changed the object: "+String($w{1}))
DR DEACTIVATE BIND($area)
DR DELETE BIND($bind)
check(DR Error($s)=0; "delete bind")
DR DELETE OFFSCREEN AREA($area)
