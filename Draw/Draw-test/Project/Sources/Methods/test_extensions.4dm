//%attributes = {"invisible":true,"preemptive":"capable"}
// DR SET DATA, DR SET OBJECT and DrawKit's connectors, live data and styles.
var $area : cs.Draw.Area
var $a; $b; $line; $t; $g : cs.Draw.Shape
var $record : cs.DrawingsEntity
var $ref; $id; $i; $pattern; $color : Integer
var $message; $style; $palette : Text
var $o; $before : Object
var $colors : Collection
var $blob : 4D.Blob

// The commands
$ref:=DR New offscreen area
$id:=DR Draw rectangle($ref; 1; 1; 3; 2; 0; 0)
$before:=DR Get document($ref)
check($before.version=1; "version 1 without the new properties")
DR SET OBJECT($ref; $id; {data: {source: "s"; key: 7; rules: [{set: "fill.color"; field: "c"}]}; shadow: {dy: 3; blur: 6}})
check(DR Error($message)=0; $message)
check(DR Get document($ref).version=2; "version 2 with them")
DR SET DATA($ref; {s: [{ID: 7; c: "#FF0000"}]})
check(DR Error($message)=0; $message)
$o:=DR Get object($ref; $id)
check($o.fill.color#"#FF0000"; "data never gets into the drawing")
DR SET OBJECT($ref; $id; {width: 3})
check(DR Error($message)=58; "unknown property: "+$message)
DR SET OBJECT($ref; $id; {connector: {route: "elbow"}})
check(DR Error($message)=47; "a rectangle is no connector: "+$message)
DR SET OBJECT($ref; 99; {shadow: Null})
check(DR Error($message)=2; "no object: "+$message)
DR SET DATA($ref; {s: 5})
check(DR Error($message)=58; "rows of a wrong shape: "+$message)
DR SET DATA(12345; {s: Null})
check(DR Error($message)=1; "no area: "+$message)
DR SET OBJECT($ref; $id; {data: Null; shadow: Null})
check(DR Get document($ref).version=1; "version 1 again")
DR DELETE OFFSCREEN AREA($ref)

// Connectors
$area:=cs.Draw.Area.new()
$a:=$area.rectangle(1; 1; 2; 1)
$b:=$area.rectangle(5; 1; 2; 1)
$line:=$area.connect($a; $b; {route: "elbow"; endmarks: "end"; to: {gap: 2}})
check($area.ok; JSON Stringify($area.errors))
$o:=$line.data
check(($o.connector.from.object=$a.id) & ($o.connector.to.object=$b.id) & ($o.connector.to.gap=2) & ($o.endmarks.at="end"); JSON Stringify($o))
check((Abs($line.bounds.left-3)<0.001) & (Abs($line.bounds.top-1.5)<0.001); JSON Stringify($line.bounds))
$b.moveBy(0; 3)
check(Abs($line.bounds.bottom-(4-(2/72)))<0.001; "the line follows: "+JSON Stringify($line.bounds))
$line:=$area.connect($a; {x: 1; y: 8})
check($area.ok & ($line.data.connector.to=Null); JSON Stringify($area.errors))
$i:=$area.all().length
$line:=$area.connect($a; $b; {route: "zigzag"})
check(($area.errors.length=1) & ($line.id=0) & ($area.all().length=$i); "a wrong route draws nothing: "+JSON Stringify($area.errors))
$area.clearErrors().connect($a; Null)
check($area.errors[0].code=2; JSON Stringify($area.errors))
$area.clearErrors()

// Rows from an entity selection, a group's row and text with placeholders
If (Data file#"")  // records need one: not with --dataless
	ds.Drawings.all().drop()
	For ($i; 1; 3)
		$record:=ds.Drawings.new()
		$record.name:="Room "+String($i)
		$record.amount:=$i*10
		$record.done:=($i=2)
		$record.due:=!2026-12-20!+$i
		$record.save()
	End for 
	$area.clear()
	$record:=ds.Drawings.query("name = :1"; "Room 2").first()
	$area.rectangle(1; 1; 3; 2).fill("#FFFFFF"; 3).rules([{set: "fill.color"; when: [{field: "done"; op: "="; value: True}; {field: "due"; op: ">="; value: "2026-12-22"}]; value: "#2E9E5B"}])
	$t:=$area.text("?"; 1; 1; 3; 1).rules([{set: "text"; value: "{name}: {amount;##0.0} m²"}])
	$g:=$area.all().group().link("rooms"; $record.ID)
	check($area.ok; JSON Stringify($area.errors))
	$area.showData("rooms"; ds.Drawings.all())
	check($area.ok; JSON Stringify($area.errors))
	check(DR Get text($area.ref; $t.id)="Room 2: 20.0 m²"; "live text: "+DR Get text($area.ref; $t.id))
	$blob:=$area.toBlob("svg")
	check(Position("#2E9E5B"; Convert to text($blob; "utf-8"))>0; "live colour, with a date and a group's row")
	$area.showData("rooms"; ds.Drawings.query("name = :1"; "Room 1"))
	check(DR Get text($area.ref; $t.id)="?"; "a row outside the selection does not show")
	$area.showData("rooms"; [{code: "x"; name: "n"; amount: 1}; {code: $record.ID; name: "Hall"; amount: 5}]; "code")
	check(DR Get text($area.ref; $t.id)="Hall: 5.0 m²"; "a collection: "+DR Get text($area.ref; $t.id))
	$area.showData("rooms"; Null)
	check($area.ok & (DR Get text($area.ref; $t.id)="?"); "data removed")
	$area.showData("rooms"; "text")
	check($area.errors[0].code=58; "wrong rows")
	$area.clearErrors()
	$t.link("")
	check(($t.data.data=Null) & $area.ok; "link removed")
End if 

// Styles: the palettes of DrawKit are those of the plugin
$area.clear()
$a:=$area.rectangle(1; 1; 2; 1)
For each ($palette; ["ocean"; "forest"; "sunset"; "berry"; "slate"; "pastel"])
	$colors:=cs.Draw.Style.me.palette($palette)
	For ($i; 1; 8)
		$a.style("flat"; $palette; $i)
		DR GET FILL ATTRIBUTES($area.ref; $a.id; $pattern; $color)
		check(cs.Draw.Style.me.rgb($color).hex=$colors[$i-1]; $palette+" "+String($i))
	End for 
End for each 
check(cs.Draw.Style.me.palette("none")=Null; "unknown palette")
For each ($style; ["classic"; "flat"; "card"; "outline"; "glass"; "blueprint"])
	$a.style($style)
	check($area.ok; $style+JSON Stringify($area.errors))
End for each 
$a.style("nice")
check($area.errors[0].code=58; "unknown style")
$area.clearErrors().style("card"; "forest"; 2)
$b:=$area.oval(4; 1; 2; 1)
check(($b.data.shadow#Null) & ($b.data.fill.color="#4D6B1F"); JSON Stringify($b.data))
$area.style("")
check($area.oval(4; 4; 2; 1).data.shadow=Null; "plain again")
$t:=$area.text("Own"; 1; 4)
$area.all().style({corner: 0.2; fill: {color: "#123456"; gradient: {kind: "linear"; angle: 270; stops: [{at: 0; shade: 0.2}; {at: 1; shade: 0}]}}; line: {width: 2; dash: [4; 2]}; font: {name: "Arial"; size: 14; color: "#FFFFFF"}})
check($area.ok; JSON Stringify($area.errors))
$o:=$a.data
check(($o.fill.color="#123456") & ($o.fill.gradient.stops.length=2) & ($o.line.width=2) & ($o.line.dash.length=2) & (Abs($o.cornerRadius-14.4)<0.01); JSON Stringify($o))
check($t.data.text.style.size=14; JSON Stringify($t.data))
$area.all().where("type"; "oval").opacity(0.5; 0.25)
check($area.ok & ($b.data.fill.opacity=0.5) & ($b.data.line.opacity=0.25); JSON Stringify($b.data))
$area.close()
