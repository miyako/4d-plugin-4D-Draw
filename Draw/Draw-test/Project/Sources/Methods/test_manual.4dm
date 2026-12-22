//%attributes = {"invisible":true}
// Every sample of the manual runs. The manual shows the lines between manual:begin and manual:end.
var $name : Text
For each ($name; ["manual_bind"; "manual_worker"; "manual_options"; "manual_events"])
	If (($name#"manual_bind") || (Data file#""))  // it saves a record: not with --dataless
		EXECUTE METHOD($name)
	End if 
End for each 
