// IGIHU character engine - vector geometry.
// Shapes are authored as control points, turned into smooth curves (Catmull-Rom / cubic Bezier),
// and triangulated with ear clipping so concave outlines (faces, capes, armour) work.
#pragma once
#include "../Common.hpp"
#include <vector>

namespace ig::rig {

// Closed smooth curve through control points (centripetal-ish Catmull-Rom).
// Points flagged as corners (by repeating them) stay sharp.
std::vector<V2> smoothClosed(const std::vector<V2>& ctrl, int sub = 6);
// Open smooth curve (for strokes such as eyebrows, trims, straps).
std::vector<V2> smoothOpen(const std::vector<V2>& ctrl, int sub = 6);
// Cubic Bezier segment sampled into points (excluding the start point).
void cubic(std::vector<V2>& out, V2 p0, V2 c1, V2 c2, V2 p3, int sub = 10);
// Ellipse outline.
std::vector<V2> ellipse(V2 c, float rx, float ry, int seg = 18, float rotDeg = 0);

// Ear-clipping triangulation of a simple polygon. Returns index triples.
std::vector<int> triangulate(const std::vector<V2>& poly);
// Polygon pushed outwards along vertex normals (used to build ink outlines).
std::vector<V2> offsetPolygon(const std::vector<V2>& poly, float d);
// Tapered stroke along a polyline -> closed polygon (width w0 at start, w1 at end).
std::vector<V2> strokePolygon(const std::vector<V2>& line, float w0, float w1);

float signedArea(const std::vector<V2>& poly);

}  // namespace ig::rig
