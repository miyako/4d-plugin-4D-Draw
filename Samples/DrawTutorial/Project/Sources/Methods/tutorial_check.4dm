//%attributes = {}
// Runs every step that needs no window on an offscreen area and prints PASS, or FAIL and what
// failed. Each drawing is saved as Output/check/<method>.4dw. Run it in tool4d (see README.md).
var $lesson; $step; $entry : Object
var $area : cs.Draw.Area
var $message : Text
var $failures : Collection
var $count; $skipped : Integer
var $folder : 4D.Folder
var $say : Integer
If (Data file="")
	LOG EVENT(Into system standard outputs; "FAIL: tutorial_check needs a data file (--create-data --data=…)\n"; Error message)
	return 
End if 
tutorial_seed(True)
$folder:=tutorial_output().folder("check")
$folder.create()
$failures:=[]
$area:=cs.Draw.Area.new()  // one area for all, as in the window: some steps continue the one before
For each ($lesson; tutorial_lessons())
	For each ($step; $lesson.steps)
		If (Bool($step.interactive))
			$skipped+=1
			LOG EVENT(Into system standard outputs; "skip "+$step.method+"\n"; Information message)
		Else 
			$message:=""
			Try
				EXECUTE METHOD($step.method; $message; $area)
			Catch
				$failures.push({method: $step.method; errors: Last errors})
			End try
			If ($area.ok)
				$area.save($folder.file($step.method+".4dw"))
			End if 
			If (Not($area.ok))
				$failures.push({method: $step.method; errors: $area.errors.copy()})
			End if 
			LOG EVENT(Into system standard outputs; ($area.ok ? "ok   " : "FAIL ")+$step.method+": "+$message+"\n"; Information message)
			$area.clearErrors()
			$count+=1
		End if 
	End for each 
End for each 
$area.close()
For each ($entry; Compile project({targets: []}).errors)
	$failures.push({method: String($entry.code.path)+":"+String($entry.lineInFile); message: $entry.message; warning: Not($entry.isError)})
End for each 
For each ($message; ["flow.4dw"; "flow.png"; "flow.svg"; "flow.pdf"; "printed.pdf"; "merge.pdf"])
	If (Not(tutorial_output().file($message).exists))
		$failures.push({method: "Output"; message: $message+" was not written"})
	End if 
End for each 
LOG EVENT(Into system standard outputs; ($failures.length=0 ? "PASS: " : "FAIL: "+JSON Stringify($failures; *)+"\n")+String($count)+" steps run, "+String($skipped)+" skipped\n"; Information message)
