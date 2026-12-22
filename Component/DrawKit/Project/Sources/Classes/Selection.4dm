// An ordered set of objects. The functions of cs.Draw.Shape apply to each member.
//   $area.named("Wall").stroke("#404040"; 2)
property area : cs.Area
property ids : Collection

Class constructor($area : cs.Area; $ids : Collection)
	This.area:=$area
	This.ids:=$ids
	
Function get length() : Integer
	return This.ids.length
	
	// The member at an index from 0, or Null.
Function at($index : Integer) : cs.Shape
	return ($index>=0) && ($index<This.ids.length) ? cs.Shape.new(This.area; This.ids[$index]) : Null
	
	// Calls $formula for each member, with the Shape as $1.
Function each($formula : 4D.Function) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		$formula.call(This; cs.Shape.new(This.area; $id))
	End for each 
	return This
	
	// The union of the members' bounds, or Null.
Function get bounds() : Object
	var $id : Integer
	var $b; $all : Object
	For each ($id; This.ids)
		$b:=cs.Shape.new(This.area; $id).bounds
		If ($b#Null)
			$all:=$all=Null ? $b : {left: Choose($b.left<$all.left; $b.left; $all.left); top: Choose($b.top<$all.top; $b.top; $all.top); \
				right: Choose($b.right>$all.right; $b.right; $all.right); bottom: Choose($b.bottom>$all.bottom; $b.bottom; $all.bottom)}
		End if 
	End for each 
	return $all
	
	// The common type, or "" when they differ.
Function get type() : Text
	var $id : Integer
	var $type; $one : Text
	For each ($id; This.ids)
		$one:=cs.Shape.new(This.area; $id).type
		If ($type#"") & ($one#$type)
			return ""
		End if 
		$type:=$one
	End for each 
	return $type
	
Function get data() : Collection
	var $id : Integer
	var $data : Collection
	$data:=[]
	For each ($id; This.ids)
		$data.push(cs.Shape.new(This.area; $id).data)
	End for each 
	return $data
	
	// True when the set has members and all of them exist.
Function get exists() : Boolean
	var $id : Integer
	For each ($id; This.ids)
		If (Not(cs.Shape.new(This.area; $id).exists))
			return False
		End if 
	End for each 
	return This.ids.length>0
	
	// The members with a value of an attribute: "name", "refnum", "type", or any property of
	// DR Get object, with a path such as "fill.pattern".
Function where($attribute : Text; $value : Variant) : cs.Selection
	var $id : Integer
	var $ids : Collection
	var $one : Collection
	$ids:=[]
	For each ($id; This.ids)
		$one:=[cs.Shape.new(This.area; $id).data]
		If ($one.query($attribute+" = :1"; $value).length=1)
			$ids.push($id)
		End if 
	End for each 
	return cs.Selection.new(This.area; $ids)
	
	// Makes one group and returns it.
Function group() : cs.Shape
	var $selected : Collection
	var $id : Integer
	$selected:=This.area._selectedIDs()
	This.area._select(This.ids)
	DR GROUP(This.area.ref; 0)
	If (This.area._check("DR GROUP"))
		$id:=DR Get ID(This.area.ref; 0; 1)
	End if 
	This.area._select($selected)
	return $id=0 ? Null : cs.Shape.new(This.area; $id)
	
	// "left", "center", "right" and "top", "middle", "bottom"; "" leaves that direction.
Function align($horizontal : Text; $vertical : Text) : cs.Selection
	var $h; $v : Integer
	var $selected : Collection
	$h:=[""; "left"; "center"; "right"].indexOf($horizontal)
	$v:=[""; "top"; "middle"; "bottom"].indexOf($vertical)
	If ($h<0) | ($v<0)
		This.area._fail(9; "Invalid value: "+$horizontal+" "+$vertical; "align")
		return This
	End if 
	$selected:=This.area._selectedIDs()
	This.area._select(This.ids)
	DR ALIGN(This.area.ref; 0; $h; $v)
	This.area._check("DR ALIGN")
	This.area._select($selected)
	return This
	
Function toFront() : cs.Selection
	This.area._withSelection(This.ids; 5001)
	return This
	
Function toBack() : cs.Selection
	This.area._withSelection(This.ids; 5002)
	return This
	
Function fill($color : Variant; $pattern : Integer) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).fill($color; $pattern)
	End for each 
	return This
	
Function stroke($color : Variant; $width : Real; $pattern : Integer) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).stroke($color; $width; $pattern)
	End for each 
	return This
	
Function font($name : Text; $size : Integer; $style : Variant; $color : Variant) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).font($name; $size; $style; $color)
	End for each 
	return This
	
Function style($style : Variant; $palette : Text; $color : Integer) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).style($style; $palette; $color)
	End for each 
	return This
	
Function opacity($fill : Variant; $line : Variant) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).opacity($fill; $line)
	End for each 
	return This
	
Function link($source : Text; $key : Variant) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).link($source; $key)
	End for each 
	return This
	
Function rules($rules : Collection) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).rules($rules)
	End for each 
	return This
	
Function set($properties : Object) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).set($properties)
	End for each 
	return This
	
Function justify($value : Text) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).justify($value)
	End for each 
	return This
	
Function endmarks($at : Text; $kind : Text) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).endmarks($at; $kind)
	End for each 
	return This
	
Function name($name : Text) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).name($name)
	End for each 
	return This
	
Function refnum($value : Integer) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).refnum($value)
	End for each 
	return This
	
Function moveTo($x : Real; $y : Real) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).moveTo($x; $y)
	End for each 
	return This
	
Function moveBy($dx : Real; $dy : Real) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).moveBy($dx; $dy)
	End for each 
	return This
	
Function resize($width : Real; $height : Real; $anchor : Text) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).resize($width; $height; $anchor)
	End for each 
	return This
	
Function rotate($degrees : Integer; $relative : Boolean) : cs.Selection
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).rotate($degrees; $relative)
	End for each 
	return This
	
Function lock($attributes : Collection; $locked : Boolean) : cs.Selection
	var $id : Integer
	$locked:=(Count parameters<2) || $locked
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).lock($attributes; $locked)
	End for each 
	return This
	
Function hide($hidden : Boolean) : cs.Selection
	var $id : Integer
	$hidden:=(Count parameters=0) || $hidden
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).hide($hidden)
	End for each 
	return This
	
Function delete()
	var $id : Integer
	For each ($id; This.ids)
		cs.Shape.new(This.area; $id).delete()
	End for each 
	This.ids:=[]
