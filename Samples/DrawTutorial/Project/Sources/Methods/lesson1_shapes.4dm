//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
// Lengths are in inches from the top left corner of the page.
$area.clear()
$area.rectangle(0.5; 0.5; 3; 2).fill("#DCEBFA").stroke("#1F6FB4"; 2).name("Box")
$area.oval(4; 0.5; 3; 2).fill("#FDE8D4").stroke("#C9621A"; 2)
$area.rectangle(0.5; 3; 3; 2; 0.4).fill("#E2F3E4").stroke("#2E8540"; 2)
$area.arc(5.5; 4; 1.5; 1; 30; 300).fill("#F3E3F7").stroke("#7B3FA0"; 2)
$area.text("Hello, 4D Draw"; 0.5; 5.4; 6.5).font("Helvetica"; 28; ["bold"]; "#1F2933").justify("center")
return "Five objects, drawn with cs.Draw.Area. Click one, drag it, or use the menus."
