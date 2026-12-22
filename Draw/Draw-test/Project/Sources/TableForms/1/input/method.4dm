var $id : Integer
Case of 
	: (Form event code=On Load)
		record.step:=0
		SET TIMER(20)
	: (Form event code=On Timer)
		record.step+=1
		Case of 
			: (record.step=1)
				record.counts.push(DR Count(plan; -1))
				If (record.adding)
					[Drawings]name:="Plan"
					$id:=DR Draw rectangle(plan; 0.28; 0.28; 2.78; 1.67; 0; 0)
					If (record.counts.length=2)
						$id:=DR Draw oval(plan; 3.06; 0.28; 4.17; 1.67)
					End if 
				End if 
			: (record.step=2)
				gui_shot("gui_record_"+String(record.counts.length))
				ACCEPT
		End case 
End case 
