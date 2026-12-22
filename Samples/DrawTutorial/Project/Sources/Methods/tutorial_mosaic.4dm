//%attributes = {}
// 1,200 small objects, for the step "Draw once".
#DECLARE($area : cs.Draw.Area)
var $x; $y : Integer
var $hue : Real
var $color : Integer
For ($y; 0; 29)
	For ($x; 0; 39)
		$hue:=($x+$y)/68
		$color:=(Int(40+(190*$hue)) << 16)+(Int(90+(80*Sin($x/6))) << 8)+Int(200-(120*$hue))
		If (Mod($x+$y; 2)=0)
			$area.rectangle(0.4+($x*0.17); 0.4+($y*0.17); 0.15; 0.15).fill($color).stroke($color; 0.25)
		Else 
			$area.oval(0.4+($x*0.17); 0.4+($y*0.17); 0.15; 0.15).fill($color).stroke($color; 0.25)
		End if 
	End for 
End for 
