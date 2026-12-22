//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
var $points : Collection
var $i : Integer
var $angle; $radius : Real
$area.clear()
$points:=[]
For ($i; 0; 9)  // a star
	$angle:=($i*36-90)*Degree
	$radius:=Mod($i; 2)=0 ? 1.4 : 0.6
	$points.push({x: 2+($radius*Cos($angle)); y: 2+($radius*Sin($angle))})
End for 
$area.polygon($points; True).fill("#FFD766").stroke("#B7791F"; 2)
// c1 and c2 are the control points of the curve that ends at x, y
$area.polygon([{x: 5.5; y: 3.2}; \
	{x: 5.5; y: 1.4; c1: {x: 2.8; y: 1.8}; c2: {x: 4.4; y: 0}}; \
	{x: 5.5; y: 3.2; c1: {x: 6.6; y: 0}; c2: {x: 8.2; y: 1.8}}]; True).fill("#F6B8C1").stroke("#C2334D"; 2)
return "Choose Object > Reshape to drag the points."
