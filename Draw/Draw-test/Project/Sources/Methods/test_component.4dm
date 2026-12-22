//%attributes = {"invisible":true,"preemptive":"capable"}
// K1 and K2: DrawKit's methods give the same drawings as the DR commands, and collect errors.
var $area; $other : cs.Draw.Area
var $a; $b; $r; $t : cs.Draw.Shape
var $set : cs.Draw.Selection
var $ref; $id; $i : Integer
var $s : Text
var $o : Object
var $blob : 4D.Blob
$area:=cs.Draw.Area.new()
$ref:=DR New offscreen area
$area.units("cm"; "m"; 1)
DR SET RULER($ref; 6; 8; 1; 1; 8)
$a:=$area.rectangle(1; 1; 6; 4; 0).fill("#EEF4FB").stroke("#1F6FB4"; 1).name("Kitchen").refnum(7)
$id:=DR Draw rectangle($ref; 1; 1; 7; 5; 0; 0)
DR SET FILL ATTRIBUTES($ref; $id; 3; 0x00EEF4FB)
DR SET LINE ATTRIBUTES($ref; $id; -1; 0x001F6FB4; 1)
DR SET NAME($ref; $id; "Kitchen")
DR SET REFNUM($ref; $id; 7)
$b:=$area.oval(8; 1; 3; 3).rotate(30).lock(["fillColor"])
$id:=DR Draw oval($ref; 8; 1; 11; 4; 0)
DR ROTATE($ref; $id; 30; 0)
DR LOCK($ref; $id; 8192; 1)
$area.arc(4; 9; 2; 2; 0; 90)
$id:=DR Draw arc($ref; 0; 90; 2; 2; 4; 9)
$area.line(1; 12; 5; 12).endmarks("end"; "arrow")
$id:=DR Draw line($ref; 1; 12; 5; 12; 0)
DR SET ENDMARKS($ref; $id; 1; 2)
$area.polygon([{x: 1; y: 14}; {x: 4; y: 14}; {x: 4; y: 17; c1: {x: 6; y: 15}; c2: {x: 6; y: 16}}]; True)
DR START POLYGON($ref)
DR POLYGON LINE($ref; 1; 14; 0)
DR POLYGON LINE($ref; 4; 14; 0)
DR POLYGON CURVE($ref; 6; 15; 6; 16; 4; 17; 0)
DR POLYGON LINE($ref; 1; 14; 0)
$id:=DR End polygon($ref)
$t:=$area.text("Kitchen 24 m²"; 1.2; 1.2; 5).font("Helvetica"; 10; ["bold"]).justify("center")
$id:=DR Draw text($ref; 1.2; 1.2; 6.2; 1.2; "Kitchen 24 m²"; 0; 0)
DR SET TEXT ATTRIBUTES($ref; $id; DR Font number("Helvetica"); 10; 1; -1; -1; -1)
DR SET TEXT ATTRIBUTES($ref; $id; -1; -1; -1; 1; -1; -1)
check($area.ok; JSON Stringify($area.errors))
check(JSON Stringify($area.document)=JSON Stringify(DR Get document($ref)); "the same drawing\n"+JSON Stringify($area.document)+"\n"+JSON Stringify(DR Get document($ref)))
check($area.all().length=6; "six objects")
check($a.type="rectangle"; $a.type)
$o:=$a.bounds
check((Abs($o.left-1)<0.001) & (Abs($o.bottom-5)<0.001); JSON Stringify($o))
check($t.data.text.justification="center"; JSON Stringify($t.data))

// Selections keep the user's selection
DR SELECT($area.ref; -1; 0)
DR SELECT($area.ref; $a.id; 1)
$b.toFront()
$t.toBack()
check($area.all().at(0).id=$t.id; "to back")
check($area.all().at(5).id=$b.id; "to front")
check(($area.selected().length=1) && ($area.selected().at(0).id=$a.id); "selection kept")
$set:=$area.all().where("type"; "line")
check($set.length=1; "where")
check($area.named("Kitchen").length=1; "named")
$r:=$area.all().where("type"; "arc").group()
check($r=Null; "one object is no group")
check(($area.errors.length=1) && ($area.errors[0].code=59); JSON Stringify($area.errors))
$area.clearErrors()
$r:=cs.Draw.Selection.new($area; [$a.id; $b.id]).align("left"; "").group()
check($r.type="group"; "group")
check(Abs($r.bounds.left-1)<0.001; "aligned")
$i:=0
$area.all().each(Formula($1.name("n")))
check($area.named("n").length=5; "each")

// K2: failures are collected and the rest applied
$a:=$area.rectangle(1; 20; 2; 2; 0)
$a.fill("not a color").rotate(400).justify("middle").stroke("#FF0000")
check($area.errors.length=3; JSON Stringify($area.errors))
check($a.data.line.color="#FF0000"; "the last call worked")
$area.clearErrors()

// Colors
check(cs.Draw.Style.me.color({red: 31; green: 111; blue: 180})=0x001F6FB4; "rgb")
check(cs.Draw.Style.me.color({index: 8})=0x0002ABEA; "index")
check(cs.Draw.Style.me.color("x")=-1; "no color")
check(cs.Draw.Style.me.rgb(0x001F6FB4).hex="#1F6FB4"; cs.Draw.Style.me.rgb(0x001F6FB4).hex)

// Output, pictures and batch
$blob:=$area.toBlob("png"; {scale: 1})
check($blob.size>200; "blob")
$i:=$area.all().length
$area.picture($area.toPicture(); 2; 2)
check($area.all().length=($i+1); "picture")
$o:=$area.all().at($i).bounds
check((Abs($o.left-2)<0.001) & (Abs($o.top-2)<0.001); "picture at the point: "+JSON Stringify($o))
$area.batch(Formula($1.oval(1; 1; 1; 1)))
check(($area.all().length=($i+2)) & (DR Get update mode($area.ref)=1); "batch")
$other:=cs.Draw.Area.new()
$other.document:=$area.document
check($other.ok & ($other.all().length=($i+2)); "document")
$other.close()
check($other.ok; "close")
$other.oval(1; 1; 1; 1)
check($other.errors[0].code=1; "closed")
check($area.ok; JSON Stringify($area.errors))
$area.close()
DR DELETE OFFSCREEN AREA($ref)
