//%attributes = {"invisible":true}
// Every sample of the manual runs. The manual shows the lines between manual:begin and manual:end.
var $name : Text
For each ($name; ["manual_bind"; "manual_worker"; "manual_options"; "manual_events"])
	EXECUTE METHOD($name)
End for each 
