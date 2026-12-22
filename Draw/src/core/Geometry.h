// Exact geometry of objects, and the edits that keep rotated objects in place.
#pragma once
#include "Scene.h"

namespace dr {

inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kArcControl = 0.5522847498307936;   // cubic for a quarter circle

Point apply(const Matrix&, Point);
Matrix multiply(const Matrix& outer, const Matrix& inner);  // apply inner first
Matrix invert(const Matrix&);
Matrix rotationAbout(Point center, double degrees);         // counter-clockwise on screen
double normalizeAngle(double degrees);                      // [0, 360)
Rect unite(const Rect&, const Rect&);
bool contains(const Rect& outer, const Rect& inner);
bool intersects(const Rect&, const Rect&);

using Path = std::vector<PathVerb>;
Path rectanglePath(const Rect&, double radius);
Path ovalPath(const Rect&);
Path wedgePath(const Rect&, double start, double length, bool curveOnly);
Path polygonPath(const Polygon&, bool closeOpen);
std::int32_t stopColor(const Fill&, const Stop&);          // a shade is mixed into the fill colour
struct GradientLine { Point from, to; };
GradientLine gradientLine(const Gradient&, const Rect& bounds);   // touches the corners
Path segmentPath(const Segment&);                           // with the route of a connector
Path outlinePath(const Object&);                                // unrotated, flips applied; groups: empty
Matrix placement(const Object&);                            // the object's own rotation
Rect pathBounds(const Path&, const Matrix&);
double pathArea(const Path&);                               // signed
double pathLength(const Path&);
bool insidePath(const Path&, Point);                        // even-odd
double distanceToPath(const Path&, Point);
std::vector<Point> flatten(const Path&, double tolerance);  // subpaths are separated by NaN

double cornerRadius(const Rect& frame, double wanted);      // clamped to half the short side
bool validVertices(const std::vector<Vertex>&, bool closed);
Rect vertexBounds(const std::vector<Vertex>&);

void translate(Object&, double dx, double dy);
void rotateBy(Object&, double degrees);                     // about its own centre
void rotateAround(Object&, Point center, double degrees);
void setFrame(Object&, const Rect& frame);                  // new unrotated frame; its fixed edges stay where they were drawn
void scaleAround(Object&, Point origin, double sx, double sy);   // upright scaling, for groups
void mirror(Object&, bool horizontal, double axis);         // about the vertical or horizontal line at axis
void setVertices(Object&, std::vector<Vertex>);             // the other vertices stay where they were drawn
void setEndpoints(Object&, Point from, Point to);
void refreshGroup(Object&);                                 // frame = union of the members' bounds
std::int32_t countObjects(const Object&);
int groupDepth(const Object&);

const Fill* fillOf(const Object&);
const Line* lineOf(const Object&);
Fill* fillOf(Object&);
Line* lineOf(Object&);

}  // namespace dr
