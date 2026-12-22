//%attributes = {"invisible":true}
// L20, shorter: preemptive processes drawing and exporting at the same time.
var $signals : Collection
var $signal : 4D.Signal
var $i; $id : Integer
$signals:=New collection
For ($i; 1; 8)
	$signal:=New signal
	$signals.push($signal)
	$id:=New process("test_worker"; 0; "draw"+String($i); $signal)
End for 
For each ($signal; $signals)
	check($signal.wait(60); "worker ended")
	check($signal.error=""; "worker: "+$signal.error)
	check($signal.preemptive=Is compiled mode; "worker is preemptive when compiled")
End for each 
