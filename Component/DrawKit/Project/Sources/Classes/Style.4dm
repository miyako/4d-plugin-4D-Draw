// Colors, fonts and styles as the plugin's codes.
//   cs.Draw.Style.me.color("#1F6FB4")

shared singleton Class constructor()
	
	// A color from "#RRGGBB" (or "RRGGBB"), {red; green; blue} (0-255), {index} (1-256, the 4D
	// palette) or a Longint color. -1 for anything else, without an error.
Function color($value : Variant) : Integer
	var $text : Text
	var $i; $digit; $n : Integer
	Case of 
		: (Value type($value)=Is longint) | (Value type($value)=Is real)
			return ($value>=0) && ($value<=0x00FFFFFF) ? $value : -1
		: (Value type($value)=Is text)
			$text:=($value="#@") ? Substring($value; 2) : $value
			If (Length($text)#6)
				return -1
			End if 
			For ($i; 1; 6)
				$digit:=Position(Uppercase($text[[$i]]); "0123456789ABCDEF")
				If ($digit=0)
					return -1
				End if 
				$n:=($n*16)+$digit-1
			End for 
			return $n
		: (Value type($value)=Is object) && ($value#Null)
			If ($value.index#Null)
				$n:=Num($value.index)
				return ($n>=1) && ($n<=256) ? DR Index to color($n) : -1
			End if 
			If ($value.red#Null) && ($value.green#Null) && ($value.blue#Null)
				If (This._byte($value.red) && This._byte($value.green) && This._byte($value.blue))
					return ($value.red << 16)+($value.green << 8)+$value.blue
				End if 
			End if 
	End case 
	return -1
	
	// {red; green; blue; hex} of a color.
Function rgb($color : Integer) : Object
	var $rgb : Object
	If ($color<0) | ($color>0x00FFFFFF)
		return Null
	End if 
	$rgb:={red: ($color >> 16) & 255; green: ($color >> 8) & 255; blue: $color & 255}
	$rgb.hex:="#"+Substring(String($color+0x01000000; "&x"); Length(String($color+0x01000000; "&x"))-5)
	return $rgb
	
	// The session's number for an installed font family, or -1.
Function font($name : Text) : Integer
	return DR Font number($name)
	
	// A style sum from a number, a name or a collection of names: "bold", "italic", "underline",
	// "outline", "shadow", "plain".
Function textStyle($value : Variant) : Integer
	var $sum : Integer
	var $name : Variant
	Case of 
		: (Value type($value)=Is longint) | (Value type($value)=Is real)
			return $value
		: (Value type($value)=Is text)
			Case of 
				: ($value="bold")
					return 1
				: ($value="italic")
					return 2
				: ($value="underline")
					return 4
				: ($value="outline")
					return 8
				: ($value="shadow")
					return 16
			End case 
		: (Value type($value)=Is collection)
			For each ($name; $value)
				$sum:=$sum | This.textStyle($name)
			End for each 
	End case 
	return $sum
	
Function _byte($value : Variant) : Boolean
	return ((Value type($value)=Is longint) | (Value type($value)=Is real)) && ($value>=0) && ($value<=255)
