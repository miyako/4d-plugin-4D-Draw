//%attributes = {"invisible":true}
// H6: the area "plan" keeps its drawing in the field plan_ of the form's table.
var plan : Integer
var record : Object
record:=New object("adding"; True; "counts"; New collection)
FORM SET INPUT([Drawings]; "input")
ADD RECORD([Drawings]; *)
record.records:=Records in table([Drawings])
ADD RECORD([Drawings]; *)
record.adding:=False
ALL RECORDS([Drawings])
ORDER BY([Drawings]; [Drawings]ID; >)
MODIFY RECORD([Drawings]; *)
record.size:=Picture size([Drawings]plan_)
gui_result("gui_record"; record)
