// IGIHU - shared math helpers, constants and settings.
#pragma once
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <random>
#include <string>

namespace ig {

constexpr float W = 1280.f;  // logical screen width
constexpr float H = 720.f;   // logical screen height
constexpr float GROUND_Y = 610.f;
constexpr float PI = 3.14159265358979f;
constexpr float DEG = PI / 180.f;

using V2 = sf::Vector2f;

inline float clampf(float v, float a, float b) { return std::max(a, std::min(b, v)); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline V2 lerp(V2 a, V2 b, float t) { return a + (b - a) * t; }
inline float len(V2 v) { return std::sqrt(v.x * v.x + v.y * v.y); }
inline V2 norm(V2 v) { float l = len(v); return l > 1e-5f ? v / l : V2{0, 0}; }
inline float easeOut(float t) { t = clampf(t, 0, 1); return 1 - (1 - t) * (1 - t) * (1 - t); }
inline float easeInOut(float t) { t = clampf(t, 0, 1); return t < .5f ? 4 * t * t * t : 1 - std::pow(-2 * t + 2, 3.f) / 2; }
inline float smooth(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }

inline std::mt19937& rng() { static std::mt19937 g{std::random_device{}()}; return g; }
inline float rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng()); }
inline int rndi(int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng()); }

inline sf::Color mix(sf::Color a, sf::Color b, float t) {
  t = clampf(t, 0, 1);
  return sf::Color(std::uint8_t(lerp(a.r, b.r, t)), std::uint8_t(lerp(a.g, b.g, t)),
                   std::uint8_t(lerp(a.b, b.b, t)), std::uint8_t(lerp(a.a, b.a, t)));
}
inline sf::Color alpha(sf::Color c, float a) { c.a = std::uint8_t(clampf(a, 0, 1) * 255); return c; }

// Distance from point p to segment ab (used for capsule hit tests).
inline float distSeg(V2 p, V2 a, V2 b) {
  V2 ab = b - a; float l2 = ab.x * ab.x + ab.y * ab.y;
  float t = l2 > 0 ? clampf(((p - a).x * ab.x + (p - a).y * ab.y) / l2, 0, 1) : 0;
  return len(p - (a + ab * t));
}

// ---------------------------------------------------------------- Settings
struct Settings {
  int master = 90, music = 75, sfx = 85;
  int resolution = 0;      // index into kResolutions
  bool fullscreen = false;
  bool vsync = false;      // off by default: steady 60 fps limiter works everywhere
  bool shake = true;
  int difficulty = 1;      // 0 easy, 1 normal, 2 hard
  int textSpeed = 1;       // 0 slow, 1 normal, 2 fast
  int unlocked = 1;        // levels unlocked (1..20); 21 = all twenty defeated
  int drums = 0;           // drum pieces restored (0..5)
  int hero = 0;            // last chosen hero
  bool prologueSeen = false;
  bool painted = true;     // characters drawn from the poster artwork (false = animated cut-out)
  bool msaa = false;       // false = FXAA in shader (fast), true = 4x MSAA

  void load(const std::string& path) {
    std::ifstream f(path); std::string k; int v;
    while (f >> k >> v) {
      if (k == "master") master = v; else if (k == "music") music = v; else if (k == "sfx") sfx = v;
      else if (k == "resolution") resolution = v; else if (k == "fullscreen") fullscreen = v;
      else if (k == "vsync") vsync = v; else if (k == "shake") shake = v;
      else if (k == "difficulty") difficulty = v; else if (k == "textSpeed") textSpeed = v;
      else if (k == "unlocked") unlocked = v; else if (k == "msaa") msaa = v;
      else if (k == "drums") drums = v; else if (k == "hero") hero = v; else if (k == "prologue") prologueSeen = v; else if (k == "painted") painted = v;
    }
    master = std::clamp(master, 0, 100); music = std::clamp(music, 0, 100); sfx = std::clamp(sfx, 0, 100);
    difficulty = std::clamp(difficulty, 0, 2); textSpeed = std::clamp(textSpeed, 0, 2);
    unlocked = std::clamp(unlocked, 1, 21); drums = std::clamp(drums, 0, 5); hero = std::clamp(hero, 0, 1);
  }
  void save(const std::string& path) const {
    std::ofstream f(path);
    f << "master " << master << "\nmusic " << music << "\nsfx " << sfx << "\nresolution " << resolution
      << "\nfullscreen " << fullscreen << "\nvsync " << vsync << "\nshake " << shake
      << "\ndifficulty " << difficulty << "\ntextSpeed " << textSpeed << "\nunlocked " << unlocked << "\nmsaa " << msaa << "\ndrums " << drums << "\nhero " << hero << "\nprologue " << prologueSeen << "\npainted " << painted << "\n";
  }
};

struct Resolution { unsigned w, h; const char* name; };
inline const Resolution kResolutions[] = {
  {1280, 720, "1280 x 720"}, {1366, 768, "1366 x 768"}, {1600, 900, "1600 x 900"},
  {1920, 1080, "1920 x 1080"}, {960, 540, "960 x 540"},
};
constexpr int kNumResolutions = 5;

}  // namespace ig
