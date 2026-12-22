// Connectors: where a line meets an object, and the way between two of them. Pure functions.
#pragma once
#include "Object.h"

namespace dr {

// Sets the ends and the route of a connector. An end without an object, or whose object is null,
// stays where it is.
void route(Segment&, const Object* from, const Object* to);

std::vector<Point> portPoints(const Object&);             // top, right, bottom, left

// Where p lies in an object's own frame, 0 to 1: the same value before and after means that p moved
// with the object.
Point placeIn(const Object&, Point p);

}  // namespace dr
