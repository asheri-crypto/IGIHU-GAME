// IGIHU - procedural Rwandan stages, fog and particles.
#pragma once
#include "Data.hpp"
#include <vector>

namespace ig {

// Generated textures + fonts shared by the whole game.
struct Gfx {
  sf::Texture glow, puff, band;
  sf::Font title, ui, italic;
  bool build();
};

// ---------------------------------------------------------------- particles (object pool)
struct Particle {
  V2 pos, vel; float life = 0, maxLife = 1, size = 3, drag = 0, grav = 0, rot = 0;
  sf::Color color; int kind = 0;  // 0 glow dot, 1 spark streak, 2 ink drop, 3 smoke puff
  bool additive = true;
};

class Particles {
 public:
  Particles() { pool_.resize(3000); }
  Particle& spawn();
  void update(float dt);
  void draw(sf::RenderTarget& rt, const Gfx& g) const;
  void clear() { for (auto& p : pool_) p.life = 0; }
  // presets
  void sparks(V2 at, int dir, sf::Color c, int n, float power = 1.f);
  void ink(V2 at, int dir, int n);
  void dust(V2 at, int n);
  void burst(V2 at, sf::Color c, int n, float speed);
 private:
  std::vector<Particle> pool_;
  size_t next_ = 0;
};


// Recursive fractal tree: each branch splits into two shorter branches rotated by +/- angle,
// until branches are shorter than a few pixels. Built once into vertex arrays, drawn every frame.
struct FractalTree {
  sf::VertexArray twigs{sf::PrimitiveType::Lines};      // thin glowing branches
  sf::VertexArray limbs{sf::PrimitiveType::Triangles};  // thick trunk and big branches
  void build(float trunkLen, float angleDeg, uint32_t seed, sf::Color base, sf::Color tip, sf::Color bark);
 private:
  void branch(V2 a, V2 b, float angle, int depth, float len0, std::mt19937& g, sf::Color base, sf::Color tip, sf::Color bark);
};

struct StageInfo {
  const char* name; const char* kin;
  sf::Color skyTop, skyBottom, fog, hillNear, hillFar, sun, ground;
  V2 sunPos; float sunSize;
};
const StageInfo& stageInfo(StageId id);

class Stage {
 public:
  void init(StageId id, const std::string& weather = "");
  void update(float dt);
  // camX = world x at screen centre, zoom >= 1 zooms in
  void drawBack(sf::RenderTarget& rt, const Gfx& g, float camX, float zoom, float camY) const;
  void drawGround(sf::RenderTarget& rt, const Gfx& g) const;  // world space
  void drawFront(sf::RenderTarget& rt, const Gfx& g, float camX, float zoom) const;
  float left = 0, right = 2400;
  float lightning = 0;   // flash amount for the volcano stage
  StageId id = StageId::Kigali;
  std::string weather;
  float windGust = 0;   // set by the wind hazard, bends grass and rain
  Particles ambient;
 private:
  float hillY(int layer, float x) const;
 public:
  bool hasPainted() const { return !painted_.empty(); }
 private:
  void drawHills(sf::RenderTarget& rt, int layer, float factor, float base, float amp, sf::Color c, float camX, float zoom, float camY) const;
  void drawFog(sf::RenderTarget& rt, const Gfx& g, float y, float h, float speed, float factor, float a, float camX, float zoom) const;
  float time_ = 0, nextBolt_ = 4;
  std::vector<FractalTree> trees_;
  // Painted parallax layers (assets/backgrounds/<place>/sky|far|mid|near|front.png). Optional.
  struct PaintedLayer { sf::Texture tex; float factor; bool front; };
  std::vector<PaintedLayer> painted_;
  void drawPainted(sf::RenderTarget& rt, const PaintedLayer& l, float camX, float zoom) const;
  void drawTree(sf::RenderTarget& rt, const FractalTree& t, V2 at, float scale, float sway, sf::Color mulCol, bool glow) const;
  const StageInfo* info_ = nullptr;
};

}  // namespace ig
