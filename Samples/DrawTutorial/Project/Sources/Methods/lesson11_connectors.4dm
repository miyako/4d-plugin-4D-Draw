//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
var $step : Object
var $steps : Object
var $line : Object
$area.clear()
$steps:={}
For each ($step; [{name: "Order"; x: 0.4; y: 0.5; color: 1}; {name: "In stock?"; x: 2.9; y: 0.5; color: 3}; {name: "Ship"; x: 5.4; y: 0.5; color: 2}; \
	{name: "Buy"; x: 2.9; y: 2.3; color: 5}; {name: "Invoice"; x: 5.4; y: 3.4; color: 1}])
	$area.style("card"; "ocean"; $step.color)
	$steps[$step.name]:=$area.rectangle($step.x; $step.y; 1.7; 0.8; 0).name($step.name)
	$area.text($step.name; $step.x; $step.y+0.26; 1.7).font("Arial"; 15; "bold").justify("center")
End for each 
$area.style("")
For each ($line; [{from: "Order"; to: "In stock?"}; {from: "In stock?"; to: "Ship"}; {from: "In stock?"; to: "Buy"}; {from: "Buy"; to: "Ship"; leave: "right"; arrive: "left"}; {from: "Ship"; to: "Invoice"}])
	// Without a port the line chooses its sides. It doesn't avoid other objects.
	$area.connect($steps[$line.from]; $steps[$line.to]; {route: "elbow"; endmarks: "end"; \
		from: {port: $line.leave=Null ? "auto" : $line.leave}; to: {port: $line.arrive=Null ? "auto" : $line.arrive; gap: 2}}).stroke("#3C4F65"; 1.5)
End for each 
return "Drag a box: its lines follow. The Connector tool draws more."
