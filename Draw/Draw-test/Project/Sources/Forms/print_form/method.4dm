var $s : Text
var $id : Integer
If (Form event code=On Printing Detail) | (Form event code=On Load)
	Form.events:=(Form.events=Null ? "" : Form.events)+String(Form event code)+" "
	If (printArea#0) & (Form.text=Null)
		$id:=DR Draw rectangle(printArea; 0.14; 0.14; 2.78; 1.67; 0; 0)
		DR SET FILL ATTRIBUTES(printArea; $id; 7; DR RGB to color(0; 30000; 65000))
		$id:=DR Draw oval(printArea; 3.06; 0.14; 5.83; 1.67)
		Form.text:=DR Draw text(printArea; 0.14; 1.94; 5.56; 2.78; "Printed 日本語 text"; 0; 0)
		// Live data given while the form prints
		$id:=DR Draw text(printArea; 3.4; 0.7; 5.6; 1.1; "no data"; 0; 0)
		DR SET OBJECT(printArea; $id; {data: {source: "s"; key: 1; rules: [{set: "text"; value: "Live {n}"}]}; style: "card"})
		DR SET DATA(printArea; {s: [{ID: 1; n: 42}]})
		Form.error:=DR Error($s)
	End if 
End if 
