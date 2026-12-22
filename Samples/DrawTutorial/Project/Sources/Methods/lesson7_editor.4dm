//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
lesson5_flow($area)
DR SET ENTERABLE($area.ref; 1; 0)
DR DISPLAY OPTIONS($area.ref; 1+8+16+32+64+2048; 1)  // rulers, coordinates, menus, tools, scroll bars, zoom
DR SELECT($area.ref; -1; 0)
DR SELECT($area.ref; $area.named("Step").at(1).id; 1)
return "Drag, resize and rotate. The bar at the bottom follows."
