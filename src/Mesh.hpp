// IGIHU - a batched triangle mesh builder for shaded 2D cut-out characters.
// Every body part is pushed into one vertex array, so a whole character is a single draw call.
#pragma once
#include "Common.hpp"
#include <vector>

namespace ig {

inline sf::Color shade(sf::Color c, float k) {
  return sf::Color(std::uint8_t(clampf(c.r * k, 0, 255)), std::uint8_t(clampf(c.g * k, 0, 255)),
                   std::uint8_t(clampf(c.b * k, 0, 255)), c.a);
}
inline sf::Color mul(sf::Color a, sf::Color b) {
  return sf::Color(std::uint8_t(a.r * b.r / 255), std::uint8_t(a.g * b.g / 255), std::uint8_t(a.b * b.b / 255), a.a);
}

struct Mesh {
  std::vector<sf::Vertex> v;
  V2 light = norm(V2{-.45f, -.9f});  // key light from the upper left
  sf::Color tint = sf::Color::White;  // environment colour multiplied into everything
  float inflate = 0;                   // >0 builds a slightly fatter copy, used for ink outlines
  bool details = true;                 // outline pass skips tiny interior details

  void clear() { v.clear(); }
  sf::Color T(sf::Color c) const { return mul(c, tint); }
  // colour lit by a surface normal
  sf::Color lit(sf::Color c, V2 n) const {
    float d = n.x * light.x + n.y * light.y;   // -1..1
    return T(shade(c, .62f + .55f * (d * .5f + .5f)));
  }

  void tri(V2 a, V2 b, V2 c, sf::Color ca, sf::Color cb, sf::Color cc) {
    if (inflate > 0) { V2 m = (a + b + c) / 3.f; a += norm(a - m) * inflate; b += norm(b - m) * inflate; c += norm(c - m) * inflate; }
    v.push_back({a, ca}); v.push_back({b, cb}); v.push_back({c, cc});
  }
  void rawTri(V2 a, V2 b, V2 c, sf::Color ca, sf::Color cb, sf::Color cc) { v.push_back({a, ca}); v.push_back({b, cb}); v.push_back({c, cc}); }
  void tri(V2 a, V2 b, V2 c, sf::Color col) { tri(a, b, c, T(col), T(col), T(col)); }
  void quad(V2 a, V2 b, V2 c, V2 d, sf::Color col) { tri(a, b, c, col); tri(a, c, d, col); }
  void quadC(V2 a, V2 b, V2 c, V2 d, sf::Color ca, sf::Color cb, sf::Color cc, sf::Color cd) {
    tri(a, b, c, T(ca), T(cb), T(cc)); tri(a, c, d, T(ca), T(cc), T(cd));
  }

  // Convex polygon, shaded per vertex by its outward direction from the centroid.
  void poly(const std::vector<V2>& p, sf::Color c, bool shaded = true) {
    if (p.size() < 3) return;
    V2 ctr{0, 0}; for (auto& q : p) ctr += q; ctr /= float(p.size());
    sf::Color cc = T(c);
    for (size_t i = 0; i < p.size(); i++) {
      V2 a = p[i], b = p[(i + 1) % p.size()];
      a += norm(a - ctr) * inflate; b += norm(b - ctr) * inflate;
      sf::Color ca = shaded ? lit(c, norm(a - ctr)) : cc, cb = shaded ? lit(c, norm(b - ctr)) : cc;
      rawTri(ctr, a, b, cc, ca, cb);
    }
  }
  // Polygon with a vertical gradient (top colour -> bottom colour), unshaded.
  void polyGrad(const std::vector<V2>& p, sf::Color top, sf::Color bot, float y0, float y1) {
    if (p.size() < 3) return;
    V2 ctr{0, 0}; for (auto& q : p) ctr += q; ctr /= float(p.size());
    auto col = [&](V2 q) { return T(mix(top, bot, clampf((q.y - y0) / std::max(1.f, y1 - y0), 0, 1))); };
    for (size_t i = 0; i < p.size(); i++) {
      V2 a = p[i] + norm(p[i] - ctr) * inflate, b = p[(i + 1) % p.size()] + norm(p[(i + 1) % p.size()] - ctr) * inflate;
      rawTri(ctr, a, b, col(ctr), col(p[i]), col(p[(i + 1) % p.size()]));
    }
  }

