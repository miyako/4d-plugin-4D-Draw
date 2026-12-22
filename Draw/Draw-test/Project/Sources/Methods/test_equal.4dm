//%attributes = {"invisible":true,"preemptive":"capable"}
#DECLARE($want : Variant; $got : Variant; $tolerance : Real) : Boolean
var $i : Integer
Case of 
	: (Value type($want)=Is collection)
		If ($want.length#$got.length)
			return False
		End if 
		For ($i; 0; $want.length-1)
			If (Not(test_equal($want[$i]; $got[$i]; $tolerance)))
				return False
			End if 
		End for 
		return True
	: (Value type($want)=Is real) | (Value type($want)=Is longint)
		return Abs($want-$got)<=$tolerance
	Else 
		return $want=$got
End case 
