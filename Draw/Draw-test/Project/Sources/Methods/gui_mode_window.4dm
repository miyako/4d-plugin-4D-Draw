//%attributes = {"invisible":true}
var $w : cs.Draw.Window
var $l; $t; $r; $b : Integer
Case of 
	: (Form.step=1)
		$w:=cs.Draw.Window.new({title: "Plan"; left: 300; top: 200; width: 800; height: 500})
		Form.drawing:=$w
		Form.ref:=$w.area.ref
		$w.area.units("in").rectangle(0.1; 0.1; 7.3; 9.7; 0).fill("#CDE3FF")
		Form.errors:=$w.area.errors
	: (Form.step=4)
		Form.title:=Get window title(Form.drawing.window)
		GET WINDOW RECT($l; $t; $r; $b; Form.drawing.window)
		Form.rect:=[$l; $t; $r; $b]
		POST CLICK($l+400; $t+300; Current process; *)
	: (Form.step=7)
		Form.selected:=Form.drawing.area.selected().length
		CALL FORM(Form.drawing.window; "gui_shot"; "gui_window_1")
	: (Form.step=9)
		Form.drawing.close()
	: (Form.step=12)
		CANCEL
End case 
