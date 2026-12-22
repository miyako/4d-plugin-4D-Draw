// One object of a drawing. Each function that returns nothing else returns This, so calls chain.
//   $area.rectangle(1; 1; 6; 4; 0).fill("#EEF4FB").stroke("#1F6FB4"; 1).name("Kitchen")
property area : cs.Area
property id : Integer

Class constructor($area : cs.Area; $id : Integer)
	This.area:=$area
	This.id:=$id
	
	// "rectangle", "oval", "arc", "line", "polygon", "text", "picture", "bitmap" or "group".
Function get type() : Text
	var $names : Collection
	var $code : Integer
	$names:=[""; "text"; ""; "picture"; "bitmap"; "rectangle"; "polygon"; "oval"; "arc"; "line"; "group"]
	$code:=DR Get object type(This.area.ref; This.id)
	This.area._check("DR Get object type")
	return ($code>=1) && ($code<=10) ? $names[$code] : ""
	
	// {left; top; right; bottom} after rotation, without the line width. Null on error.
Function get bounds() : Object
	var $l; $t; $r; $b : Real
	DR GET BOUNDARY(This.area.ref; This.id; $l; $t; $r; $b)
	return This.area._check("DR GET BOUNDARY") ? {left: $l; top: $t; right: $r; bottom: $b} : Null
	
	// The object as DR Get object gives it.
Function get data() : Object
	var $data : Object
	$data:=DR Get object(This.area.ref; This.id)
	return This.area._check("DR Get object") ? $data : Null
	
Function get exists() : Boolean
	var $message : Text
	var $code : Integer
	If (This.id<=0)
		return False
	End if 
	$code:=DR Get object type(This.area.ref; This.id)
	return DR Error($message)=0
	
	// The fill, or a text's color. A color alone also makes a "none" or white fill solid (pattern 3).
