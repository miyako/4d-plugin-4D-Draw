Class extends Entity

// Calculations for live drawings belong here: rules only compare.
Function get free() : Integer
	return This.seats-This.taken
	
Function get used() : Real
	return This.seats=0 ? 0 : This.taken/This.seats
