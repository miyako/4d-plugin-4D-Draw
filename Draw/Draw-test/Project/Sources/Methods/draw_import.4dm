//%attributes = {"invisible":true}
// manual:begin
// Rebuilds a drawing from the file of draw_export. $encoding: "macintosh" or "windows-1252"
// for a file written by 4D 2004, "UTF-8" for one written by a later version.
#DECLARE($area : cs.Draw.Area; $file : 4D.File; $encoding : Text)
var $line; $decimal : Text
var $f : Collection
var $r : Collection  // the fields as numbers
var $i; $id : Integer
var $shape : cs.Draw.Shape
var $n : 4D.Function
GET SYSTEM FORMAT(Decimal separator; $decimal)
$n:=Formula(Num(Replace string($1.value; ","; "."); "."))
$area.clear()
For each ($line; Split string($file.getText($encoding; Document with CR); Char(Carriage return); sk ignore empty strings))
	$f:=Split string($line; Char(Tab))
	If ($f[0]="size")
		$area.units({k1: "in"; k6: "cm"; k11: "pt"}["k"+$f[1]]; {k1: "in"; k6: "cm"; k11: "pt"}["k"+$f[1]])
		$area.size($n.call(Null; {value: $f[2]}); $n.call(Null; {value: $f[3]}))
		continue
	End if 
	$r:=$f.map($n)
	$shape:=Null
	Case of 
		: ($r[0]=1)
			$shape:=$area.text(Replace string($f[19]; "¶"; Char(Carriage return)); $r[4]; $r[5]; $r[6]-$r[4]; $r[17]=1 ? $r[7]-$r[5] : 0)
			$shape.font(DR Font number($f[13])>0 ? $f[13] : ""; $r[14]; $r[15]; $r[9]).justify(["left"; "center"; "right"][$r[16]])
		: ($r[0]=5)
			$shape:=$area.rectangle($r[4]; $r[5]; $r[6]-$r[4]; $r[7]-$r[5]; $r[13])
		: ($r[0]=6)
			DR START POLYGON($area.ref)
			$i:=13
			While ($i<$f.length)
				If ($r[$i+2]=1)  // two control points, then the end of the curve
					DR POLYGON CURVE($area.ref; $r[$i]; $r[$i+1]; $r[$i+3]; $r[$i+4]; $r[$i+6]; $r[$i+7]; 0)
					$i+=9
				Else 
					DR POLYGON LINE($area.ref; $r[$i]; $r[$i+1]; 0)
					$i+=3
				End if 
			End while 
			$shape:=$area.shape(DR End polygon($area.ref))
		: ($r[0]=7)
			$shape:=$area.oval($r[4]; $r[5]; $r[6]-$r[4]; $r[7]-$r[5])
		: ($r[0]=8)
			$shape:=$area.arc($r[17]; $r[18]; $r[15]; $r[16]; $r[13]; $r[14])
		: ($r[0]=9)
			$shape:=$area.line($r[4]; $r[5]; $r[6]; $r[7])
			$shape.endmarks(["none"; "start"; "end"; "both"][$r[14]]; $r[13]=2 ? "bar" : "arrow")
		Else   // a picture: a box marks its place
			$shape:=$area.rectangle($r[4]; $r[5]; $r[6]-$r[4]; $r[7]-$r[5]).fill("#DDDDDD")
	End case 
	If ($shape#Null)
		If ($r[8]>0) & ($r[0]#1)
			DR SET FILL ATTRIBUTES($area.ref; $shape.id; $r[8]; $r[9])
		End if 
		If ($r[10]>0)
			DR SET LINE ATTRIBUTES($area.ref; $shape.id; $r[10]; $r[11]; $r[12])
		End if 
		$shape.name($f[3]).refnum($r[2])
		If ($r[1]#0)
			$shape.rotate($r[1])
		End if 
	End if 
End for each 
// manual:end
