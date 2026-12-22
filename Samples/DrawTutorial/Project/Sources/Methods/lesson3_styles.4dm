//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
var $id : Integer
$area.clear()
$area.text("Plain, bold, italic, underlined"; 0.5; 0.5; 6.5).font("Helvetica"; 20)
$area.text("Outline and shadow"; 0.5; 1.1; 6.5).font("Helvetica"; 28; ["bold"; "outline"; "shadow"])
$area.text("日本語 · Français · Ελληνικά · العربية 🎨"; 0.5; 1.8; 6.5).font("Helvetica"; 20)
// Positions in the first text: 0 is before its first character
$id:=$area.all().at(0).id
DR SELECT($area.ref; $id; 1)
DR SET HIGHLIGHT($area.ref; $id; 7; 11)
DR SET TEXT ATTRIBUTES($area.ref; -3; -1; -1; 1; -1; -1; -1)
DR SET HIGHLIGHT($area.ref; $id; 13; 19)
DR SET TEXT ATTRIBUTES($area.ref; -3; -1; -1; 2; -1; -1; -1)
DR SET HIGHLIGHT($area.ref; $id; 21; 31)
DR SET TEXT ATTRIBUTES($area.ref; -3; -1; -1; 4; -1; -1; -1)
return "Scope -3 is the highlighted text. To edit text yourself, choose the text tool and click it."
