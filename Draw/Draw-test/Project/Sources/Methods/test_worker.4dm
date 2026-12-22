//%attributes = {"invisible":true,"preemptive":"capable"}
#DECLARE($signal : 4D.Signal)
var $i; $area; $id : Integer
var $blob : Blob
var $error; $s : Text
For ($i; 1; 100)
	$area:=DR New offscreen area
	DR SET RULER($area; 1; 1; 1; 1; 8)
	$id:=DR Draw rectangle($area; 1; 1; 2; 2; 0; 0)
	$id:=DR Draw text($area; 1; 3; 4; 4; "Text "+String($i))
	$blob:=DR Export to blob($area; -1; ["png"; "svg"; "pdf"][$i%3]; New object)
	If (DR Error($s)#0) | (BLOB size($blob)<100)
		$error:="export "+$s
	End if 
	DR DELETE OFFSCREEN AREA($area)
End for 
// A command that needs 4D's interface is refused here.
If (Process info(Current process).preemptive)
	$area:=DR New offscreen area
	DR OPEN DOCUMENT($area; ""; 0)
	If (DR Error($s)#69)
		$error:="a dialog in a preemptive process: "+String(DR Error($s))
	End if 
	DR DELETE OFFSCREEN AREA($area)
End if 
Use ($signal)
	$signal.error:=$error
	$signal.preemptive:=Process info(Current process).preemptive
End use 
$signal.trigger()
