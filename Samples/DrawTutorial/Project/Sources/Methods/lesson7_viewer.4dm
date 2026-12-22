//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
lesson5_flow($area)
DR DISPLAY OPTIONS($area.ref; 1+8+16+32; 0)
DR SET ENTERABLE($area.ref; 0; 0)
return "No menus or tools, and nothing can be changed. Your code still can."
