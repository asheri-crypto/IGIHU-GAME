// IGIHU - procedural Rwandan stages, fog and particles.
#include "Stage.hpp"
#include "Mesh.hpp"
#include <cstdlib>

namespace ig {

// ---------------------------------------------------------------- noise + textures
static float hash2(int x, int y) {
  uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u;
  h = (h ^ (h >> 13)) * 1274126177u;
  return float(h & 0xFFFF) / 65535.f;
}
static float vnoise(float x, float y, int periodX) {
  int xi = int(std::floor(x)), yi = int(std::floor(y));
  float fx = x - xi, fy = y - yi;
  auto h = [&](int a, int b) { if (periodX > 0) a = ((a % periodX) + periodX) % periodX; return hash2(a, b); };
  float u = fx * fx * (3 - 2 * fx), v = fy * fy * (3 - 2 * fy);
  return lerp(lerp(h(xi, yi), h(xi + 1, yi), u), lerp(h(xi, yi + 1), h(xi + 1, yi + 1), u), v);
}
static float fbm(float x, float y, int period) {
  float a = .5f, s = 0; int p = period;
  for (int o = 0; o < 5; o++) { s += a * vnoise(x, y, p); x *= 2; y *= 2; p *= 2; a *= .5f; }
  return s;
}

bool Gfx::build() {
  {
    sf::Image img({128, 128}, sf::Color::Transparent);
    for (unsigned y = 0; y < 128; y++)
      for (unsigned x = 0; x < 128; x++) {
        float d = len(V2{x - 63.5f, y - 63.5f}) / 64.f;
        float a = std::pow(clampf(1 - d, 0, 1), 2.2f);
        img.setPixel({x, y}, sf::Color(255, 255, 255, std::uint8_t(a * 255)));
      }
    if (!glow.loadFromImage(img)) return false;
    glow.setSmooth(true);
  }
  {
    sf::Image img({256, 256}, sf::Color::Transparent);
    for (unsigned y = 0; y < 256; y++)
      for (unsigned x = 0; x < 256; x++) {
        float d = len(V2{x - 127.5f, y - 127.5f}) / 128.f;
        float n = fbm(x / 48.f, y / 48.f, 0);
        float a = clampf(1 - d, 0, 1); a = a * a * clampf(n * 1.6f - .2f, 0, 1);
        img.setPixel({x, y}, sf::Color(255, 255, 255, std::uint8_t(clampf(a, 0, 1) * 255)));
      }
    if (!puff.loadFromImage(img)) return false;
    puff.setSmooth(true);
  }
  {
    const unsigned BW = 512, BH = 128;
    sf::Image img({BW, BH}, sf::Color::Transparent);
    for (unsigned y = 0; y < BH; y++)
      for (unsigned x = 0; x < BW; x++) {
        float n = fbm(x / 64.f, y / 40.f, int(BW / 64));
        float vy = float(y) / BH;
        float fall = std::sin(vy * PI); fall = std::pow(fall, 1.4f);
        float a = clampf((n - .28f) * 1.9f, 0, 1) * fall;
        img.setPixel({x, y}, sf::Color(255, 255, 255, std::uint8_t(a * 255)));
      }
    if (!band.loadFromImage(img)) return false;
    band.setSmooth(true); band.setRepeated(true);
  }
  // gothic look: blackletter for titles and names, sharp gothic for everything else
  return title.openFromFile("assets/fonts/Gothic.ttf") && ui.openFromFile("assets/fonts/GothicText.ttf") &&
         italic.openFromFile("assets/fonts/GothicText.ttf");
}

// ---------------------------------------------------------------- recursive fractal trees
void FractalTree::branch(V2 a, V2 b, float angle, int depth, float len0, std::mt19937& g, sf::Color base, sf::Color tip, sf::Color bark) {
  V2 dir = b - a;
  float L = len(dir);
  if (L < 5.f || depth > 12) return;                 // base case: branch too small
  float k = clampf(1.f - L / len0, 0, 1);            // 0 at the trunk, 1 at the tips
  if (L > 14.f) {                                    // thick limbs as tapered quads
    V2 n = norm(V2{-dir.y, dir.x});
    float w0 = std::max(.7f, L * .032f), w1 = w0 * .7f;
    sf::Color c0 = mix(bark, base, k * .6f), c1 = mix(bark, base, k * .7f);
    limbs.append({a + n * w0, c0}); limbs.append({b + n * w1, c1}); limbs.append({b - n * w1, c1});
    limbs.append({a + n * w0, c0}); limbs.append({b - n * w1, c1}); limbs.append({a - n * w0, c0});
  }
  sf::Color c = mix(base, tip, std::pow(k, .7f));
  twigs.append({a, c}); twigs.append({b, c});
  std::uniform_real_distribution<float> j(-.18f, .18f), sc(.7f, .8f);
  float scale = sc(g);
  V2 d = dir * scale;
  float ar = (angle + angle * j(g)) * DEG, al = (angle + angle * j(g)) * DEG;
  V2 right{d.x * std::cos(ar) - d.y * std::sin(ar), d.x * std::sin(ar) + d.y * std::cos(ar)};
  V2 left{d.x * std::cos(-al) - d.y * std::sin(-al), d.x * std::sin(-al) + d.y * std::cos(-al)};
  branch(b, b + right, angle, depth + 1, len0, g, base, tip, bark);   // recursion: right sub-tree
  branch(b, b + left, angle, depth + 1, len0, g, base, tip, bark);    // recursion: left sub-tree
}

void FractalTree::build(float trunkLen, float angleDeg, uint32_t seed, sf::Color base, sf::Color tip, sf::Color bark) {
  twigs.clear(); limbs.clear();
  std::mt19937 g(seed);
  branch({0, 0}, {0, -trunkLen}, angleDeg, 0, trunkLen, g, base, tip, bark);
}

void Stage::drawTree(sf::RenderTarget& rt, const FractalTree& t, V2 at, float scale, float sway, sf::Color mulCol, bool glow) const {
  sf::Transform tr;
  tr.translate(at).rotate(sf::degrees(sway)).scale({scale, scale});
  sf::RenderStates rs(tr);
  rt.draw(t.limbs, rs);
  if (glow) rs.blendMode = sf::BlendAdd;
  rt.draw(t.twigs, rs);
  (void)mulCol;
}

// ---------------------------------------------------------------- particles
Particle& Particles::spawn() {
  for (size_t k = 0; k < pool_.size(); k++) {
    size_t i = (next_ + k) % pool_.size();
    if (pool_[i].life <= 0) { next_ = i + 1; return pool_[i]; }
  }
  next_ = (next_ + 1) % pool_.size();
  return pool_[next_];
}

void Particles::update(float dt) {
  for (auto& p : pool_) {
    if (p.life <= 0) continue;
    p.life -= dt;
    p.vel.y += p.grav * dt;
    p.vel *= std::max(0.f, 1 - p.drag * dt);
    p.pos += p.vel * dt;
    p.rot += dt;
    if (p.kind == 1 && p.pos.y > GROUND_Y + 25) p.life = 0;
    if (p.kind == 2 && p.pos.y > GROUND_Y + 6) { p.pos.y = GROUND_Y + 6; p.vel = {0, 0}; p.grav = 0; }
  }
}

static void quad(sf::VertexArray& va, V2 c, float r, sf::Color col, V2 ts) {
  V2 a = c + V2{-r, -r}, b = c + V2{r, -r}, d = c + V2{r, r}, e = c + V2{-r, r};
  va.append({a, col, {0, 0}}); va.append({b, col, {ts.x, 0}}); va.append({d, col, {ts.x, ts.y}});
  va.append({a, col, {0, 0}}); va.append({d, col, {ts.x, ts.y}}); va.append({e, col, {0, ts.y}});
}

void Particles::draw(sf::RenderTarget& rt, const Gfx& g) const {
  sf::VertexArray add(sf::PrimitiveType::Triangles), streak(sf::PrimitiveType::Triangles),
      ink(sf::PrimitiveType::Triangles), smoke(sf::PrimitiveType::Triangles);
  V2 gs{float(g.glow.getSize().x), float(g.glow.getSize().y)}, ps{float(g.puff.getSize().x), float(g.puff.getSize().y)};
  for (auto& p : pool_) {
    if (p.life <= 0) continue;
    float t = clampf(p.life / p.maxLife, 0, 1);
    sf::Color c = p.color; c.a = std::uint8_t(c.a * (p.kind == 3 ? std::sin(t * PI) : t));
    switch (p.kind) {
      case 0: quad(add, p.pos, p.size * (.5f + .5f * t), c, gs); break;
      case 1: {
        V2 d = norm(p.vel) * std::min(len(p.vel) * .03f, 26.f) * t; V2 n{-d.y, d.x};
        n = norm(n) * p.size * .5f;
        streak.append({p.pos - d + n, alpha(c, 0)}); streak.append({p.pos + d, c}); streak.append({p.pos - d - n, alpha(c, 0)});
        quad(add, p.pos + d, p.size * 1.6f, alpha(c, c.a / 255.f * .6f), gs);
        break;
      }
      case 2: quad(ink, p.pos, p.size, c, gs); break;
      case 3: quad(smoke, p.pos, p.size * (1.4f - .4f * t), c, ps); break;
    }
  }
  sf::RenderStates sm; sm.texture = &g.puff; rt.draw(smoke, sm);
  sf::RenderStates ik; ik.texture = &g.glow; rt.draw(ink, ik);
  sf::RenderStates ad; ad.texture = &g.glow; ad.blendMode = sf::BlendAdd; rt.draw(add, ad);
  rt.draw(streak, sf::BlendAdd);
}

void Particles::sparks(V2 at, int dir, sf::Color c, int n, float power) {
  for (int i = 0; i < n; i++) {
    Particle& p = spawn();
    float a = rnd(-.9f, .9f) + (dir < 0 ? PI : 0.f);
    float sp = rnd(300, 1100) * power;
    p = Particle{at, V2{std::cos(a), std::sin(a) - .3f} * sp, rnd(.15f, .4f), .4f, rnd(2.f, 4.f), 5.f, 1400.f, 0, c, 1};
    p.maxLife = p.life;
  }
  Particle& f = spawn();
  f = Particle{at, {0, 0}, .12f, .12f, 70.f * power, 0, 0, 0, mix(c, sf::Color::White, .6f), 0};
}

void Particles::ink(V2 at, int dir, int n) {
  for (int i = 0; i < n; i++) {
    Particle& p = spawn();
    p = Particle{at + V2{rnd(-6, 6), rnd(-6, 6)}, V2{dir * rnd(100, 600), rnd(-500, 50)}, rnd(.6f, 1.4f), 1.4f, rnd(3, 8), 1.5f, 1600, 0,
                 sf::Color(15, 8, 14, 220), 2};
    p.maxLife = p.life;
  }
}

void Particles::dust(V2 at, int n) {
  for (int i = 0; i < n; i++) {
    Particle& p = spawn();
    p = Particle{at + V2{rnd(-20, 20), rnd(-8, 0)}, V2{rnd(-160, 160), rnd(-90, -20)}, rnd(.6f, 1.2f), 1.2f, rnd(18, 34), 2.5f, -20, 0,
                 sf::Color(200, 195, 190, 90), 3};
    p.maxLife = p.life;
  }
}

void Particles::burst(V2 at, sf::Color c, int n, float speed) {
  for (int i = 0; i < n; i++) {
    Particle& p = spawn();
    float a = rnd(0, 2 * PI), sp = rnd(.2f, 1.f) * speed;
    p = Particle{at, V2{std::cos(a), std::sin(a)} * sp, rnd(.3f, .9f), .9f, rnd(4, 10), 2.f, 0, 0, c, 0};
    p.maxLife = p.life;
  }
}

// ---------------------------------------------------------------- stage data
const StageInfo& stageInfo(StageId id) {
  static const StageInfo infos[] = {
    {"KIGALI", "Umujyi wa Kigali", {12, 16, 38}, {70, 64, 96}, {120, 120, 150}, {20, 22, 36}, {48, 50, 78}, {230, 230, 255}, {10, 10, 16}, {980, 140}, 34},
    {"NYUNGWE FOREST", "Ishyamba rya Nyungwe", {70, 118, 112}, {196, 214, 190}, {200, 220, 205}, {22, 46, 40}, {96, 138, 124}, {255, 250, 220}, {10, 18, 14}, {880, 120}, 50},
    {"LAKE KIVU, RUBAVU", "Ikiyaga cya Kivu", {58, 40, 92}, {255, 150, 96}, {250, 190, 170}, {40, 24, 46}, {130, 80, 110}, {255, 210, 130}, {16, 10, 16}, {640, 380}, 70},
    {"NYANZA ROYAL HILLS", "Imisozi ya Nyanza", {120, 150, 190}, {250, 220, 160}, {245, 230, 205}, {44, 52, 30}, {150, 160, 120}, {255, 240, 190}, {16, 18, 10}, {300, 170}, 46},
    {"KALISIMBI VOLCANO", "Ikirunga cya Kalisimbi", {18, 6, 18}, {120, 30, 30}, {150, 70, 70}, {20, 8, 12}, {60, 24, 32}, {255, 90, 50}, {12, 6, 8}, {1000, 120}, 26},
  };
  return infos[size_t(id)];
}

void Stage::init(StageId sid, const std::string& w) {
  id = sid; weather = w; info_ = &stageInfo(sid); time_ = 0; lightning = 0; nextBolt_ = 3;
  ambient.clear();
  left = 0; right = 2400;
  // optional painted parallax layers
  painted_.clear();
  static const char* folder[] = {"kigali", "nyungwe", "kivu", "nyanza", "kalisimbi"};
  const std::pair<const char*, float> names[] = {{"sky", .02f}, {"far", .12f}, {"mid", .3f}, {"near", .6f}, {"front", 1.35f}};
  for (auto& [n, f] : names) {
    for (const char* ext : {".png", ".jpg", ".webp"}) {
      PaintedLayer pl;
      std::string path = std::string("assets/backgrounds/") + folder[int(sid)] + "/" + n + ext;
      if (pl.tex.loadFromFile(path)) {
        pl.tex.setSmooth(true); pl.tex.setRepeated(true); pl.factor = f; pl.front = std::string(n) == "front";
        painted_.push_back(std::move(pl));
        break;
      }
    }
  }
  // a small forest of fractal trees in this stage's palette
  trees_.clear();
  struct P { sf::Color base, tip, bark; float ang; };
  P pal = sid == StageId::Nyungwe ? P{{40, 170, 90}, {120, 255, 230}, {30, 60, 40}, 28}
        : sid == StageId::Kalisimbi ? P{{120, 40, 30}, {255, 150, 60}, {30, 14, 12}, 34}
        : sid == StageId::Kivu ? P{{120, 80, 140}, {255, 190, 140}, {40, 24, 40}, 24}
        : sid == StageId::Nyanza ? P{{90, 120, 50}, {230, 240, 140}, {50, 50, 30}, 30}
        : P{{50, 90, 140}, {150, 220, 255}, {20, 26, 40}, 26};
  for (int i = 0; i < 6; i++) {
    FractalTree t; t.build(95.f + i * 8.f, pal.ang + (i % 3 - 1) * 5.f, 1000u + unsigned(sid) * 31u + unsigned(i), pal.base, pal.tip, pal.bark);
    trees_.push_back(std::move(t));
  }
  sf::Color dark = shade(info_->hillNear, .8f);
  for (int i = 0; i < 3; i++) {   // indices 6..8: dark silhouettes
    FractalTree t; t.build(100.f + i * 10.f, pal.ang, 2000u + unsigned(sid) * 17u + unsigned(i), dark, shade(dark, 1.3f), shade(dark, .7f));
    trees_.push_back(std::move(t));
  }
}

void Stage::update(float dt) {
  time_ += dt;
  ambient.update(dt);
  lightning = std::max(0.f, lightning - dt * 3.f);
  // ambient particles live in world space
  auto rx = [&] { return rnd(left - 200, right + 200); };
  if (weather == "rain")
    for (int k = 0; k < int(dt * 420); k++) {
      Particle& p = ambient.spawn();
      p = Particle{{rx(), rnd(-80, 300)}, {-140.f + windGust * 400, 1500}, .9f, .9f, 1.4f, 0, 0, 0, sf::Color(190, 210, 255, 120), 1};
    }
  if (weather == "snow")
    for (int k = 0; k < int(dt * 90) + (rnd(0, 1) < .5f); k++) {
      Particle& p = ambient.spawn();
      p = Particle{{rx(), rnd(-80, 200)}, {rnd(-30, 30) + windGust * 200, rnd(50, 110)}, 9, 9, rnd(2, 4.5f), 0, 0, 0, sf::Color(240, 248, 255, 220), 0};
    }
  if (weather == "ash")
    for (int k = 0; k < int(dt * 40) + (rnd(0, 1) < .3f); k++) {
      Particle& p = ambient.spawn();
      p = Particle{{rx(), rnd(-80, 200)}, {rnd(10, 50), rnd(30, 80)}, 10, 10, rnd(2, 3.5f), 0, 0, 0, sf::Color(255, rndi(80, 150), 50, 200), 0};
    }
  switch (id) {
    case StageId::Nyungwe:
      if (rnd(0, 1) < dt * 14) { Particle& p = ambient.spawn(); p = Particle{{rx(), rnd(250, 600)}, {rnd(-20, 20), rnd(-15, 15)}, rnd(3, 6), 6, rnd(5, 9), 0, 0, 0, sf::Color(200, 255, 150, 200), 0}; p.maxLife = p.life; }
      break;
    case StageId::Kalisimbi:
      if (rnd(0, 1) < dt * 50) { Particle& p = ambient.spawn(); p = Particle{{rx(), 760}, {rnd(-30, 60), rnd(-160, -60)}, rnd(3, 7), 7, rnd(3, 7), 0, -10, 0, sf::Color(255, rndi(90, 160), 40, 230), 0}; p.maxLife = p.life; }
      if (rnd(0, 1) < dt * 30) { Particle& p = ambient.spawn(); p = Particle{{rx(), -20}, {rnd(20, 60), rnd(30, 70)}, 10, 10, rnd(2, 3), 0, 0, 0, sf::Color(120, 110, 110, 160), 0}; p.maxLife = p.life; p.additive = false; }
      nextBolt_ -= dt;
      if (nextBolt_ <= 0) { lightning = 1.f; nextBolt_ = rnd(5, 11); }
      break;
    case StageId::Kivu: case StageId::Nyanza:
      if (rnd(0, 1) < dt * 6) { Particle& p = ambient.spawn(); p = Particle{{rx(), rnd(200, 600)}, {rnd(10, 40), rnd(-8, 8)}, rnd(4, 8), 8, rnd(2, 4), 0, 0, 0, sf::Color(255, 240, 200, 150), 0}; p.maxLife = p.life; }
      break;
    case StageId::Kigali:
      if (rnd(0, 1) < dt * 6) { Particle& p = ambient.spawn(); p = Particle{{rx(), rnd(250, 600)}, {rnd(-10, 10), rnd(-10, 10)}, rnd(3, 6), 6, rnd(4, 7), 0, 0, 0, sf::Color(255, 220, 150, 160), 0}; p.maxLife = p.life; }
      break;
  }
}

float Stage::hillY(int layer, float x) const {
  float s = layer * 1.7f + 3.f;
  return std::sin(x * .0021f + s) * .5f + std::sin(x * .0057f + s * 2.1f) * .3f + std::sin(x * .013f + s * 3.7f) * .12f +
         (fbm(x * .004f + layer * 10, layer, 0) - .5f) * .5f;
}

// Screen-space mapping for a parallax layer with factor f.
struct Layer {
  float f, zl, camX, camY;
  Layer(float f_, float zoom, float cx, float cy) : f(f_), zl(lerp(1, zoom, f_)), camX(cx), camY(cy) {}
  float wx(float sx) const { return (sx - W / 2) / zl + camX * f; }
  V2 scr(float x, float y) const { return {(x - camX * f) * zl + W / 2, (y - lerp(H / 2, camY, f)) * zl + H / 2}; }
};

void Stage::drawHills(sf::RenderTarget& rt, int layer, float factor, float base, float amp, sf::Color c, float camX,
                      float zoom, float camY) const {
  Layer L(factor, zoom, camX, camY);
  sf::VertexArray va(sf::PrimitiveType::TriangleStrip);
  sf::Color bottom = mix(c, info_->fog, .45f);
  for (float sx = -40; sx <= W + 40; sx += 8) {
    float x = L.wx(sx);
    V2 top = L.scr(x, base - hillY(layer, x) * amp);
    va.append({{sx, top.y}, c});
    va.append({{sx, H + 20}, bottom});
  }
  rt.draw(va);
}

void Stage::drawFog(sf::RenderTarget& rt, const Gfx& g, float y, float h, float speed, float factor, float a, float camX,
                    float zoom) const {
  sf::Sprite sp(g.band);
  float zl = lerp(1, zoom, factor);
  int off = int(time_ * speed + camX * factor * zl);
  sp.setTextureRect(sf::IntRect({off, 0}, {int(W / (h / 128.f)) + 4, 128}));
  sp.setScale({h / 128.f, h / 128.f});
  sp.setPosition({0, (y - H / 2) * zl + H / 2 - h / 2});
  sp.setColor(alpha(info_->fog, a));
  rt.draw(sp);
}

static void tree(sf::RenderTarget& rt, V2 base, float h, float scale, sf::Color c, float sway) {
  sf::RectangleShape trunk({6.f * scale, h});
  trunk.setOrigin({3.f * scale, h}); trunk.setPosition(base); trunk.setFillColor(c); rt.draw(trunk);
  for (int k = 0; k < 6; k++) {
    float r = (22 + (k * 7) % 13) * scale;
    V2 p = base + V2{std::sin(k * 2.1f) * 26 * scale + sway, -h - std::cos(k * 1.3f) * 16 * scale + k * 3 * scale};
    sf::CircleShape cs(r, 18); cs.setOrigin({r, r}); cs.setPosition(p); cs.setFillColor(c); rt.draw(cs);
  }
}

static void glowAt(sf::RenderTarget& rt, const sf::Texture& t, V2 p, float size, sf::Color c) {
  sf::Sprite s(t); s.setOrigin({t.getSize().x / 2.f, t.getSize().y / 2.f});
  s.setScale({size / t.getSize().x, size / t.getSize().y}); s.setPosition(p); s.setColor(c);
  rt.draw(s, sf::BlendAdd);
}

// One painted layer: scaled to the screen height and tiled sideways, scrolling at its own speed.
void Stage::drawPainted(sf::RenderTarget& rt, const PaintedLayer& l, float camX, float zoom) const {
  auto ts = l.tex.getSize();
  float zl = lerp(1.f, zoom, std::min(l.factor, 1.f));
  float sc = H * zl * 1.04f / ts.y;
  float off = camX * l.factor * zl / sc;
  sf::Sprite sp(l.tex);
  sp.setTextureRect(sf::IntRect({int(off), 0}, {int(W / sc) + 2, int(ts.y)}));
  sp.setScale({sc, sc});
  sp.setPosition({0, H - ts.y * sc + (zl - 1) * 40.f});
  rt.draw(sp);
}

void Stage::drawBack(sf::RenderTarget& rt, const Gfx& g, float camX, float zoom, float camY) const {
  const StageInfo& I = *info_;
  if (!painted_.empty()) {   // artist-painted background: layers + magical fog, glows and fractal trees on top
    for (auto& l : painted_) if (!l.front) {
      drawPainted(rt, l, camX, zoom);
      drawFog(rt, g, 360 + l.factor * 400, 160, 8 + l.factor * 20, l.factor, .3f, camX, zoom);
    }
    sf::VertexArray rays(sf::PrimitiveType::Triangles);
    for (int i = 0; i < 5; i++) {
      float x = 150 + i * 230 - camX * .05f + std::sin(time_ * .2f + i) * 30;
      sf::Color c0 = alpha(I.sun, .06f + .03f * std::sin(time_ * .5f + i)), c1 = alpha(I.sun, 0);
      rays.append({{x, -10}, c0}); rays.append({{x + 70, -10}, c0}); rays.append({{x + 330, H}, c1});
      rays.append({{x, -10}, c0}); rays.append({{x + 330, H}, c1}); rays.append({{x + 220, H}, c1});
    }
    rt.draw(rays, sf::BlendAdd);
    Layer T(.55f, zoom, camX, camY);
    for (int i = 0; i < 9; i += 2) {
      V2 p = T.scr(i * 420.f - 300 + hash2(i, 77) * 200, 590);
      if (p.x > -300 && p.x < W + 300) drawTree(rt, trees_[size_t(i) % 6], p, T.zl * .45f, std::sin(time_ * .6f + i) * 1.2f, sf::Color::White, true);
    }
    drawFog(rt, g, 600, 130, 22, .7f, .4f, camX, zoom);
    return;
  }
  // sky gradient
  sf::VertexArray sky(sf::PrimitiveType::TriangleStrip);
  sky.append({{0, 0}, I.skyTop}); sky.append({{W, 0}, I.skyTop});
  sky.append({{0, H * .62f}, I.skyBottom}); sky.append({{W, H * .62f}, I.skyBottom});
  sky.append({{0, H}, I.skyBottom}); sky.append({{W, H}, I.skyBottom});
  rt.draw(sky);
  // stars for night stages
  if (id == StageId::Kigali || id == StageId::Kalisimbi) {
    sf::VertexArray st(sf::PrimitiveType::Triangles);
    for (int i = 0; i < 140; i++) {
      float x = std::fmod(hash2(i, 1) * 1600 - camX * .03f + 1600, 1600) - 160, y = hash2(i, 2) * 380;
      float tw = .5f + .5f * std::sin(time_ * (1 + hash2(i, 3) * 3) + i);
      quad(st, {x, y}, 1.2f + hash2(i, 4) * 1.6f, sf::Color(255, 255, 255, std::uint8_t(60 + 140 * tw)), {0, 0});
    }
    rt.draw(st, sf::BlendAdd);
  }
  // sun / moon
  {
    Layer L(.04f, zoom, camX, camY);
    V2 sp = L.scr(I.sunPos.x + camX * .04f - 640 * .04f, I.sunPos.y);
    sp.x = I.sunPos.x - (camX - 1200) * .04f;
    glowAt(rt, g.glow, sp, I.sunSize * 14, alpha(I.sun, .35f));
    glowAt(rt, g.glow, sp, I.sunSize * 5, alpha(I.sun, .6f));
    sf::CircleShape d(I.sunSize, 48); d.setOrigin({I.sunSize, I.sunSize}); d.setPosition(sp);
    d.setFillColor(mix(I.sun, sf::Color::White, .5f)); rt.draw(d);
  }
  // high cloud / fog band
  drawFog(rt, g, 200, 260, 6, .05f, .35f, camX, zoom);

  // ------------------------------------------------ distant layers
  switch (id) {
    case StageId::Kalisimbi: {
      Layer L(.12f, zoom, camX, camY);
      V2 peak = L.scr(1200 * .12f + 0, 170);
      peak.x = W / 2 + (1200 - camX) * .12f * L.zl;
      sf::ConvexShape cone(5);
      cone.setPoint(0, peak + V2{-620, 520}); cone.setPoint(1, peak + V2{-90, 0}); cone.setPoint(2, peak + V2{90, 0});
      cone.setPoint(3, peak + V2{620, 520}); cone.setPoint(4, peak + V2{0, 600});
      cone.setFillColor(sf::Color(34, 12, 20)); rt.draw(cone);
      float pulse = .7f + .3f * std::sin(time_ * 2.f);
      glowAt(rt, g.glow, peak, 420, alpha(sf::Color(255, 90, 30), .55f * pulse));
      glowAt(rt, g.glow, peak + V2{0, 10}, 160, alpha(sf::Color(255, 200, 80), .7f * pulse));
      // lava rivers
      sf::VertexArray lava(sf::PrimitiveType::TriangleStrip);
      for (int k = 0; k < 2; k++) {
        lava.clear();
        for (int i = 0; i <= 20; i++) {
          float t = i / 20.f; float side = k ? 1.f : -1.f;
          V2 p = peak + V2{side * (40 + t * 260) + std::sin(t * 9 + k) * 18, t * 360};
          sf::Color c = alpha(sf::Color(255, 120, 40), (1 - t) * pulse);
          lava.append({p + V2{-3, 0}, c}); lava.append({p + V2{3, 0}, c});
        }
        rt.draw(lava, sf::BlendAdd);
      }
      break;
    }
    default: break;
  }
  drawHills(rt, 0, .1f, 420, 90, I.hillFar, camX, zoom, camY);
  drawFog(rt, g, 430, 180, 10, .12f, .55f, camX, zoom);

  // ------------------------------------------------ middle layers with props
  switch (id) {
    case StageId::Kigali: {
      drawHills(rt, 1, .22f, 470, 70, mix(I.hillFar, I.hillNear, .5f), camX, zoom, camY);
      Layer L(.22f, zoom, camX, camY);
      sf::VertexArray lights(sf::PrimitiveType::Triangles);
      for (int i = 0; i < 260; i++) {
        float x = hash2(i, 7) * 4000 - 800;
        float y = 470 - hillY(1, x) * 70 + 8 + hash2(i, 8) * 70;
        V2 p = L.scr(x, y);
        if (p.x < -20 || p.x > W + 20) continue;
        float tw = .7f + .3f * std::sin(time_ * 2 + i);
        sf::Color lc = hash2(i, 5) > .3f ? sf::Color(255, 200, 120) : sf::Color(180, 220, 255);
        quad(lights, p, 9.f + hash2(i, 9) * 8, alpha(lc, .35f * tw), {128, 128});
        quad(lights, p, 2.5f + hash2(i, 9) * 2, alpha(lc, tw), {128, 128});
      }
      drawFog(rt, g, 540, 160, 14, .3f, .3f, camX, zoom);
      sf::RenderStates rs; rs.texture = &g.glow; rs.blendMode = sf::BlendAdd; rt.draw(lights, rs);
      drawHills(rt, 2, .4f, 560, 50, I.hillNear, camX, zoom, camY);
      // nearer city lights on the closest hill
      Layer N(.4f, zoom, camX, camY);
      sf::VertexArray near(sf::PrimitiveType::Triangles);
      for (int i = 0; i < 140; i++) {
        float x = hash2(i, 17) * 3600 - 600;
        float y = 560 - hillY(2, x) * 50 + 10 + hash2(i, 18) * 40;
        V2 p = N.scr(x, y);
        if (p.x < -20 || p.x > W + 20) continue;
        quad(near, p, 5 + hash2(i, 19) * 6, alpha(sf::Color(255, 190, 110), .7f + .3f * std::sin(time_ * 1.5f + i)), {128, 128});
      }
      rt.draw(near, rs);
      break;
    }
    case StageId::Nyungwe: {
      for (int layer = 1; layer <= 3; layer++) {
        float f = .2f + layer * .15f;
        Layer L(f, zoom, camX, camY);
        sf::Color c = mix(I.hillFar, I.hillNear, layer / 3.f);
        drawHills(rt, layer, f, 470 + layer * 30, 40, c, camX, zoom, camY);
        for (int i = -6; i < 40; i++) {
          float x = i * (110.f - layer * 18) + hash2(i, layer) * 60;
          V2 p = L.scr(x, 470 + layer * 30 - hillY(layer, x) * 40 + 20);
          if (p.x < -150 || p.x > W + 150) continue;
          float h = (130 + hash2(i, layer + 9) * 120) * L.zl * (0.6f + layer * .25f);
          if (layer == 1) tree(rt, p, h, L.zl * (.6f + layer * .25f), c, std::sin(time_ * .8f + i) * 3);
          else if (i % 4 == layer % 4 && layer == 3)   // glowing fractal trees, the magic of Nyungwe
            drawTree(rt, trees_[size_t(i + layer) % 6], p, L.zl * (.9f + layer * .35f) * (.8f + hash2(i, 3) * .5f),
                     std::sin(time_ * .7f + i) * 1.5f, sf::Color::White, true);
        }
        if (layer == 2) {  // canopy walkway
          V2 a = L.scr(900, 330), b = L.scr(1500, 330);
          sf::VertexArray rope(sf::PrimitiveType::LineStrip);
          sf::VertexArray rails(sf::PrimitiveType::Lines);
          for (int k = 0; k <= 30; k++) {
            float t = k / 30.f; V2 p = lerp(a, b, t) + V2{0, std::sin(t * PI) * 60 * L.zl};
            rope.append({p, c});
            if (k % 2 == 0) { rails.append({p, c}); rails.append({p - V2{0, 26 * L.zl}, c}); }
          }
          rt.draw(rope); rt.draw(rails);
          sf::VertexArray top(sf::PrimitiveType::LineStrip);
          for (int k = 0; k <= 30; k++) { float t = k / 30.f; top.append({lerp(a, b, t) + V2{0, std::sin(t * PI) * 60 * L.zl - 26 * L.zl}, c}); }
          rt.draw(top);
        }
        drawFog(rt, g, 520 + layer * 30, 150, 8.f + layer * 5, f, .5f, camX, zoom);
      }
      // god rays
      sf::VertexArray rays(sf::PrimitiveType::Triangles);
      for (int i = 0; i < 6; i++) {
        float x = 200 + i * 190 - camX * .05f + std::sin(time_ * .2f + i) * 30;
        float a = (.07f + .04f * std::sin(time_ * .5f + i * 1.7f));
        sf::Color c0 = alpha(sf::Color(255, 250, 220), a), c1 = alpha(sf::Color(255, 250, 220), 0);
        rays.append({{x, -10}, c0}); rays.append({{x + 70, -10}, c0}); rays.append({{x + 330, H}, c1});
        rays.append({{x, -10}, c0}); rays.append({{x + 330, H}, c1}); rays.append({{x + 220, H}, c1});
      }
      rt.draw(rays, sf::BlendAdd);
      break;
    }
    case StageId::Kivu: {
      // islands + water
      drawHills(rt, 1, .18f, 440, 30, mix(I.hillFar, I.hillNear, .4f), camX, zoom, camY);
      float horizon = (450 - lerp(H / 2, camY, .2f)) * lerp(1, zoom, .2f) + H / 2;
      sf::VertexArray water(sf::PrimitiveType::TriangleStrip);
      water.append({{0, horizon}, mix(I.skyBottom, I.hillFar, .3f)}); water.append({{W, horizon}, mix(I.skyBottom, I.hillFar, .3f)});
      water.append({{0, H}, sf::Color(30, 20, 46)}); water.append({{W, H}, sf::Color(30, 20, 46)});
      rt.draw(water);
      float sunX = I.sunPos.x - (camX - 1200) * .04f;
      sf::VertexArray shim(sf::PrimitiveType::Triangles);
      for (int i = 0; i < 70; i++) {
        float y = horizon + 4 + i * 4.f;
        float w = (14 + i * 3.f) * (.5f + .5f * std::sin(time_ * 2.3f + i * 1.7f));
        float x = sunX + std::sin(i * 3.1f + time_) * (8 + i);
        sf::Color c = alpha(I.sun, .5f * (1 - i / 70.f));
        shim.append({{x - w, y}, c}); shim.append({{x + w, y}, c}); shim.append({{x + w, y + 1.5f}, c});
        shim.append({{x - w, y}, c}); shim.append({{x + w, y + 1.5f}, c}); shim.append({{x - w, y + 1.5f}, c});
      }
      rt.draw(shim, sf::BlendAdd);
      // fishermen's boats with their long arched poles
      Layer L(.35f, zoom, camX, camY);
      for (int b = 0; b < 3; b++) {
        float bx = 500 + b * 520 + std::sin(time_ * .1f + b) * 40;
        V2 p = L.scr(bx, 500 + b * 14.f); p.y += std::sin(time_ * 1.4f + b) * 3;
        float s = L.zl * (.8f + b * .1f);
        sf::Color c(26, 14, 28);
        for (int h = -1; h <= 1; h++) {
          sf::ConvexShape hull(4);
          hull.setPoint(0, p + V2{-70 * s, h * 7 * s}); hull.setPoint(1, p + V2{70 * s, h * 7 * s});
          hull.setPoint(2, p + V2{55 * s, h * 7 * s + 9 * s}); hull.setPoint(3, p + V2{-55 * s, h * 7 * s + 9 * s});
          hull.setFillColor(c); rt.draw(hull);
        }
        sf::VertexArray poles(sf::PrimitiveType::Lines);
        for (int k = -1; k <= 1; k += 2)
          for (int q = 0; q < 2; q++) {
            V2 a0 = p + V2{k * 30 * s, -2 * s}, a1 = p + V2{k * (150 + q * 30) * s, -(90 + q * 40) * s};
            poles.append({a0, c}); poles.append({a1, c});
          }
        rt.draw(poles);
        sf::CircleShape fisher(5 * s); fisher.setOrigin({5 * s, 5 * s}); fisher.setPosition(p + V2{0, -16 * s}); fisher.setFillColor(c); rt.draw(fisher);
        sf::RectangleShape body({7 * s, 14 * s}); body.setOrigin({3.5f * s, 0}); body.setPosition(p + V2{0, -12 * s}); body.setFillColor(c); rt.draw(body);
      }
      drawFog(rt, g, 500, 120, 12, .3f, .35f, camX, zoom);
      break;
    }
    case StageId::Nyanza: {
      drawHills(rt, 1, .22f, 470, 60, mix(I.hillFar, I.hillNear, .4f), camX, zoom, camY);
      Layer L(.4f, zoom, camX, camY);
      sf::Color c = mix(I.hillFar, I.hillNear, .7f);
      drawHills(rt, 2, .4f, 520, 30, c, camX, zoom, camY);
      // royal palace: beehive dome with a spire, plus smaller huts and a fence
      auto hut = [&](float x, float y, float sc) {
        V2 p = L.scr(x, y); float s = sc * L.zl;
        sf::ConvexShape dome(24);
        for (int i = 0; i < 24; i++) {
          float t = PI * i / 23.f;
          float rx = 90 * s, ry = 110 * s;
          dome.setPoint(i, p + V2{-std::cos(t) * rx, -std::sin(t) * ry * (1 + .25f * std::sin(t))});
        }
        dome.setFillColor(c); rt.draw(dome);
        sf::RectangleShape sp({4 * s, 46 * s}); sp.setOrigin({2 * s, 46 * s}); sp.setPosition(p + V2{0, -128 * s}); sp.setFillColor(c); rt.draw(sp);
        sf::RectangleShape door({26 * s, 34 * s}); door.setOrigin({13 * s, 34 * s}); door.setPosition(p); door.setFillColor(mix(c, sf::Color::Black, .5f)); rt.draw(door);
      };
      hut(1150, 560, 1.2f); hut(860, 565, .6f); hut(1450, 565, .7f);
      sf::VertexArray fence(sf::PrimitiveType::Lines);
      for (int i = 0; i < 120; i++) { V2 p = L.scr(700 + i * 8.f, 568); fence.append({p, c}); fence.append({p - V2{0, 22 * L.zl}, c}); }
      rt.draw(fence);
      drawFog(rt, g, 560, 140, 9, .4f, .4f, camX, zoom);
      // Inyambo cattle with their great lyre-shaped horns
      Layer C(.6f, zoom, camX, camY);
      sf::Color cc = mix(c, I.hillNear, .6f);
      for (int k = 0; k < 3; k++) {
        V2 p = C.scr(500 + k * 700.f, 590); float s = C.zl * .9f; int dir = k % 2 ? -1 : 1;
        float graze = std::sin(time_ * .7f + k) * .5f + .5f;
        sf::CircleShape body(1); body.setScale({46 * s, 20 * s}); body.setOrigin({1, 1}); body.setPosition(p); body.setFillColor(cc); rt.draw(body);
        for (int l = 0; l < 4; l++) {
          sf::RectangleShape leg({5 * s, 30 * s}); leg.setPosition(p + V2{(-34 + l * 20.f) * s, 8 * s}); leg.setFillColor(cc); rt.draw(leg);
        }
        V2 head = p + V2{dir * 52 * s, (-14 + graze * 26) * s};
        sf::CircleShape hd(1); hd.setScale({16 * s, 9 * s}); hd.setOrigin({1, 1}); hd.setPosition(head); hd.setRotation(sf::degrees(dir * (30 + graze * 30))); hd.setFillColor(cc); rt.draw(hd);
        sf::VertexArray horn(sf::PrimitiveType::TriangleStrip);
        for (int side = -1; side <= 1; side += 2) {
          horn.clear();
          for (int i = 0; i <= 12; i++) {
            float t = i / 12.f;
            V2 q = head + V2{side * std::sin(t * 2.2f) * 34 * s - dir * 6 * s, -t * 58 * s};
            float w = (1 - t) * 3.5f * s + .6f;
            horn.append({q + V2{-w, 0}, cc}); horn.append({q + V2{w, 0}, cc});
          }
          rt.draw(horn);
        }
      }
      break;
    }
    case StageId::Kalisimbi: {
      drawHills(rt, 1, .25f, 500, 70, mix(I.hillFar, I.hillNear, .5f), camX, zoom, camY);
      drawFog(rt, g, 540, 160, 18, .3f, .5f, camX, zoom);
      drawHills(rt, 2, .45f, 560, 40, I.hillNear, camX, zoom, camY);
      // jagged rocks
      Layer L(.6f, zoom, camX, camY);
      for (int i = 0; i < 18; i++) {
        V2 p = L.scr(i * 190.f - 400, 600); float s = L.zl * (.6f + hash2(i, 3));
        sf::ConvexShape r(3); r.setPoint(0, p + V2{-30 * s, 0}); r.setPoint(1, p + V2{(hash2(i, 4) - .5f) * 30 * s, -90 * s}); r.setPoint(2, p + V2{34 * s, 0});
        r.setFillColor(sf::Color(26, 10, 16)); rt.draw(r);
      }
      if (lightning > .3f) {  // lightning bolt
        sf::VertexArray bolt(sf::PrimitiveType::LineStrip);
        V2 p{300 + hash2(int(nextBolt_ * 10), 1) * 700, 0};
        for (int k = 0; k < 14; k++) { bolt.append({p, alpha(sf::Color(255, 230, 255), lightning)}); p += V2{rnd(-30, 30), 30}; }
        rt.draw(bolt, sf::BlendAdd);
      }
      break;
    }
  }
  if (id != StageId::Nyungwe) {
    Layer T(.55f, zoom, camX, camY);
    for (int i = 0; i < 9; i++) {
      float x = i * 420.f - 300 + hash2(i, 77) * 200;
      V2 p = T.scr(x, 585 - hillY(2, x) * 20.f);
      if (p.x < -300 || p.x > W + 300) continue;
      bool glow = id == StageId::Kalisimbi || id == StageId::Kigali || i % 3 == 0;
      if (i % 2 == 1 && !glow) continue;
      drawTree(rt, trees_[glow ? size_t(i) % 6 : 6 + size_t(i) % 3], p, T.zl * (.45f + hash2(i, 78) * .3f), std::sin(time_ * .6f + i) * 1.2f,
               sf::Color::White, glow);
    }
  }
  drawFog(rt, g, 600, 130, 22, .7f, .4f, camX, zoom);
}

void Stage::drawGround(sf::RenderTarget& rt, const Gfx& g) const {
  const StageInfo& I = *info_;
  sf::VertexArray gr(sf::PrimitiveType::TriangleStrip);
  float L = left - 900, R = right + 900;
  gr.append({{L, GROUND_Y - 4}, mix(I.ground, I.hillNear, .35f)}); gr.append({{R, GROUND_Y - 4}, mix(I.ground, I.hillNear, .35f)});
  gr.append({{L, GROUND_Y + 40}, I.ground}); gr.append({{R, GROUND_Y + 40}, I.ground});
  gr.append({{L, H + 400}, I.ground}); gr.append({{R, H + 400}, I.ground});
  rt.draw(gr);
  // grass / ash tufts along the edge
  sf::VertexArray tufts(sf::PrimitiveType::Triangles);
  sf::Color c = id == StageId::Kalisimbi ? sf::Color(30, 12, 14) : mix(I.ground, I.hillNear, .5f);
  for (int i = 0; i < 700; i++) {
    float x = L + i * 6.f + hash2(i, 11) * 5;
    float h = 6 + hash2(i, 12) * (id == StageId::Kalisimbi ? 5 : 16);
    float sway = std::sin(time_ * 2 + x * .02f) * 2;
    tufts.append({{x - 2, GROUND_Y}, c}); tufts.append({{x + 2, GROUND_Y}, c}); tufts.append({{x + sway, GROUND_Y - h}, c});
  }
  rt.draw(tufts);
  ambient.draw(rt, g);
}

void Stage::drawFront(sf::RenderTarget& rt, const Gfx& g, float camX, float zoom) const {
  for (auto& l : painted_) if (l.front) drawPainted(rt, l, camX, zoom);
  // low drifting fog in front of the fighters - this is the soul of IGIHU
  drawFog(rt, g, 655, 150, 40, 1.15f, .55f, camX, zoom);
  drawFog(rt, g, 700, 120, -26, 1.3f, .4f, camX, zoom);
  // foreground silhouettes at the very bottom
  Layer L(1.5f, zoom, camX, H / 2);
  sf::Color c(4, 4, 6);
  for (int i = -10; i < 30; i++) {
    float x = i * 260.f + hash2(i, 21) * 120;
    V2 p = L.scr(x, 780);
    if (p.x < -200 || p.x > W + 200) continue;
    float s = L.zl * (.8f + hash2(i, 22) * .6f);
    if (id == StageId::Nyungwe || id == StageId::Kivu) {  // ferns / banana leaves
      for (int k = 0; k < 5; k++) {
        float a = -PI / 2 + (k - 2) * .45f + std::sin(time_ * 1.2f + i + k) * .05f;
        V2 tip = p + V2{std::cos(a), std::sin(a)} * 120.f * s;
        sf::ConvexShape leaf(4);
        V2 d = norm(tip - p), n{-d.y, d.x};
        leaf.setPoint(0, p); leaf.setPoint(1, lerp(p, tip, .5f) + n * 14.f * s); leaf.setPoint(2, tip); leaf.setPoint(3, lerp(p, tip, .5f) - n * 14.f * s);
        leaf.setFillColor(c); rt.draw(leaf);
      }
    } else {
      sf::ConvexShape rock(5);
      rock.setPoint(0, p + V2{-90 * s, 40}); rock.setPoint(1, p + V2{-60 * s, -40 * s}); rock.setPoint(2, p + V2{0, -60 * s});
      rock.setPoint(3, p + V2{70 * s, -30 * s}); rock.setPoint(4, p + V2{100 * s, 40});
      rock.setFillColor(c); rt.draw(rock);
    }
  }
}

}  // namespace ig
