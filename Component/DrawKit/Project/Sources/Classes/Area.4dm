// A drawing: an area on a form (pass its variable) or an offscreen area (pass nothing). A failed
// call adds {code; message; command} to .errors and returns as usual, so a sequence of calls can
// be checked once at the end. Lengths are in the area's base unit.
//   $area:=cs.Draw.Area.new()
//   $area.rectangle(1; 1; 6; 4; 0).fill("#EEF4FB").name("Kitchen")
//   $area.save(File("/RESOURCES/plan.svg"))
//   $area.close()
property ref : Integer
property offscreen : Boolean
property errors : Collection

Class constructor($ref : Integer)
	This.errors:=[]
	If ($ref#0)
		This.ref:=$ref
		This.offscreen:=False
	Else 
		This.ref:=DR New offscreen area
		This.offscreen:=True
		This._check("DR New offscreen area")
	End if 
	
	// Deletes an offscreen area. An area on a form belongs to its form. Later calls add error 1.
Function close()
	If (This.offscreen)
		DR DELETE OFFSCREEN AREA(This.ref)
		This._check("DR DELETE OFFSCREEN AREA")
	End if 
	
Function get ok() : Boolean
	return This.errors.length=0
	
Function clearErrors() : cs.Area
	This.errors:=[]
	return This
	
	// MARK: - Documents
	
	// Empties the drawing: no objects, and the settings of a new one.
Function clear() : cs.Area
	DR NEW DRAWING(This.ref)
	This._check("DR NEW DRAWING")
	return This
	
	// Opens a drawing (.4dw), or a PNG or SVG picture, in place of the area's.
Function open($file : 4D.File) : cs.Area
	DR OPEN DOCUMENT(This.ref; $file.platformPath; 0)
	This._check("DR OPEN DOCUMENT")
	return This
	
	// Saves in the format of the file's extension: .4dw, .png, .svg, .pdf or .jpg. $options, for
	// exports: {scale; quality; background; embed; textAsPaths; scope}.
Function save($file : 4D.File; $options : Object) : cs.Area
	var $format : Text
	var $blob : 4D.Blob
	$format:=Lowercase(Substring($file.extension; 2))
	$format:=$format="jpg" ? "jpeg" : $format
	If ($options=Null) | ($format="4dw")
		DR SAVE DOCUMENT(This.ref; $file.platformPath; Uppercase($format); 0)
		This._check("DR SAVE DOCUMENT")
	Else 
		$blob:=This.toBlob($format; $options)
		If ($blob#Null)
			$file.setContent($blob)
		End if 
	End if 
	return This
	
	// "png", "svg", "pdf", "jpeg" or "4dw". Null on error.
Function toBlob($format : Text; $options : Object) : 4D.Blob
	var $blob : Blob
	var $scope : Integer
	var $o : Object
	$o:=$options=Null ? {} : OB Copy($options)
	$scope:=-1
	If ($o.scope#Null)
		$scope:=$o.scope
		OB REMOVE($o; "scope")
	End if 
	$blob:=DR Export to blob(This.ref; $scope; $format; $o)
	return This._check("DR Export to blob") ? 4D.Blob.new($blob) : Null
	
	// Omitted: the whole page. -1 all objects, 0 the selected ones, or an object's ID.
Function toPicture($scope : Integer) : Picture
	var $picture : Picture
	$picture:=DR Area to picture(This.ref; Count parameters=0 ? -2 : $scope)
	This._check("DR Area to picture")
	return $picture
	
Function get document() : Object
	var $document : Object
	$document:=DR Get document(This.ref)
	return This._check("DR Get document") ? $document : Null
	
Function set document($document : Object)
	DR SET DOCUMENT(This.ref; $document; 0)
	This._check("DR SET DOCUMENT")
	
	// Any keys of DR SET AREA OPTIONS.
Function options($options : Object) : cs.Area
	DR SET AREA OPTIONS(This.ref; $options)
	This._check("DR SET AREA OPTIONS")
	return This
	
Function size($width : Real; $height : Real) : cs.Area
	DR SET DOCUMENT SIZE(This.ref; $width; $height)
	This._check("DR SET DOCUMENT SIZE")
	return This
	
	// $base, the unit of lengths: "in", "cm" or "pt". $scale, the unit drawn: also "ft", "yd", "mi",
	// "mm", "dm", "m", "dam", "km". $ratio: scale units for one base unit; 1 when omitted.
	//   $area.units("cm"; "m"; 1)  // 1 cm on paper is 1 m
Function units($base : Text; $scale : Text; $ratio : Real) : cs.Area
	var $b; $s; $baseU; $scaleU; $divisions : Integer
	var $baseV; $scaleV : Real
	var $names : Collection
	$names:=["in"; "ft"; "yd"; "mi"; "mm"; "cm"; "dm"; "m"; "dam"; "km"; "pt"]
	$b:=$names.indexOf($base)+1
	$s:=$scale="" ? $b : $names.indexOf($scale)+1
	If (Not([1; 6; 11].includes($b))) | ($s=0)
		This._fail(58; "Invalid unit: "+$base+" "+$scale; "units")
		return This
	End if 
	DR GET RULER(This.ref; $baseU; $scaleU; $baseV; $scaleV; $divisions)
	DR SET RULER(This.ref; $b; $s; 1; $ratio=0 ? 1 : $ratio; $divisions<1 ? 8 : $divisions)
	This._check("DR SET RULER")
	return This
	
	// The point that lengths are measured from, from the top left of the page's printable surface.
Function origin($x : Real; $y : Real) : cs.Area
	DR SET ORIGIN(This.ref; $x; $y; 0)
	This._check("DR SET ORIGIN")
	return This
	
	// MARK: - Drawing
	
Function rectangle($x : Real; $y : Real; $width : Real; $height : Real; $corner : Real) : cs.Shape
	var $id : Integer
	$id:=DR Draw rectangle(This.ref; $x; $y; $x+$width; $y+$height; 0; $corner)
	return This._shape($id; "DR Draw rectangle")
	
Function oval($x : Real; $y : Real; $width : Real; $height : Real) : cs.Shape
	var $id : Integer
	$id:=DR Draw oval(This.ref; $x; $y; $x+$width; $y+$height; 0)
	return This._shape($id; "DR Draw oval")
	
	// A wedge: degrees counter-clockwise from 3 o'clock.
Function arc($cx : Real; $cy : Real; $rx : Real; $ry : Real; $start : Integer; $length : Integer) : cs.Shape
	var $id : Integer
	$id:=DR Draw arc(This.ref; $start; $length; $rx; $ry; $cx; $cy)
	return This._shape($id; "DR Draw arc")
	
Function line($x1 : Real; $y1 : Real; $x2 : Real; $y2 : Real) : cs.Shape
	var $id : Integer
	$id:=DR Draw line(This.ref; $x1; $y1; $x2; $y2; 0)
	return This._shape($id; "DR Draw line")
	
	// $points: [{x; y}], or [{x; y; c1; c2}] where c1 and c2, also {x; y}, are the control points of
	// the curve that ends at the point.
Function polygon($points : Collection; $closed : Boolean) : cs.Shape
	var $p : Object
	var $all : Collection
	var $id : Integer
	$all:=$points.copy()
	If ($closed) && ($all.length>0)
		$p:=$all[$all.length-1]
		If ($p.x#$all[0].x) | ($p.y#$all[0].y)
			$all.push({x: $all[0].x; y: $all[0].y})
		End if 
	End if 
	DR START POLYGON(This.ref)
	If (Not(This._check("DR START POLYGON")))
		return cs.Shape.new(This; 0)
	End if 
	For each ($p; $all)
		If ($p.c1#Null) && ($p.c2#Null)
			DR POLYGON CURVE(This.ref; $p.c1.x; $p.c1.y; $p.c2.x; $p.c2.y; $p.x; $p.y; 0)
			This._check("DR POLYGON CURVE")
		Else 
			DR POLYGON LINE(This.ref; $p.x; $p.y; 0)
			This._check("DR POLYGON LINE")
		End if 
	End for each 
	$id:=DR End polygon(This.ref)
	return This._shape($id; "DR End polygon")
	
	// Without a height the frame follows the text; without a width it is as wide as the text.
Function text($text : Text; $x : Real; $y : Real; $width : Real; $height : Real) : cs.Shape
	var $id : Integer
	$id:=DR Draw text(This.ref; $x; $y; $x+$width; $y+$height; $text; $height=0 ? 0 : 1; 0)
	return This._shape($id; "DR Draw text")
	
	// The picture at its own size, with its top left at the point.
Function picture($picture : Picture; $x : Real; $y : Real) : cs.Shape
	var $h; $v : Real
	var $id : Integer
	DR GET ORIGIN(This.ref; $h; $v)
	DR SET ORIGIN(This.ref; $x; $y; 1)
	DR PLACE PICTURE(This.ref; $picture; 2)
	If (This._check("DR PLACE PICTURE"))
		$id:=DR Get ID(This.ref; -1; DR Count(This.ref; -1))
	End if 
	DR SET ORIGIN(This.ref; $h; $v; 0)
	return cs.Shape.new(This; $id)
	
	// MARK: - Objects
	
	// Null if it does not exist.
Function shape($id : Integer) : cs.Shape
	var $shape : cs.Shape
	$shape:=cs.Shape.new(This; $id)
	return $shape.exists ? $shape : Null
	
	// The objects with a name, back to front.
Function named($name : Text) : cs.Selection
	var $id : Integer
	var $ids : Collection
	$ids:=[]
	For each ($id; This._ids(-1))
		If (DR Get name(This.ref; $id)=$name)
			$ids.push($id)
		End if 
	End for each 
	return cs.Selection.new(This; $ids)
	
Function all() : cs.Selection
	return cs.Selection.new(This; This._ids(-1))
	
Function selected() : cs.Selection
	return cs.Selection.new(This; This._ids(0))
	
	// Runs $formula with this area as $1 and draws the area once, when it ends in any way.
Function batch($formula : 4D.Function) : cs.Area
	var $mode : Integer
	$mode:=DR Get update mode(This.ref)
	If (This._check("DR Get update mode"))
		DR SET UPDATE MODE(This.ref; 0)
		Try
			$formula.call(This; This)
		Catch
			This._fail(Last errors[0].errCode; Last errors[0].message; "batch")
		End try
		DR SET UPDATE MODE(This.ref; $mode)
		This._check("DR SET UPDATE MODE")
	End if 
	return This
	
	// {dialog; cancellable; layer: "all" | "foreground" | "background"}. Cooperative processes only.
Function print($options : Object) : cs.Area
	var $dialog; $message : Integer
	$dialog:=($options#Null) && Bool($options.dialog) ? 1 : 0
	$message:=($options#Null) && Bool($options.cancellable) ? 1 : 0
	Case of 
		: ($options#Null) && ($options.layer="foreground")
			DR PRINT FOREGROUND(This.ref; $message; $dialog)
			This._check("DR PRINT FOREGROUND")
		: ($options#Null) && ($options.layer="background")
			DR PRINT BACKGROUND(This.ref; $message; $dialog)
			This._check("DR PRINT BACKGROUND")
		Else 
			DR PRINT(This.ref; $message; $dialog)
			This._check("DR PRINT")
	End case 
	return This
	
	// MARK: - Private
	
	// Records the last DR command's error. True when there was none.
Function _check($command : Text) : Boolean
	var $code : Integer
	var $message : Text
	$code:=DR Error($message)
	If ($code#0)
		This._fail($code; $message; $command)
	End if 
	return $code=0
	
Function _fail($code : Integer; $message : Text; $command : Text)
	This.errors.push({code: $code; message: $message; command: $command})
	
Function _shape($id : Integer; $command : Text) : cs.Shape
	This._check($command)
	return cs.Shape.new(This; $id)
	
Function _ids($scope : Integer) : Collection
	var $ids : Collection
	ARRAY LONGINT($array; 0)
	$ids:=[]
	If (DR Count(This.ref; $scope)>0)
		DR ATTRIBUTE TO ARRAY(This.ref; $scope; 0; $array)
	End if 
	If (This._check("DR ATTRIBUTE TO ARRAY"))
		ARRAY TO COLLECTION($ids; $array)
	End if 
	return $ids
	
Function _selectedIDs() : Collection
	return This._ids(0)
	
Function _select($ids : Collection)
	var $id : Integer
	DR SELECT(This.ref; -1; 0)
	For each ($id; $ids)
		DR SELECT(This.ref; $id; 1)
	End for each 
	
	// Runs a menu command on objects and gives the user's selection back.
Function _withSelection($ids : Collection; $command : Integer)
	var $selected : Collection
	$selected:=This._selectedIDs()
	This._select($ids)
	DR DO COMMAND(This.ref; $command)
	This._check("DR DO COMMAND")
	This._select($selected)
