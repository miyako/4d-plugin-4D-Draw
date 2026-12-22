//%attributes = {"invisible":true}
var $s : Text
var $id : Integer
Case of 
	: (Form.step=2)
		Form.loaded:=[DR Count(drawArea; -1); DR Count(second; -1)]
		$id:=DR Draw oval(drawArea; 0.28; 2.78; 1.67; 3.61)
		DR DO COMMAND(drawArea; 1006)
		Form.error:=DR Error($s)
		CANCEL
End case 
