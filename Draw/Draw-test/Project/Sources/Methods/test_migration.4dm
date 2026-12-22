//%attributes = {"invisible":true}
// The two methods of the migration guide: a drawing written out and rebuilt is the same.
var $a; $b : cs.Draw.Area
var $file : 4D.File
var $i; $n : Integer
var $x; $y : Object
var $key : Text
$file:=Folder(Temporary folder; fk platform path).file("draw_export.txt")
$a:=cs.Draw.Area.new()
$a.units("cm"; "cm")
$a.rectangle(1; 1; 6; 4; 0.5).fill("#DCEBFA"; 12).stroke("#1F6FB4"; 2).name("Room").refnum(42).rotate(30)
$a.oval(8.25; 1; 3; 2.5).fill("#FDE8D4").rotate(15)
$a.arc(4; 9; 2; 1.5; 30; 200).fill("#112233")
$a.line(1; 12; 5; 13.5).stroke("#C9621A"; 4).endmarks("both"; "bar")
$a.polygon([{x: 1; y: 14}; {x: 4; y: 14}; {x: 4; y: 17; c1: {x: 6; y: 15}; c2: {x: 6; y: 16}}]; True).fill("#FFD766")
$a.text("Two lines"+Char(Carriage return)+"日本語"; 8; 6; 5).font("Helvetica"; 14; ["bold"]; "#C2334D").justify("center").rotate(45)
$a.all().where("type"; "oval").at(0).name("Oval")
DR SELECT($a.ref; -1; 0)
DR SELECT($a.ref; 1; 1)
DR SELECT($a.ref; 2; 1)
DR GROUP($a.ref; 0)
draw_export($a.ref; $file.platformPath)
$b:=cs.Draw.Area.new()
draw_import($b; $file; "UTF-8")
check($a.ok & $b.ok; JSON Stringify($b.errors))
DR UNGROUP($a.ref; -1; -1)
$n:=$a.all().length
check($n=$b.all().length; "count "+String($n)+" "+String($b.all().length))
For ($i; 0; $n-1)
	$x:=$a.all().at($i)
	$y:=$b.all().at($i)
	check($x.type=$y.type; "type "+$x.type)
	For each ($key; ["left"; "top"; "right"; "bottom"])
		check(Abs($x.bounds[$key]-$y.bounds[$key])<0.001; $x.type+" "+$key+" "+String($x.bounds[$key])+" "+String($y.bounds[$key]))
	End for each 
	For each ($key; ["name"; "refnum"; "rotation"; "fill"; "line"; "endmarks"; "cornerRadius"])
		check(JSON Stringify({v: $x.data[$key]})=JSON Stringify({v: $y.data[$key]}); $x.type+" "+$key+" "+JSON Stringify($x.data)+JSON Stringify($y.data))
	End for each 
End for 
check($a.all().at($n-1).data.text.content=$b.all().at($n-1).data.text.content; "text")
$file.delete()
$a.close()
$b.close()
