//%attributes = {"invisible":true}
#DECLARE($area : Integer; $path : Text)
// The manual shows the lines after "2004:" in place of the line above, which 4D 2004 cannot read.
// manual:begin
// draw_export (area; path)   For the old 4D: uses only what 4D 2004 has.
// 2004: C_LONGINT($1; $area)
// 2004: C_TEXT($2; $path)
// 2004: $area:=$1
// 2004: $path:=$2
C_LONGINT($copy; $i; $k; $id; $type; $n; $a; $b; $c; $d; $e; $f)
C_TEXT($line; $t; $tab)
C_REAL($x1; $y1; $x2; $y2; $w)
C_TIME($file)
$tab:=Char(9)
$file:=Create document($path)
$copy:=DR New offscreen area
DR NEW DRAWING($copy)
DR AREA TO AREA($area; $copy; 3)
DR LOCK($copy; -1; -1; 0)
DR UNGROUP($copy; -1; -1)
ARRAY REAL($h; 0)
ARRAY REAL($v; 0)
ARRAY INTEGER($z; 0)
DR GET DOCUMENT SIZE($copy; $x1; $y1)
DR GET RULER($copy; $a; $b; $x2; $y2; $c)
SEND PACKET($file; "size"+$tab+String($a)+$tab+String($x1)+$tab+String($y1)+Char(13))
For ($i; 1; DR Count($copy; -1))
	$id:=DR Get ID($copy; -1; $i)
	$type:=DR Get object type($copy; $id)
	$line:=String($type)+$tab+String(DR Get rotation($copy; $id))+$tab+String(DR Get refnum($copy; $id))+$tab+DR Get name($copy; $id)
	DR ROTATE($copy; $id; 0; 0)  // positions are those of the object before rotation
	DR GET BOUNDARY($copy; $id; $x1; $y1; $x2; $y2)
	If ($type=9)
		DR GET LINE SPECS($copy; $id; $x1; $y1; $x2; $y2)
	End if 
	$line:=$line+$tab+String($x1)+$tab+String($y1)+$tab+String($x2)+$tab+String($y2)
	$a:=0
	$b:=0
	If (($type#9) & ($type#3) & ($type#4))
		DR GET FILL ATTRIBUTES($copy; $id; $a; $b)
	End if 
	$c:=0
	$d:=0
	$w:=0
	If (($type#1) & ($type#3) & ($type#4))
		DR GET LINE ATTRIBUTES($copy; $id; $c; $d; $w)
	End if 
	$line:=$line+$tab+String($a)+$tab+String($b)+$tab+String($c)+$tab+String($d)+$tab+String($w)
	Case of 
		: ($type=1)
			DR GET TEXT ATTRIBUTES($copy; $id; $a; $b; $c; $d; $e; $f)
			$t:=Replace string(DR Get text($copy; $id); $tab; " ")
			$t:=Replace string($t; Char(13); "¶")
			$line:=$line+$tab+DR Font name($a)+$tab+String($b)+$tab+String($c)+$tab+String($d)+$tab+String($e)+$tab+String($f)+$tab+$t
		: ($type=5)
			$line:=$line+$tab+String(DR Get corner rounding($copy; $id))
		: ($type=6)
			DR POLYGON TO ARRAY($copy; $id; $h; $v; $z)
			For ($k; 1; Size of array($h))
				$line:=$line+$tab+String($h{$k})+$tab+String($v{$k})+$tab+String($z{$k})
			End for 
		: ($type=8)
			DR GET ARC SPECS($copy; $id; $a; $b; $x1; $y1; $x2; $y2)
			$line:=$line+$tab+String($a)+$tab+String($b)+$tab+String($x1)+$tab+String($y1)+$tab+String($x2)+$tab+String($y2)
		: ($type=9)
			DR GET ENDMARKS($copy; $id; $a; $b)
			$line:=$line+$tab+String($a)+$tab+String($b)
	End case 
	SEND PACKET($file; $line+Char(13))
End for 
CLOSE DOCUMENT($file)
DR DELETE OFFSCREEN AREA($copy)
// manual:end
