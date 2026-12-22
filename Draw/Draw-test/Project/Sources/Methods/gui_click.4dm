//%attributes = {"invisible":true}
// Clicks an object of a drawing, at a place inside it (0 to 1 both ways).
#DECLARE($name : Text; $x : Real; $y : Real)
var $l; $t; $r; $b : Integer
OBJECT GET COORDINATES(*; $name; $l; $t; $r; $b)
POST CLICK($l+Int(($r-$l)*$x); $t+Int(($b-$t)*$y); Current process)
