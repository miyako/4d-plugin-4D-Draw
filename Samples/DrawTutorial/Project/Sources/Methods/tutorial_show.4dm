//%attributes = {}
// Shows the form's selected lesson: one button per step, then runs its first step.
#DECLARE($form : Object)
var $i : Integer
var $step : Object
If ($form.lesson=Null) || ($form.area=Null)
	return 
End if 
For ($i; 1; 9)
	$step:=($i<=$form.lesson.steps.length) ? $form.lesson.steps[$i-1] : Null
	OBJECT SET VISIBLE(*; "step"+String($i); $step#Null)
	If ($step#Null)
		OBJECT SET TITLE(*; "step"+String($i); $step.label)
	End if 
End for 
// As a form area starts: menus and tools shown, enterable (lesson 7 changes them).
$form.area.options({language: "auto"})
DR DISPLAY OPTIONS($form.area.ref; -1; 0)
DR DISPLAY OPTIONS($form.area.ref; 0x0FF0; 1)
DR SET ENTERABLE($form.area.ref; 1; 1)
// Interactive steps open a window or a panel: run the first step that does not.
$i:=$form.lesson.steps.findIndex(Formula(Not(Bool($1.value.interactive))))
tutorial_run($form; $i+1)
