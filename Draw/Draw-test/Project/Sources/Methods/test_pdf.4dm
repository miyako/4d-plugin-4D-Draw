//%attributes = {"invisible":true,"preemptive":"capable"}
// DR Get PDF pages, DR Place PDF page and DrawKit's placePdf: a drawing becomes the plan of another.
var $area; $plan : cs.Draw.Area
var $page; $room : cs.Draw.Shape
var $pages : Collection
var $file : 4D.File
var $folder : 4D.Folder
var $message : Text
var $size; $i : Integer
var $o : Object
$folder:=Folder(Temporary folder; fk platform path).folder(Generate UUID)
$folder.create()
$file:=$folder.file("計画 plan.pdf")
$plan:=cs.Draw.Area.new()
$plan.rectangle(1; 1; 3; 2).fill("#FF0000")
$plan.text("Secret plan"; 1; 4)
$plan.save($file)
check($plan.ok & $file.exists; JSON Stringify($plan.errors))
$o:=$plan.document.settings
$plan.close()

$area:=cs.Draw.Area.new()
$pages:=$area.pdfPages($file)
check($area.ok; JSON Stringify($area.errors))
check($pages.length=1; "one page")
check((Abs($pages[0].width-$o.width)<1) & (Abs($pages[0].height-$o.height)<1); JSON Stringify($pages))
$room:=$area.rectangle(1; 1; 1; 1)
$page:=$area.placePdf($file; {resize: true})
check($area.ok; JSON Stringify($area.errors))
check($page.type="picture"; JSON Stringify($page.type))
check($area.document.objects[0].id=$page.id; "behind everything")
check($page.data.locks#0; "locked")
check(Position("Secret"; JSON Stringify($area.document))=0; "the PDF is not kept")
$page:=$area.placePdf($file; {x: 2; y: 1; lock: false; dpi: 72})
check(($page.data.locks=Null) & (Abs($page.data.frame.x-144)<0.01); JSON Stringify($page.data.frame))
$area.placePdf($file; {page: 2})
check($area.errors[0].code=58; "no page 2")
$area.clearErrors().placePdf($folder.file("none.pdf"))
check($area.errors[0].code=-43; "no file")
$area.clearErrors()
$folder.file("text.pdf").setText("hello")
check($area.pdfPages($folder.file("text.pdf"))=Null; "no PDF")
check($area.errors[0].code=52; JSON Stringify($area.errors))
$area.close()
$folder.delete(Delete with contents)
