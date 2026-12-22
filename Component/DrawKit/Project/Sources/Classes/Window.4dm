// A drawing in its own window. It replaces Open external window(…; "_4D Draw"), which 4D 21 no
// longer has. The window belongs to the process that opens it and stays until close() or its
// close box; the process must keep running (a form on screen, or a worker).
//   $window:=cs.Draw.Window.new({title: "Plan"; left: 80; top: 80; width: 900; height: 600})
//   $window.area.rectangle(1; 1; 6; 4; 0)
property window : Integer
property area : cs.Area
property _ref : Integer

	// $options: {title; left; top; width; height; type}, all optional. type is a 4D window type.
Class constructor($options : Object)
	var $o : Object
	var $w; $h; $l; $t : Integer
	$o:=$options=Null ? {} : $options
	$w:=Num($o.width)=0 ? 900 : Num($o.width)
	$h:=Num($o.height)=0 ? 640 : Num($o.height)
	$l:=$o.left=Null ? 80 : Num($o.left)
	$t:=$o.top=Null ? 80 : Num($o.top)
	This.window:=Open form window("draw_window"; $o.type=Null ? Plain form window : Num($o.type); $l; $t)
	SET WINDOW TITLE(String($o.title); This.window)
	SET WINDOW RECT($l; $t; $l+$w; $t+$h; This.window)
	DIALOG("draw_window"; This; *)
	This.area:=cs.Area.new(Num(This._ref))
	
Function close()
	CALL FORM(This.window; Formula(CANCEL))
