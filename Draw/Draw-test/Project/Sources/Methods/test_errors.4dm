//%attributes = {"invisible":true}
// L3: every command that takes an area reports error 1 for one that does not exist.
var $command : Object
var $r : Object
var $args : Collection
var $p : Object
var $n : Integer
For each ($command; JSON Parse(test_folder.parent.file("contracts/commands.json").getText()).commands)
	If ($command.errors.indexOf("1")>=0)
		$args:=New collection
		For each ($p; $command.params)
			Case of 
				: ($p.name="area@") | ($p.name="@Area")
					$args.push(9999)
				: ($p.token="&T")
					$args.push("x")
				: ($p.token="&J")
					$args.push(New object)
				: ($p.token="&Y")
					$args.push(New collection)
				: ($p.token="&P")
					$args.push(Null)
				Else 
					$args.push(1)
			End case 
		End for each 
		$r:=dr_call($command.name; $args)
		check($r.error=1; $command.name+" gave "+String($r.error))
		$n+=1
	End if 
End for each 
check($n>100; "commands with an area: "+String($n))

// L19: the error method runs once per failure, with the area, the code and the text.
var errorCalls : Collection
errorCalls:=New collection
DR ON ERROR("test_on_error")
DR SELECT(9999; 1; 1)
check(errorCalls.length=1; "one call")
check((errorCalls[0].code=1) & (errorCalls[0].text#""); JSON Stringify(errorCalls))
DR ON ERROR("")
DR SELECT(9999; 1; 1)
check(errorCalls.length=1; "removed")
