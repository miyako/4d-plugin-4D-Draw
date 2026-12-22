//%attributes = {"invisible":true}
var $s : Text
var $id : Integer
Case of 
	: (Form.step=2)
		$id:=DR Draw rectangle(drawArea; 0.28; 0.28; 2.78; 1.67; 0; 0)
		Form.before:=DR Count(drawArea; -1)
		$id:=New process("gui_full_helper"; 0; "helper"; Current form window; drawArea)
		SET TIMER(0)
		DR DO COMMAND(drawArea; 1011)
		Form.error:=DR Error($s)
		Form.after:=DR Count(drawArea; -1)
		CANCEL
End case 