  void ellipse(V2 c, V2 ax, V2 ay, sf::Color col, int seg = 20, bool shaded = true) {
    if (!shaded && !details) return;
    std::vector<V2> p(seg);
    for (int i = 0; i < seg; i++) { float t = 2 * PI * i / seg; p[i] = c + ax * std::cos(t) + ay * std::sin(t); }
    poly(p, col, shaded);
  }
  void circle(V2 c, float r, sf::Color col, int seg = 16, bool shaded = true) { ellipse(c, {r, 0}, {0, r}, col, seg, shaded); }

  // Tapered capsule (a limb) with cylinder-like shading.
  void limb(V2 a, V2 b, float ra, float rb, sf::Color col, int seg = 7) {
    V2 d = b - a; float L = len(d);
    if (L < .01f) { circle(a, std::max(ra, rb), col); return; }
    d /= L; V2 n{-d.y, d.x};
    std::vector<V2> p; p.reserve(seg * 2 + 2);
    ra += inflate; rb += inflate;
    float ang = std::atan2(d.y, d.x);
    for (int i = 0; i <= seg; i++) { float t = ang - PI / 2 + PI * i / seg; p.push_back(b + V2{std::cos(t), std::sin(t)} * rb); }
    for (int i = 0; i <= seg; i++) { float t = ang + PI / 2 + PI * i / seg; p.push_back(a + V2{std::cos(t), std::sin(t)} * ra); }
    // fan from the axis midpoint, coloured by outward normal
    V2 ctr = (a + b) * .5f; sf::Color cc = T(shade(col, 1.02f));
    for (size_t i = 0; i < p.size(); i++) {
      V2 p0 = p[i], p1 = p[(i + 1) % p.size()];
      auto nrm = [&](V2 q) { V2 r = q - ctr; float along = r.x * d.x + r.y * d.y; V2 side = r - d * along; return norm(side + d * (along / std::max(L, 1.f)) * .5f); };
      rawTri(ctr, p0, p1, cc, lit(col, nrm(p0)), lit(col, nrm(p1)));
    }
    (void)n;
  }
  // Limb with a muscle bulge in the middle (thigh, calf, biceps, forearm).
  void limb3(V2 a, V2 b, float ra, float rm, float rb, sf::Color col, float at = .4f) {
    V2 m = lerp(a, b, at);
    limb(a, m, ra, rm, col); limb(m, b, rm, rb, col);
  }

  // Ribbon along a polyline (capes, hair locks), width interpolated from w0 to w1, colour c0 -> c1.
  void ribbon(const std::vector<V2>& pts, float w0, float w1, sf::Color c0, sf::Color c1) {
    if (pts.size() < 2) return;
    for (size_t i = 0; i + 1 < pts.size(); i++) {
      float t0 = float(i) / (pts.size() - 1), t1 = float(i + 1) / (pts.size() - 1);
      V2 d0 = norm(pts[i + 1] - pts[i]), d1 = i + 2 < pts.size() ? norm(pts[i + 2] - pts[i + 1]) : d0;
      V2 n0{-d0.y, d0.x}, n1{-d1.y, d1.x};
      float wa = lerp(w0, w1, t0) + inflate, wb = lerp(w0, w1, t1) + inflate;
      sf::Color ca = mix(c0, c1, t0), cb = mix(c0, c1, t1);
      quadC(pts[i] + n0 * wa, pts[i + 1] + n1 * wb, pts[i + 1] - n1 * wb, pts[i] - n0 * wa,
            shade(ca, 1.15f), shade(cb, 1.15f), shade(cb, .7f), shade(ca, .7f));
    }
  }

  void line(V2 a, V2 b, float w, sf::Color c) {
    if (!details) return;   // trims and creases have no outline
    V2 d = norm(b - a), n{-d.y * w * .5f, d.x * w * .5f};
    sf::Color k = T(c);
    rawTri(a + n, b + n, b - n, k, k, k); rawTri(a + n, b - n, a - n, k, k, k);
  }

  void draw(sf::RenderTarget& rt, sf::RenderStates st = sf::RenderStates::Default) const {
    if (!v.empty()) rt.draw(v.data(), v.size(), sf::PrimitiveType::Triangles, st);
  }
  // Same geometry, flat colour (used for rim light and hit flashes).
  void drawFlat(sf::RenderTarget& rt, sf::Color c, V2 offset, sf::BlendMode bm = sf::BlendAlpha) const {
    std::vector<sf::Vertex> w = v;
    for (auto& q : w) { q.position += offset; q.color = sf::Color(c.r, c.g, c.b, std::uint8_t(c.a * q.color.a / 255)); }
    if (!w.empty()) rt.draw(w.data(), w.size(), sf::PrimitiveType::Triangles, sf::RenderStates(bm));
  }
};

}  // namespace ig
