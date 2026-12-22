//%attributes = {"invisible":true}
// manual:begin
#DECLARE($area : Integer; $event : Integer; $table : Integer; $field : Integer)
Case of 
	: ($event=1024)  // selection changed
		vName:=DR Count($area; 0)=1 ? DR Get name($area; 0) : ""
	: ($event=128) | ($event=256)  // moved or resized
		vChanged:=True
End case 
// manual:end
