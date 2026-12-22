//%attributes = {"invisible":true}
// Replays drawctl's conformance requests through the plugin.
var $lines : Collection
var $line : Text
var $q; $r; $x : Object
var $key; $kind : Text
var $areas : Object
var $passed : Integer
var $tolerance : Real
$areas:=New object
For each ($line; Split string(test_folder.file("tests/conformance/conformance-core.jsonl").getText(); "\n"; sk ignore empty strings))
	$q:=JSON Parse($line)
	If ($q.cmd#Null)
		$x:=$q.expect
		// Area numbers of the file stand for those 4D gives.
		If ($q.args.length>0)
			If ($areas[String($q.args[0])]#Null)
				$q.args[0]:=$areas[String($q.args[0])]
			End if 
		End if 
		$r:=dr_call($q.cmd; $q.args)
		check($r.error=$x.error; $line+" gave "+JSON Stringify($r))
		$tolerance:=$x.tolerance=Null ? 0.000001 : $x.tolerance
		If ($q.cmd="DR New offscreen area")
			$areas[String($x.result)]:=$r.result
		Else 
			If ($x.result#Null)
				check(test_equal($x.result; $r.result; $tolerance); $line+" gave "+JSON Stringify($r))
			End if 
		End if 
		If ($x.out#Null)
			For each ($key; $x.out)
				check(test_equal($x.out[$key]; $r.out[$key]; $tolerance); $line+" gave "+JSON Stringify($r))
			End for each 
		End if 
		$passed+=1
	End if 
End for each 
check($passed=72; "72 requests")
