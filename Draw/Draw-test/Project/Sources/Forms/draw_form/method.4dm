var $l; $t; $r; $b : Real
var $s : Text
var $key; $id : Integer
var $p : Picture
Case of 
	: (Form event code=On Load)
		SET TIMER(12)
	: (Form event code=On Timer)
		Form.step+=1
		Case of 
			: (Form.mode#Null)
				EXECUTE METHOD("gui_mode_"+Form.mode)
			: (Form.step=1)
				Form.areas:=[drawArea; second]
				DR SET RULER(drawArea; 1; 1; 1; 1; 8)
				DR SET RULER(second; 1; 1; 1; 1; 8)
				// Large enough to be under any click
				Form.box:=DR Draw rectangle(drawArea; 0.1; 0.1; 7.4; 9.9; 0; 0)
				DR SET FILL ATTRIBUTES(drawArea; Form.box; 3; DR RGB to color(52000; 58000; 65000))
				Form.oval:=DR Draw oval(second; 0.1; 0.1; 7; 5)
				DR SELECT(drawArea; -1; 0)
				DR SELECT(second; -1; 0)
				Form.error1:=DR Error($s)
			: (Form.step=3)
				gui_shot("gui_form_1")
				gui_click("drawArea"; 0.5; 0.5)
			: (Form.step=5)
				Form.selected:=[DR Count(drawArea; 0); DR Count(second; 0)]
				gui_click("second"; 0.6; 0.6)
			: (Form.step=7)
				Form.selectedSecond:=[DR Count(drawArea; 0); DR Count(second; 0)]
				gui_shot("gui_form_2")
				POST KEY(Backspace; 0; Current process)
			: (Form.step=9)
				Form.countSecond:=[DR Count(drawArea; -1); DR Count(second; -1)]
				DR DO COMMAND(second; 2001)
				Form.undone:=DR Count(second; -1)
				Form.text:=DR Draw text(drawArea; 0.3; 0.3; 7; 9; "Hello"; 0; 0)
				DR SET TEXT ATTRIBUTES(drawArea; Form.text; -1; 36; -1; -1; -1)
			: (Form.step=11)
				DR DO COMMAND(drawArea; 2)  // the text tool
				gui_click("drawArea"; 0.3; 0.19)
			: (Form.step=14)
				If (Not(Bool(Form.ime)))
					For each ($key; [Character code(" "); Character code("世"); Character code("界"); Character code("!")])
						POST KEY($key; 0; Current process)
					End for each 
				End if 
			: (Form.step=17)
				gui_shot("gui_form_3")
				POST KEY(Escape; 0; Current process)
			: (Form.step=22)
				Form.content:=DR Get text(drawArea; Form.text)
				DR DO COMMAND(drawArea; 2001)
				Form.contentUndone:=DR Get text(drawArea; Form.text)
				DR SELECT(drawArea; -1; 0)
				DR SELECT(drawArea; Form.box; 1)
				DR DO COMMAND(drawArea; 3005)
				Form.noText:=DR Error($s)
				DR SELECT(drawArea; -1; 0)
				DR SELECT(drawArea; Form.text; 1)
				DR DO COMMAND(drawArea; 3005)  // Specifications…: a panel
				Form.panelError:=DR Error($s)
			: (Form.step=24)
				gui_shot("gui_form_4")
				$p:=DR Area to picture(drawArea; -1)
				DR SET AREA OPTIONS(drawArea; New object("pictureFormat"; "svg"))
				$p:=DR Area to picture(drawArea; -1)
				PICTURE PROPERTIES($p; $key; $id)
				Form.svg:=[$key; $id]
				CANCEL
		End case 
End case 
