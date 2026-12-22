//%attributes = {"invisible":true}
#DECLARE($area : Integer; $code : Integer; $text : Text)
var errorCalls : Collection
errorCalls.push(New object("area"; $area; "code"; $code; "text"; $text))
DR SELECT(8888; 1; 1)  // fails too, and must not call this method again
