//%attributes = {}
#DECLARE($area : cs.Draw.Area) : Text
lesson5_flow($area)
DR SELECT($area.ref; -1; 0)
DR SELECT($area.ref; $area.named("Step").at(0).id; 1)
DR DO COMMAND($area.ref; 4018)  // Object > Attributes
return "Every menu item has a code. OK is one undo step, Cancel changes nothing."
