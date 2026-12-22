//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
var $styles; $palettes : Collection
var $i : Integer
var $x; $y : Real
$area.clear()
$styles:=["classic"; "flat"; "card"; "outline"; "glass"; "blueprint"]
$palettes:=["ocean"; "forest"; "ocean"; "berry"; "sunset"; "slate"]
For ($i; 0; 5)
	$x:=0.4+(($i%3)*2.4)
	$y:=0.5+(($i\3)*1.5)
	$area.style($styles[$i]; $palettes[$i]; 1)  // for what is drawn from now on
	$area.rectangle($x; $y; 2; 1; 0)
	$area.text($styles[$i]; $x; $y+0.33; 2).font("Arial"; 18; "bold").justify("center")
End for 
$area.style("")
// Your own style is an object. Shades change with the fill colour.
$area.oval(0.4; 3.6; 2; 1).style({fill: {color: "#F2A541"; gradient: {kind: "radial"; stops: [{at: 0; shade: 0.5}; {at: 1; shade: -0.1}]}}; \
	line: {color: "#B4371F"; width: 2; dash: [6; 3]}; shadow: {dy: 4; blur: 12; opacity: 0.35}})
$area.text("Your own"; 0.4; 3.95; 2).font("Arial"; 16; "bold"; "#5B2333").justify("center")
return "Six styles, each with a palette, and one of your own."