Function fill($color : Variant; $pattern : Integer) : cs.Shape
	var $c; $nowPattern; $nowColor : Integer
	$c:=This._color($color)
	If ($c#-2)
		If ($pattern=0) && ($c>=0)
			DR GET FILL ATTRIBUTES(This.area.ref; This.id; $nowPattern; $nowColor)
			$pattern:=($nowPattern=1) | ($nowPattern=2) ? 3 : 0
		End if 
		DR SET FILL ATTRIBUTES(This.area.ref; This.id; $pattern=0 ? -1 : $pattern; $c)
		This.area._check("DR SET FILL ATTRIBUTES")
	End if 
	return This
	
	// The line: a color, a width in points, a pattern.
Function stroke($color : Variant; $width : Real; $pattern : Integer) : cs.Shape
	var $c; $nowPattern; $nowColor : Integer
	var $nowWidth : Real
	$c:=This._color($color)
	If ($c#-2)
		If ($pattern=0) && ($c>=0)
			DR GET LINE ATTRIBUTES(This.area.ref; This.id; $nowPattern; $nowColor; $nowWidth)
			$pattern:=($nowPattern=1) ? 3 : 0
		End if 
		DR SET LINE ATTRIBUTES(This.area.ref; This.id; $pattern=0 ? -1 : $pattern; $c; $width=0 ? -1 : $width)
		This.area._check("DR SET LINE ATTRIBUTES")
	End if 
	return This
	
	// $style: "bold", ["bold"; "italic"] or a style sum. "" and 0 change nothing.
Function font($name : Text; $size : Integer; $style : Variant; $color : Variant) : cs.Shape
	var $font; $c; $s : Integer
	$font:=-1
	If ($name#"")
		$font:=DR Font number($name)
		If (Not(This.area._check("DR Font number")))
			return This
		End if 
	End if 
	$s:=($style=Null) | (Value type($style)=Is undefined) ? -1 : cs.Style.me.textStyle($style)
	If ($font#-1) | ($size#0) | ($s#-1)
		DR SET TEXT ATTRIBUTES(This.area.ref; This.id; $font; $size=0 ? -1 : $size; $s; -1; -1; -1)
		This.area._check("DR SET TEXT ATTRIBUTES")
	End if 
	$c:=This._color($color)
	If ($c>=0)
		DR SET FILL ATTRIBUTES(This.area.ref; This.id; -1; $c)
		This.area._check("DR SET FILL ATTRIBUTES")
	End if 
	return This
	
	// A ready-made look: "classic", "flat", "card", "outline", "glass" or "blueprint". $palette:
	// "ocean", "forest", "sunset", "berry", "slate" or "pastel", and $color 1 to 8 in it; without one
	// the object keeps its color. Or your own style, an object with any of name, palette, color, corner,
	// fill, line, shadow, picture and font; what doesn't fit the object is left out. A style sets
	// attributes and is then forgotten.
Function style($style : Variant; $palette : Text; $color : Integer) : cs.Shape
	var $s : Object
	If (Value type($style)=Is object) && ($style#Null)
		If ($style.name#Null)
			This.style(String($style.name); String($style.palette); Num($style.color))
		End if 
		If (This.data#Null)
			This._custom(This.data; $style)
		End if 
		return This
	End if 
	$s:={name: String($style)}
	If ($palette#"")
		$s.palette:=$palette
		$s.color:=$color=0 ? 1 : $color
	End if 
	return This.set({style: $s})
	
	// 0, see-through, to 1. Leave one out, or pass Null, to keep it.
Function opacity($fill : Variant; $line : Variant) : cs.Shape
	If (Value type($fill)=Is real) | (Value type($fill)=Is longint)
		This.set({fill: {opacity: $fill}})
	End if 
	If (Value type($line)=Is real) | (Value type($line)=Is longint)
		This.set({line: {opacity: $line}})
	End if 
	return This
	
	// Shows a row of a data source in the object, by its rules: the row with this key, or with the
	// object's reference number as its key when $key is omitted. Members of a group use the row of the
	// group unless they have their own. "" removes the link and the rules.
	//   $shape.link("rooms"; $room.ID).rules([{set: "text"; value: "{name}"}])
Function link($source : Text; $key : Variant) : cs.Shape
	var $data : Object
	If ($source="")
		return This.set({data: Null})
	End if 
	$data:=This._data()
	$data.source:=$source
	If (Value type($key)=Is undefined) | (Value type($key)=Is null)
		OB REMOVE($data; "key")
	Else 
		$data.key:=$key
	End if 
	return This.set({data: $data})
	
	// How the row changes the look: a collection of rules as in DR SET OBJECT. For each attribute the
	// first rule that applies counts.
Function rules($rules : Collection) : cs.Shape
	var $data : Object
	$data:=This._data()
	$data.rules:=$rules=Null ? [] : $rules
	return This.set({data: $data})
	
	// Any properties of DR SET OBJECT: shadows, gradients, dashes, picture adjustments and more.
Function set($properties : Object) : cs.Shape
	DR SET OBJECT(This.area.ref; This.id; $properties)
	This.area._check("DR SET OBJECT")
	return This
	
	// "left", "center" or "right".
Function justify($value : Text) : cs.Shape
	var $code : Integer
	$code:=["left"; "center"; "right"].indexOf($value)
	If ($code<0)
		return This._invalid("justify"; $value)
	End if 
	DR SET TEXT ATTRIBUTES(This.area.ref; This.id; -1; -1; -1; $code; -1; -1)
	This.area._check("DR SET TEXT ATTRIBUTES")
	return This
	
	// $at: "none", "start", "end", "both". $kind: "arrow" or "bar"; "" leaves it.
Function endmarks($at : Text; $kind : Text) : cs.Shape
	var $end; $type : Integer
	$end:=["none"; "start"; "end"; "both"].indexOf($at)
	$type:=$kind="" ? -1 : ["arrow"; "bar"].indexOf($kind)+1
	If ($end<0) | ($type=0)
		return This._invalid("endmarks"; $at+" "+$kind)
	End if 
	DR SET ENDMARKS(This.area.ref; This.id; $type; $end)
	This.area._check("DR SET ENDMARKS")
	return This
	
Function name($name : Text) : cs.Shape
	DR SET NAME(This.area.ref; This.id; $name)
	This.area._check("DR SET NAME")
	return This
	
Function refnum($value : Integer) : cs.Shape
	DR SET REFNUM(This.area.ref; This.id; $value)
	This.area._check("DR SET REFNUM")
	return This
	
	// The top left of the bounds.
Function moveTo($x : Real; $y : Real) : cs.Shape
	DR MOVE(This.area.ref; This.id; $x; $y; 0)
	This.area._check("DR MOVE")
	return This
	
Function moveBy($dx : Real; $dy : Real) : cs.Shape
	DR MOVE(This.area.ref; This.id; $dx; $dy; 1)
	This.area._check("DR MOVE")
	return This
	
	// $anchor, the point that stays: "topLeft" (default), "top", "topRight", "left", "center",
	// "right", "bottomLeft", "bottom", "bottomRight".
Function resize($width : Real; $height : Real; $anchor : Text) : cs.Shape
	var $place : Integer
	$place:=["topLeft"; "top"; "topRight"; "left"; "center"; "right"; "bottomLeft"; "bottom"; "bottomRight"].indexOf($anchor="" ? "topLeft" : $anchor)
	If ($place<0)
		return This._invalid("resize"; $anchor)
	End if 
	DR SIZE(This.area.ref; This.id; ($place%3)+1; ($place\3)+1; $width; $height; 0)
	This.area._check("DR SIZE")
	return This
	
	// Counter-clockwise, about the object's center; to an angle, or by one with $relative.
Function rotate($degrees : Integer; $relative : Boolean) : cs.Shape
	DR ROTATE(This.area.ref; This.id; $degrees; $relative ? 1 : 0)
	This.area._check("DR ROTATE")
	return This
	
	// Attributes by the lock names: "deletion", "size", "location", "fillColor"…; ["all"] for all.
Function lock($attributes : Collection; $locked : Boolean) : cs.Shape
	var $names : Object
	var $name : Variant
	var $sum : Integer
	$names:={deletion: 0; ungroup: 1; name: 3; size: 5; location: 7; rotation: 11; fillPattern: 12; fillColor: 13; \
		linePattern: 14; lineColor: 15; lineWidth: 16; endmarks: 17; textFont: 19; textSize: 20; textStyle: 21; \
		textJustification: 22; textEditing: 23; cornerRounding: 24; shape: 25}
	For each ($name; $attributes)
		Case of 
			: ($name="all")
				$sum:=-1
			: ($sum=-1)
			: ($names[String($name)]=Null)
				return This._invalid("lock"; String($name))
			Else 
				$sum:=$sum | (1 << $names[$name])
		End case 
	End for each 
	If ($sum#0)
		DR LOCK(This.area.ref; This.id; $sum; (Count parameters<2) || $locked ? 1 : 0)
		This.area._check("DR LOCK")
	End if 
	return This
	
Function toFront() : cs.Shape
	This.area._withSelection([This.id]; 5001)
	return This
	
Function toBack() : cs.Shape
	This.area._withSelection([This.id]; 5002)
	return This
	
Function hide($hidden : Boolean) : cs.Shape
	DR HIDE(This.area.ref; This.id; (Count parameters=0) || $hidden ? 1 : 0)
	This.area._check("DR HIDE")
	return This
	
Function delete()
	DR DELETE(This.area.ref; This.id)
	This.area._check("DR DELETE")
	
Function _data() : Object
	var $object : Object
	$object:=This.data
	return ($object=Null) || ($object.data=Null) ? {} : $object.data
	
	// The parts of the user's own style that fit the object, or the members of a group.
Function _custom($object : Object; $style : Object)
	var $child; $more : Object
	var $name : Text
	If ($object.children#Null)
		For each ($child; $object.children)
			cs.Shape.new(This.area; $child.id)._custom($child; $style)
		End for each 
		return 
	End if 
	$more:={}
	If ($style.corner#Null) && ($object.type="rectangle")
		DR SET CORNER ROUNDING(This.area.ref; This.id; $style.corner)
		This.area._check("DR SET CORNER ROUNDING")
	End if 
	If ($style.fill#Null) && ($object.fill#Null)
		If ($style.fill.color#Null) | ($style.fill.pattern#Null)
			This.fill($style.fill.color; Num($style.fill.pattern))
		End if 
		$more.fill:=OB Copy($style.fill)
		OB REMOVE($more.fill; "color")
		OB REMOVE($more.fill; "pattern")
	End if 
	If ($style.line#Null) && ($object.line#Null)
		If ($style.line.color#Null) | ($style.line.width#Null) | ($style.line.pattern#Null)
			This.stroke($style.line.color; Num($style.line.width); Num($style.line.pattern))
		End if 
		$more.line:=OB Copy($style.line)
		For each ($name; ["color"; "width"; "pattern"])
			OB REMOVE($more.line; $name)
		End for each 
	End if 
	If ($style.picture#Null) && ($object.picture#Null)
		$more.picture:=$style.picture
	End if 
	If ($style.font#Null) && ($object.text#Null)
		This.font(String($style.font.name); Num($style.font.size); $style.font.style; $style.font.color)
	End if 
	If ($style.shadow#Null) && ($object.text=Null)
		$more.shadow:=$style.shadow
	End if 
	If (Not(OB Is empty($more)))
		This.set($more)
	End if 
	
	// -1 to leave the color, -2 (with an error) for something that is not a color.
Function _color($value : Variant) : Integer
	var $c : Integer
	If (Value type($value)=Is null) | (Value type($value)=Is undefined)
		return -1
	End if 
	$c:=cs.Style.me.color($value)
	If ($c<0)
		This.area._fail(67; "Invalid color."; "color")
		return -2
	End if 
	return $c
	
Function _invalid($function : Text; $value : Text) : cs.Shape
	This.area._fail(58; "Invalid value: "+$value; $function)
	return This
