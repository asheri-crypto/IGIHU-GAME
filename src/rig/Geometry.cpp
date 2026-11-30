// IGIHU character engine - vector geometry implementation.
#include "Geometry.hpp"

namespace ig::rig {

static V2 catmull(V2 p0, V2 p1, V2 p2, V2 p3, float t) {
  float t2 = t * t, t3 = t2 * t;
  return ((p1 * 2.f) + (p2 - p0) * t + (p0 * 2.f - p1 * 5.f + p2 * 4.f - p3) * t2 + (p1 * 3.f - p0 - p2 * 3.f + p3) * t3) * .5f;
}

std::vector<V2> smoothClosed(const std::vector<V2>& c, int sub) {
  std::vector<V2> out;
  size_t n = c.size();
  if (n < 3) return c;
  for (size_t i = 0; i < n; i++) {
    V2 p0 = c[(i + n - 1) % n], p1 = c[i], p2 = c[(i + 1) % n], p3 = c[(i + 2) % n];
    bool sharp = len(p1 - p2) < 1e-3f;
    if (sharp) continue;
    for (int s = 0; s < sub; s++) out.push_back(catmull(p0, p1, p2, p3, float(s) / sub));
  }
  return out;
}

std::vector<V2> smoothOpen(const std::vector<V2>& c, int sub) {
  std::vector<V2> out;
  size_t n = c.size();
  if (n < 2) return c;
  for (size_t i = 0; i + 1 < n; i++) {
    V2 p0 = c[i ? i - 1 : 0], p1 = c[i], p2 = c[i + 1], p3 = c[std::min(i + 2, n - 1)];
    for (int s = 0; s < sub; s++) out.push_back(catmull(p0, p1, p2, p3, float(s) / sub));
  }
  out.push_back(c.back());
  return out;
}

void cubic(std::vector<V2>& out, V2 p0, V2 c1, V2 c2, V2 p3, int sub) {
  for (int i = 1; i <= sub; i++) {
    float t = float(i) / sub, u = 1 - t;
    out.push_back(p0 * (u * u * u) + c1 * (3 * u * u * t) + c2 * (3 * u * t * t) + p3 * (t * t * t));
  }
}

std::vector<V2> ellipse(V2 c, float rx, float ry, int seg, float rotDeg) {
  std::vector<V2> p(seg);
  float r = rotDeg * DEG, cr = std::cos(r), sr = std::sin(r);
  for (int i = 0; i < seg; i++) {
    float t = 2 * PI * i / seg;
    V2 q{std::cos(t) * rx, std::sin(t) * ry};
    p[i] = c + V2{q.x * cr - q.y * sr, q.x * sr + q.y * cr};
  }
  return p;
}

float signedArea(const std::vector<V2>& p) {
  float a = 0;
  for (size_t i = 0; i < p.size(); i++) { V2 u = p[i], v = p[(i + 1) % p.size()]; a += u.x * v.y - v.x * u.y; }
  return a * .5f;
}

static float cross(V2 a, V2 b, V2 c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x); }
static bool inTri(V2 p, V2 a, V2 b, V2 c) {
  float d1 = cross(a, b, p), d2 = cross(b, c, p), d3 = cross(c, a, p);
  bool neg = d1 < 0 || d2 < 0 || d3 < 0, pos = d1 > 0 || d2 > 0 || d3 > 0;
  return !(neg && pos);
}

// Ear clipping: repeatedly cut off a convex vertex whose triangle contains no other vertex. O(n^2).
std::vector<int> triangulate(const std::vector<V2>& poly) {
  std::vector<int> out;
  int n = int(poly.size());
  if (n < 3) return out;
  std::vector<int> idx(n);
  for (int i = 0; i < n; i++) idx[i] = i;
  float orient = signedArea(poly) > 0 ? 1.f : -1.f;
  int guard = 0;
  while (idx.size() > 3 && guard++ < 20000) {
    bool clipped = false;
    int m = int(idx.size());
    for (int i = 0; i < m; i++) {
      int a = idx[(i + m - 1) % m], b = idx[i], c = idx[(i + 1) % m];
      if (cross(poly[a], poly[b], poly[c]) * orient <= 1e-6f) continue;   // reflex vertex
      bool ear = true;
      for (int k = 0; k < m && ear; k++) {
        int v = idx[k];
        if (v == a || v == b || v == c) continue;
        if (inTri(poly[v], poly[a], poly[b], poly[c])) ear = false;
      }
      if (!ear) continue;
      out.push_back(a); out.push_back(b); out.push_back(c);
      idx.erase(idx.begin() + i);
      clipped = true;
      break;
    }
    if (!clipped) break;   // degenerate polygon: fall back to a fan below
  }
  if (idx.size() == 3) { out.push_back(idx[0]); out.push_back(idx[1]); out.push_back(idx[2]); }
  else if (idx.size() > 3)
    for (size_t i = 1; i + 1 < idx.size(); i++) { out.push_back(idx[0]); out.push_back(idx[i]); out.push_back(idx[i + 1]); }
  return out;
}

std::vector<V2> offsetPolygon(const std::vector<V2>& p, float d) {
  std::vector<V2> o(p.size());
  float orient = signedArea(p) > 0 ? 1.f : -1.f;
  size_t n = p.size();
  for (size_t i = 0; i < n; i++) {
    V2 a = p[(i + n - 1) % n], b = p[i], c = p[(i + 1) % n];
    V2 e1 = norm(b - a), e2 = norm(c - b);
    V2 n1{e1.y, -e1.x}, n2{e2.y, -e2.x};
    V2 nn = norm(n1 + n2);
    if (len(nn) < .1f) nn = n1;
    o[i] = b + nn * (d * -orient);
  }
  return o;
}

std::vector<V2> strokePolygon(const std::vector<V2>& line, float w0, float w1) {
  std::vector<V2> left, right;
  size_t n = line.size();
  for (size_t i = 0; i < n; i++) {
    V2 d = i + 1 < n ? line[i + 1] - line[i] : line[i] - line[i - 1];
    if (i > 0 && i + 1 < n) d = line[i + 1] - line[i - 1];
    V2 nn = norm(V2{-d.y, d.x});
    float t = n > 1 ? float(i) / (n - 1) : 0;
    float w = lerp(w0, w1, t) * .5f;
    left.push_back(line[i] + nn * w); right.push_back(line[i] - nn * w);
  }
  std::vector<V2> poly = left;
  for (size_t i = right.size(); i-- > 0;) poly.push_back(right[i]);
  return poly;
}

}  // namespace ig::rig
