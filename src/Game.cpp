// IGIHU - core: window, input, mode dispatch, UI helpers and the cinematic render pipeline.
#include "Game.hpp"
#include "Json.hpp"
#include <cstdlib>
#include <filesystem>
#include <sstream>

namespace ig {

// Post-processing shader (embedded GLSL): dynamic 2D point lights, FXAA, bloom,
// chromatic aberration on impact, heat haze, slow-motion grade, vignette, film grain.
static const char* kPostShader = R"(
uniform sampler2D tex;
uniform float time;
uniform float aberr;
uniform float flash;
uniform vec2 res;
uniform float fxaaOn;
uniform float ambient;
uniform vec3 ambientCol;
uniform vec4 lights[10];
uniform vec4 lightCols[10];
uniform float desat;
uniform float haze;
uniform float oldFilm;
const vec3 LUMA = vec3(0.299, 0.587, 0.114);
vec3 fxaa(vec2 uv, vec2 px) {
  vec3 nw = texture2D(tex, uv + vec2(-1.0, -1.0) * px).rgb;
  vec3 ne = texture2D(tex, uv + vec2(1.0, -1.0) * px).rgb;
  vec3 sw = texture2D(tex, uv + vec2(-1.0, 1.0) * px).rgb;
  vec3 se = texture2D(tex, uv + vec2(1.0, 1.0) * px).rgb;
  vec3 m = texture2D(tex, uv).rgb;
  float lnw = dot(nw, LUMA), lne = dot(ne, LUMA), lsw = dot(sw, LUMA), lse = dot(se, LUMA), lm = dot(m, LUMA);
  float lmin = min(lm, min(min(lnw, lne), min(lsw, lse)));
  float lmax = max(lm, max(max(lnw, lne), max(lsw, lse)));
  if (lmax - lmin < 0.04) return m;
  vec2 dir = vec2(-((lnw + lne) - (lsw + lse)), (lnw + lsw) - (lne + lse));
  float red = max((lnw + lne + lsw + lse) * 0.03125, 0.0078125);
  float rcp = 1.0 / (min(abs(dir.x), abs(dir.y)) + red);
  dir = clamp(dir * rcp, vec2(-8.0), vec2(8.0)) * px;
  vec3 a = 0.5 * (texture2D(tex, uv + dir * (-1.0 / 6.0)).rgb + texture2D(tex, uv + dir * (1.0 / 6.0)).rgb);
  vec3 b = a * 0.5 + 0.25 * (texture2D(tex, uv - dir * 0.5).rgb + texture2D(tex, uv + dir * 0.5).rgb);
  float lb = dot(b, LUMA);
  return (lb < lmin || lb > lmax) ? a : b;
}
void main() {
  vec2 uv = gl_TexCoord[0].xy;
  vec2 sp = vec2(uv.x, 1.0 - uv.y) * vec2(1280.0, 720.0);   // logical screen position
  if (haze > 0.0) uv.x += sin(uv.y * 90.0 + time * 4.0) * 0.0016 * haze * smoothstep(0.55, 0.0, uv.y);
  vec2 c = uv - 0.5;
  float d = length(c);
  vec2 px = 1.0 / res;
  vec3 col = fxaaOn > 0.5 ? fxaa(uv, px) : texture2D(tex, uv).rgb;
  if (aberr > 0.002) {
    vec2 off = c * aberr * (0.4 + d);
    float k = clamp(aberr * 60.0, 0.0, 1.0);
    col.r = mix(col.r, texture2D(tex, uv + off).r, k);
    col.b = mix(col.b, texture2D(tex, uv - off).b, k);
  }
  // dynamic lights
  vec3 light = ambientCol * ambient;
  for (int i = 0; i < 10; i++) {
    vec2 dv = sp - lights[i].xy;
    float f = clamp(1.0 - dot(dv, dv) / (lights[i].z * lights[i].z), 0.0, 1.0);
    light += lightCols[i].rgb * lights[i].w * f * f;
  }
  col *= min(light, vec3(1.8));
  vec3 bloom = vec3(0.0);
  for (int i = 0; i < 12; i++) {
    float a = float(i) * 0.5236;
    vec2 o = vec2(cos(a), sin(a)) * px * (6.0 + 6.0 * mod(float(i), 2.0));
    bloom += max(texture2D(tex, uv + o).rgb - 0.62, 0.0);
  }
  col += bloom * 0.28;
  float l = dot(col, LUMA);
  col = mix(col * vec3(0.93, 0.99, 1.06), col * vec3(1.05, 1.0, 0.94), smoothstep(0.2, 0.8, l));
  col = mix(col, vec3(l) * vec3(0.8, 0.95, 1.25), desat);
  col = (col - 0.5) * 1.07 + 0.5;
  if (oldFilm > 0.0) {   // nostalgic old-film look: sepia, flicker, scratches and dust
    vec3 sep = vec3(dot(col, vec3(0.393, 0.769, 0.189)), dot(col, vec3(0.349, 0.686, 0.168)), dot(col, vec3(0.272, 0.534, 0.131)));
    float fl = 0.93 + 0.07 * sin(time * 37.0) * sin(time * 13.0);
    float sx = floor(uv.x * 420.0), ft = floor(time * 16.0);
    float scratch = step(0.9975, fract(sin(sx * 12.9898 + ft * 78.233) * 43758.5453));
    vec2 cell = floor(uv * res / 3.0);
    float dust = step(0.99965, fract(sin(dot(cell + ft, vec2(127.1, 311.7))) * 43758.5453));
    col = mix(col, sep * fl, oldFilm);
    col += vec3(scratch * 0.22 - dust * 0.5) * oldFilm;
  }
  col *= 1.0 - (0.55 + 0.25 * oldFilm) * smoothstep(0.38, 0.9, d);
  float n = fract(sin(dot(uv * res + vec2(time * 61.0, time * 17.0), vec2(12.9898, 78.233))) * 43758.5453);
  col += (n - 0.5) * 0.035;
  col = mix(col, vec3(1.0), flash);
  gl_FragColor = vec4(col, 1.0);
}
)";

// ================================================================== setup
Game::Game() {
  settings_.load(settingsPath_);
  applyVideo();
  if (!gfx_.build()) throw std::runtime_error("Could not load assets/ (fonts). Run the game from its folder.");
  std::string err;
  if (!data_.load("assets/data/game.json", err)) throw std::runtime_error("game.json: " + err);
  loadPortraits();
  shaderOk_ = sf::Shader::isAvailable() && post_.loadFromMemory(kPostShader, sf::Shader::Type::Fragment);
  audio_.setVolumes(settings_.master, settings_.music, settings_.sfx);
  audio_.startGeneration();
  menuStage_.init(StageId::Kigali);
  menuHeroA_ = Fighter(&data_.heroes[0], 1200, -1, 0);
  menuHeroB_ = Fighter(&data_.heroes[1], 1100, -1, 0);
  menuHeroA_.setPoseOverride(&namedPose(PoseName::Look), "look");
  menuHeroB_.setPoseOverride(&namedPose(PoseName::Stand), "stand");
  hero_ = settings_.hero; heroSel_ = hero_;
  // Intore dancers (traditional Rwandan warrior dance) for celebrations: long white headdress, beads, spear
  intoreDef_.id = "intore"; intoreDef_.name = "INTORE"; intoreDef_.portrait = "";
  intoreDef_.rim = sf::Color(255, 220, 150);
  Look& il = intoreDef_.look;
  il.skin = sf::Color(70, 44, 30); il.hair = Hair::Long; il.hairCol = sf::Color(236, 232, 220); il.hairLen = 1.4f;
  il.outfit = Outfit::Tunic; il.coat = sf::Color(150, 110, 60); il.coat2 = sf::Color(230, 220, 200); il.trim = sf::Color(200, 40, 40);
  il.pants = sf::Color(200, 160, 90); il.boots = sf::Color(60, 40, 28); il.beads = true; il.weapon = Weapon::Spear;
  intoreDef_.build.s = 1.15f;
  for (int i = 0; i < 5; i++) intore_.emplace_back(&intoreDef_, 0, i % 2 ? -1 : 1, 0);
  if (const char* t = std::getenv("IGIHU_TEST")) test_ = t;
  if (const char* d = std::getenv("IGIHU_SHOTS")) shotDir_ = d;
}

void Game::loadPortraits() {}

// Portraits are not images: each one is rendered once from the character's own C++ model.
const sf::Texture* Game::portrait(const std::string& id) {
  auto it = busts_.find(id);
  if (it != busts_.end()) return &it->second;
  const FighterDef* d = data_.byId(id);
  if (!d) return nullptr;
  sf::RenderTexture r;
  if (!r.resize({340, 440})) return nullptr;
  r.setSmooth(true);
  // studio backdrop: dark gradient with a soft glow in the character's colour
  sf::VertexArray bg(sf::PrimitiveType::TriangleStrip);
  bg.append({{0, 0}, sf::Color(30, 28, 40)}); bg.append({{340, 0}, sf::Color(30, 28, 40)});
  bg.append({{0, 440}, sf::Color(8, 8, 12)}); bg.append({{340, 440}, sf::Color(8, 8, 12)});
  r.draw(bg);
  sf::Sprite g(gfx_.glow); g.setOrigin({64, 64}); g.setScale({3.6f, 3.6f}); g.setPosition({170, 170});
  g.setColor(alpha(d->rim, .35f)); r.draw(g, sf::BlendAdd);
  Fighter f(d, 0, d->hero ? 1 : -1, 0);
  Fighter dummy(d, 400, -1, 1);
  f.setPoseOverride(&namedPose(PoseName::Stand), "stand");
  Intent none;
  for (int i = 0; i < 40; i++) f.update(1.f / 30.f, none, dummy, audio_, hits_, spawns_, -9999, 9999);
  V2 head = f.j.head;
  if (!test_.empty()) std::fprintf(stderr, "portrait %s head %.1f %.1f rig %d\n", id.c_str(), head.x, head.y, int(f.hasRig()));
  float zoom = 2.5f * 1.32f / d->build.s;
  r.setView(sf::View(head + V2{-4.f * f.facing, 40.f / zoom * 1.3f}, V2{340.f / zoom, 440.f / zoom}));
  f.draw(r, gfx_.glow, 0, sf::Color(240, 236, 232));
  r.display();
  busts_[id] = r.getTexture();
  busts_[id].setSmooth(true);
  return &busts_[id];
}

void Game::applyVideo() {
  sf::ContextSettings cs; cs.antiAliasingLevel = 4;
  const Resolution& r = kResolutions[std::clamp(settings_.resolution, 0, kNumResolutions - 1)];
  if (settings_.fullscreen)
    window_.create(sf::VideoMode::getDesktopMode(), "IGIHU", sf::Style::Default, sf::State::Fullscreen, cs);
  else
    window_.create(sf::VideoMode({r.w, r.h}), "IGIHU - Two Hearts, Twenty Shadows", sf::Style::Titlebar | sf::Style::Close | sf::Style::Resize, sf::State::Windowed, cs);
  window_.setVerticalSyncEnabled(settings_.vsync);
  window_.setFramerateLimit(settings_.vsync ? 0 : 60);
  window_.setKeyRepeatEnabled(false);
  resizeTarget();
}

void Game::resizeTarget() {
  auto ws = window_.getSize();
  window_.setView(sf::View(sf::FloatRect({0, 0}, {float(ws.x), float(ws.y)})));
  float sc = std::min(ws.x / W, ws.y / H);
  sf::Vector2u sz{std::max(1u, unsigned(W * sc)), std::max(1u, unsigned(H * sc))};
  rtOffset_ = {(ws.x - sz.x) / 2.f, (ws.y - sz.y) / 2.f};
  pixelScale_ = sc;
  if (!rt_ || sz != rtSize_ || rtAA_ != settings_.msaa) {
    rtAA_ = settings_.msaa;
    // FXAA mode: single-sample buffer, edges smoothed in the post shader (fast on integrated GPUs).
    sf::ContextSettings cs; cs.antiAliasingLevel = settings_.msaa ? 4u : 1u;
    rt_.emplace();
    if (!rt_->resize(sz, cs)) (void)rt_->resize(sz);
    rt_->setSmooth(true);
    rtSize_ = sz;
  }
}

V2 Game::mouseLogical() const {
  auto m = sf::Mouse::getPosition(window_);
  return {(m.x - rtOffset_.x) / pixelScale_, (m.y - rtOffset_.y) / pixelScale_};
}

void Game::run() {
  sf::Clock clock;
  while (window_.isOpen() && !quit_) {
    float raw = clock.restart().asSeconds();
    float dt = std::min(raw, 1.f / 20.f);
    if (!test_.empty()) {
      static float acc = 0; static int frames = 0; acc += raw; frames++;
      if (acc > 3.f) { std::fprintf(stderr, "fps %.1f mode %d\n", frames / acc, int(mode_)); acc = 0; frames = 0; }
    }
    handleEvents();
    update(dt);
    render();
  }
  settings_.save(settingsPath_);
}

void Game::handleEvents() {
  pressed_.clear(); click_ = false; mouseMoved_ = false;
  while (const std::optional ev = window_.pollEvent()) {
    if (ev->is<sf::Event::Closed>()) quit_ = true;
    else if (ev->is<sf::Event::Resized>()) resizeTarget();
    else if (const auto* k = ev->getIf<sf::Event::KeyPressed>()) {
      pressed_.push_back(k->code);
      if (k->code == sf::Keyboard::Key::F11) { settings_.fullscreen = !settings_.fullscreen; applyVideo(); }
    } else if (const auto* mb = ev->getIf<sf::Event::MouseButtonPressed>()) {
      if (mb->button == sf::Mouse::Button::Left) click_ = true;
    } else if (ev->is<sf::Event::MouseMoved>()) mouseMoved_ = true;
  }
}

bool Game::pressed(sf::Keyboard::Key k) const { return std::find(pressed_.begin(), pressed_.end(), k) != pressed_.end(); }
bool Game::confirm() const { return pressed(sf::Keyboard::Key::Enter) || pressed(sf::Keyboard::Key::Space); }
bool Game::back() const { return pressed(sf::Keyboard::Key::Escape) || pressed(sf::Keyboard::Key::Backspace); }
void Game::setMode(Mode m) { mode_ = m; modeT_ = 0; fade_ = std::max(fade_, .6f); }

// ================================================================== update
void Game::update(float dt) {
  time_ += dt; modeT_ += dt;
  fade_ = std::max(0.f, fade_ - dt * 1.6f);
  audio_.setVolumes(settings_.master, settings_.music, settings_.sfx);
  audio_.update(dt);
  Intent none;
  switch (mode_) {
    case Mode::Loading:
      menuStage_.update(dt);
      if (audio_.finalize() && modeT_ > 1.f) {
        audio_.setAmbience(true, false);
        setMode(test_.empty() ? Mode::Intro : Mode::Title); fade_ = 1;
        if (!test_.empty()) audio_.playMusic(Track::Menu, 3.f);
        int lv = std::getenv("IGIHU_LEVEL") ? std::atoi(std::getenv("IGIHU_LEVEL")) : 0;
        if (test_ == "fight") { level_ = lv; hero_ = std::getenv("IGIHU_HERO") ? std::atoi(std::getenv("IGIHU_HERO")) : 0; startFight(); }
        else if (test_ == "story") { level_ = lv; storyMixed_ = true; startStory(data_.prologue, [this] { setMode(Mode::Map); }); }
        else if (test_ == "level") { level_ = lv; beginLevel(lv); }
        else if (test_ == "map") { settings_.unlocked = 9; setMode(Mode::Map); }
        else if (test_ == "menu") setMode(Mode::Menu);
        else if (test_ == "intro") setMode(Mode::Intro);
        else if (test_ == "portrait") {
          for (const char* id : {"lysandros", "keza", "warlord"})
            if (const sf::Texture* t = portrait(id)) (void)t->copyToImage().saveToFile(shotDir_ + "/portrait_" + id + ".png");
          quit_ = true;
        }
        else if (test_ == "studio") { studioClip_ = std::getenv("IGIHU_CLIP") ? std::atoi(std::getenv("IGIHU_CLIP")) : 0; studioClose_ = std::getenv("IGIHU_CLOSE") != nullptr; studioAuto_ = std::getenv("IGIHU_HOLD") == nullptr; setMode(Mode::Studio); }
        else if (test_ == "credits") setMode(Mode::Credits);
        else if (test_ == "select") setMode(Mode::HeroSelect);
        else if (test_ == "codex") { settings_.unlocked = 7; setMode(Mode::Codex); }
        else if (test_ == "rhythm") startRhythm(lv, false);
        else if (test_ == "settings") setMode(Mode::Settings);
        else if (test_ == "howto") setMode(Mode::HowTo);
      }
      break;
    case Mode::Intro: {
      menuStage_.update(dt);
      for (float beat : {.3f, 1.1f, 3.5f, 4.3f, 6.7f, 7.5f}) if (modeT_ >= beat && modeT_ - dt < beat) audio_.play(Sfx::DrumBig, .7f, .9f);
      if (modeT_ >= 8.6f && modeT_ - dt < 8.6f) audio_.play(Sfx::Gong, .9f, .8f);
      if ((modeT_ > 1.f && (!pressed_.empty() || click_)) || modeT_ > 10.5f) {
        if (test_ == "intro") break; audio_.playMusic(Track::Menu, 3.f); setMode(Mode::Title); fade_ = 1; }
      break;
    }
    case Mode::Title:
      menuStage_.update(dt);
      menuHeroA_.update(dt, none, menuHeroB_, audio_, hits_, spawns_, -5000, 5000);
      menuHeroB_.update(dt, none, menuHeroA_, audio_, hits_, spawns_, -5000, 5000);
      if (!pressed_.empty() || click_) { audio_.play(Sfx::Gong, .8f); setMode(Mode::Menu); }
      break;
    case Mode::Menu: updateMenu(dt); locationSounds(dt, StageId::Kigali, false); break;
    case Mode::Studio: updateStudio(dt); break;
    case Mode::Map: updateMap(dt); audio_.setLocation(-1); break;
    case Mode::HeroSelect: updateHeroSelect(dt); break;
    case Mode::Codex: updateCodex(dt); break;
    case Mode::Settings: updateSettings(dt); break;
    case Mode::HowTo: case Mode::Credits:
      menuStage_.update(dt);
      if (back() || confirm() || click_) { audio_.play(Sfx::UiMove); setMode(Mode::Menu); audio_.playMusic(Track::Menu, 2.f); }
      break;
    case Mode::Story: updateStory(dt); locationSounds(dt, storyStage_.id, false); break;
    case Mode::Fight: updateFight(dt); locationSounds(dt, stage_.id, true); break;
    case Mode::Result: {
      stage_.update(dt); fx_.update(dt);
      p1_.update(dt, none, p2_, audio_, hits_, spawns_, stage_.left, stage_.right);
      p2_.update(dt, none, p1_, audio_, hits_, spawns_, stage_.left, stage_.right);
      if (modeT_ < 1.f) break;
      if (won_) {
        if (confirm() || click_ || (!test_.empty() && modeT_ > 2.5f)) { audio_.play(Sfx::UiSelect); afterVictory(); }
      } else {
        std::vector<sf::FloatRect> rects = {sf::FloatRect({W / 2 - 160, 470}, {320, 44}), sf::FloatRect({W / 2 - 160, 520}, {320, 44}),
                                            sf::FloatRect({W / 2 - 160, 570}, {320, 44})};
        int r = menuInput(resultSel_, 3, rects);
        if (!test_.empty() && modeT_ > 2.5f) r = 0;
        if (r == 0) startFight();
        else if (r == 1) { heroSel_ = hero_; retrySelect_ = true; setMode(Mode::HeroSelect); }
        else if (r == 2) { setMode(Mode::Map); audio_.playMusic(Track::Story, 2.f); }
      }
      break;
    }
    case Mode::Rhythm: updateRhythm(dt); locationSounds(dt, menuStage_.id, false); break;
    case Mode::RhythmResult:
      menuStage_.update(dt);
      if (modeT_ > 1.f && (confirm() || click_ || (!test_.empty() && modeT_ > 3.f))) {
        audio_.play(Sfx::UiSelect);
        if (!rhythmPassed_) { startRhythm(rhythmAct_, rhythmReward_); break; }
        if (rhythmReward_ && rhythmAct_ == 4) {
          storyMixed_ = true; startStory(data_.ending, [this] { setMode(Mode::Credits); audio_.playMusic(Track::Story, 2.f); });
        } else { setMode(Mode::Map); audio_.playMusic(Track::Story, 2.f); }
      } else if (modeT_ > 1.f && back()) { setMode(Mode::Map); audio_.playMusic(Track::Story, 2.f); }
      break;
  }
}

int Game::menuInput(int& sel, int count, const std::vector<sf::FloatRect>& rects) {
  using K = sf::Keyboard::Key;
  if (pressed(K::Up) || pressed(K::W)) { sel = (sel + count - 1) % count; audio_.play(Sfx::UiMove, .7f); }
  if (pressed(K::Down) || pressed(K::S)) { sel = (sel + 1) % count; audio_.play(Sfx::UiMove, .7f); }
  V2 m = mouseLogical();
  for (int i = 0; i < int(rects.size()); i++)
    if (rects[i].contains(m)) {
      if (mouseMoved_ && sel != i) { sel = i; audio_.play(Sfx::UiMove, .5f); }
      if (click_) { sel = i; audio_.play(Sfx::UiSelect, .8f); return i; }
    }
  if (confirm()) { audio_.play(Sfx::UiSelect, .8f); return sel; }
  return -1;
}

// ================================================================== UI helpers
// Blackletter capitals are hard to read, so all-caps strings drawn in the gothic title font are title-cased.
static std::string gothicCase(const std::string& in) {
  bool hasLower = false;
  for (char c : in) if (c >= 'a' && c <= 'z') hasLower = true;
  if (hasLower) return in;
  std::string out = in; bool start = true;
  for (size_t i = 0; i < out.size(); i++) {
    char c = out[i];
    bool letter = (c >= 'A' && c <= 'Z');
    if (letter && !start) {
      // keep roman numerals (I, II, IV...) and short all-caps tokens like "K.O."
      size_t j = i; while (j > 0 && out[j - 1] != ' ') j--;
      size_t k = i; while (k < out.size() && out[k] != ' ') k++;
      std::string w = in.substr(j, k - j);
      bool roman = w.find_first_not_of("IVX") == std::string::npos;
      bool dotted = w.find('.') != std::string::npos;
      bool code = w.find_first_of("0123456789") != std::string::npos;   // e.g. Y2A
      if (!roman && !dotted && !code) out[i] = char(c - 'A' + 'a');
    }
    start = !(letter || c == '\'' || (c >= '0' && c <= '9'));
  }
  return out;
}

float Game::text(const std::string& s, const sf::Font& f, float size, V2 pos, sf::Color c, float align, float outline,
                 sf::Color oc, float spacing) {
  float ts = float(rtSize_.y) / H;
  bool gothic = &f == &gfx_.title;
  std::string str = gothic ? gothicCase(s) : s;
  if (gothic) { size *= 1.12f; spacing = std::min(spacing, 1.6f); }
  else size *= 1.14f;
  sf::Text t(f, sf::String::fromUtf8(str.begin(), str.end()), unsigned(size * ts));
  t.setLetterSpacing(spacing);
  t.setFillColor(c);
  if (outline > 0 || gothic) { t.setOutlineThickness(std::max(outline, 1.f) * ts); t.setOutlineColor(alpha(oc, (outline > 0 ? oc.a / 255.f : .6f) * c.a / 255.f)); }
  t.setScale({1 / ts, 1 / ts});
  float w = t.getLocalBounds().size.x / ts;
  t.setPosition({std::round((pos.x - w * align) * ts) / ts, std::round(pos.y * ts) / ts});
  textQueue_.push_back(t);
  return w;
}

void Game::dimAll(sf::Color c) {
  sf::RectangleShape r({W, H}); r.setFillColor(c); rt_->draw(r);
  float k = 1.f - c.a / 255.f * .9f;
  for (auto& t : textQueue_) {
    sf::Color fc = t.getFillColor(); fc.a = std::uint8_t(fc.a * k); t.setFillColor(fc);
    sf::Color oc = t.getOutlineColor(); oc.a = std::uint8_t(oc.a * k); t.setOutlineColor(oc);
  }
}

float Game::textWrapped(const std::string& s, const sf::Font& f, float size, V2 pos, float width, sf::Color c, float lineH, float align) {
  float ts = float(rtSize_.y) / H;
  std::istringstream ss(s); std::string word, line;
  std::vector<std::string> lines;
  sf::Text probe(f, "", unsigned(size * ts * (&f == &gfx_.title ? 1.12f : 1.14f)));
  auto wOf = [&](const std::string& str) { probe.setString(sf::String::fromUtf8(str.begin(), str.end())); return probe.getLocalBounds().size.x / ts; };
  while (ss >> word) {
    std::string cand = line.empty() ? word : line + " " + word;
    if (wOf(cand) > width && !line.empty()) { lines.push_back(line); line = word; } else line = cand;
  }
  if (!line.empty()) lines.push_back(line);
  float y = pos.y;
  for (auto& l : lines) { text(l, f, size, {pos.x, y}, c, align, 1.2f, sf::Color(0, 0, 0, 160)); y += lineH; }
  return y - pos.y;
}

// Decorative band inspired by imigongo, Rwanda's geometric zig-zag art.
void Game::imigongo(float y, float h, sf::Color c, float a, float x0, float x1) {
  sf::VertexArray va(sf::PrimitiveType::Triangles);
  sf::Color col = alpha(c, a), dark = alpha(sf::Color(20, 10, 10), a * .8f);
  for (float x = x0; x < x1; x += h * 2) {
    va.append({{x, y + h}, col}); va.append({{x + h, y}, col}); va.append({{x + h * 2, y + h}, col});
    va.append({{x + h * .6f, y + h}, dark}); va.append({{x + h, y + h * .45f}, dark}); va.append({{x + h * 1.4f, y + h}, dark});
  }
  rt_->draw(va);
}

void Game::panel(sf::FloatRect r, float a, sf::Color border) {
  sf::VertexArray bg(sf::PrimitiveType::TriangleStrip);
  bg.append({r.position, sf::Color(14, 12, 18, std::uint8_t(235 * a))});
  bg.append({r.position + V2{r.size.x, 0}, sf::Color(20, 16, 24, std::uint8_t(235 * a))});
  bg.append({r.position + V2{0, r.size.y}, sf::Color(6, 5, 8, std::uint8_t(245 * a))});
  bg.append({r.position + r.size, sf::Color(10, 8, 12, std::uint8_t(245 * a))});
  rt_->draw(bg);
  sf::RectangleShape fr(r.size - V2{8, 8}); fr.setPosition(r.position + V2{4, 4});
  fr.setFillColor(sf::Color::Transparent); fr.setOutlineThickness(1.2f); fr.setOutlineColor(alpha(border, .7f * a));
  rt_->draw(fr);
  for (V2 c : {r.position + V2{4, 4}, r.position + V2{r.size.x - 4, 4}, r.position + V2{4, r.size.y - 4}, r.position + r.size - V2{4, 4}}) {
    sf::CircleShape d(4, 4); d.setOrigin({4, 4}); d.setPosition(c); d.setFillColor(alpha(border, a)); rt_->draw(d);
  }
}

void Game::portraitAt(const std::string& id, sf::FloatRect r, float a, bool locked, sf::Color frame) {
  const sf::Texture* t = portrait(id);
  if (t) {
    sf::Sprite sp(*t);
    auto ts = t->getSize();
    float sc = std::max(r.size.x / ts.x, r.size.y / ts.y);
    sp.setScale({sc, sc});
    // crop to the rectangle
    float cw = r.size.x / sc, ch = r.size.y / sc;
    sp.setTextureRect(sf::IntRect({int((ts.x - cw) / 2), 0}, {int(cw), int(ch)}));
    sp.setPosition(r.position);
    sp.setColor(locked ? sf::Color(20, 20, 28, std::uint8_t(255 * a)) : sf::Color(255, 255, 255, std::uint8_t(255 * a)));
    rt_->draw(sp);
  }
  sf::RectangleShape fr(r.size); fr.setPosition(r.position);
  fr.setFillColor(t ? sf::Color::Transparent : sf::Color(20, 18, 24, std::uint8_t(220 * a)));
  fr.setOutlineThickness(2.f); fr.setOutlineColor(alpha(frame, a));
  rt_->draw(fr);
  if (locked) text("?", gfx_.title, r.size.y * .3f, r.position + r.size * .5f - V2{0, r.size.y * .2f}, alpha(sf::Color(160, 150, 140), a), .5f);
}

void Game::drawMenuList(const std::vector<std::string>& items, const std::vector<std::string>& gl, int sel, V2 pos, float gap) {
  for (size_t i = 0; i < items.size(); i++) {
    bool s = int(i) == sel;
    float y = pos.y + i * gap;
    if (s) {
      sf::VertexArray hl(sf::PrimitiveType::TriangleStrip);
      sf::Color c = alpha(sf::Color(255, 170, 80), .35f);
      hl.append({{pos.x - 30, y - 6}, c}); hl.append({{pos.x + 440, y - 6}, alpha(c, 0)});
      hl.append({{pos.x - 30, y + gap - 10}, c}); hl.append({{pos.x + 440, y + gap - 10}, alpha(c, 0)});
      rt_->draw(hl);
      sf::RectangleShape bar({4, gap - 4}); bar.setPosition({pos.x - 30, y - 6}); bar.setFillColor(sf::Color(255, 190, 110)); rt_->draw(bar);
    }
    float off = s ? 10.f + 3 * std::sin(time_ * 5) : 0.f;
    float w = text(items[i], gfx_.title, gap * .5f, {pos.x + off, y}, s ? sf::Color::White : sf::Color(200, 196, 190), 0, 1.5f, sf::Color(0, 0, 0, 160), 1.5f);
    if (i < gl.size() && !gl[i].empty())
      text("(" + gl[i] + ")", gfx_.italic, gap * .32f, {pos.x + off + w + 14, y + gap * .18f}, s ? sf::Color(255, 200, 140) : sf::Color(170, 165, 160, 200));
  }
}

// Signature sounds of each place, played at random moments on top of its ambience loop.
void Game::locationSounds(float dt, StageId st, bool inFight) {
  audio_.setLocation(int(st));
  oneShotT_ -= dt;
  if (oneShotT_ > 0) return;
  oneShotT_ = rnd(5.f, 11.f);
  float pan = rnd(-.8f, .8f);
  switch (st) {
    case StageId::Kigali: audio_.play(rnd(0, 1) < .6f ? Sfx::Bark : Sfx::Frog, .35f, rnd(.9f, 1.1f), pan); break;
    case StageId::Nyungwe: audio_.play(rnd(0, 1) < .4f ? Sfx::Owl : rnd(0, 1) < .5f ? Sfx::Frog : Sfx::Bird, .45f, rnd(.9f, 1.1f), pan); break;
    case StageId::Kivu: audio_.play(rnd(0, 1) < .6f ? Sfx::Splash : Sfx::Bird, .4f, rnd(.85f, 1.1f), pan); break;
    case StageId::Nyanza: audio_.play(rnd(0, 1) < .5f ? Sfx::Moo : Sfx::Bird, .35f, rnd(.9f, 1.05f), pan); break;
    case StageId::Kalisimbi:
      audio_.play(Sfx::Eruption, .5f, rnd(.5f, .65f), pan);
      if (inFight) { shake_ = std::max(shake_, 6.f); stage_.lightning = std::max(stage_.lightning, .5f); }
      oneShotT_ = rnd(8.f, 14.f);
      break;
  }
}

void Game::drawBack(const Stage& st, float camX, float zoom, float camY) { st.drawBack(*rt_, gfx_, camX, zoom, camY); }

// ================================================================== rendering
void Game::render() {
  sf::RenderTexture& rt = *rt_;
  rt.setView(sf::View(sf::FloatRect({0, 0}, {W, H})));
  rt.clear(sf::Color::Black);
  lights_.clear(); ambient_ = 1; ambientCol_ = sf::Color::White;
  textQueue_.clear();
  float desat = 0, haze = 0;
  float filmTarget = mode_ == Mode::Intro ? 1.f
                   : (mode_ == Mode::Story && storyMixed_ && lines_.size() == data_.prologue.size() && slideIdx_ <= 4) ? 1.f : 0.f;
  oldFilm_ += (filmTarget - oldFilm_) * .08f;
  switch (mode_) {
    case Mode::Loading: drawLoading(); break;
    case Mode::Intro: drawIntro(); break;
    case Mode::Studio: drawStudio(); break;
    case Mode::Title: drawTitle(); break;
    case Mode::Menu: drawMenu(); break;
    case Mode::Map: drawMap(); break;
    case Mode::HeroSelect: drawHeroSelect(); break;
    case Mode::Codex: drawCodex(); break;
    case Mode::Settings: drawSettings(); break;
    case Mode::HowTo: drawHowTo(); break;
    case Mode::Credits: drawCredits(); break;
    case Mode::Story: drawStory(); break;
    case Mode::Fight: drawFight(); desat = insightT_ > 0 ? .35f * std::min(1.f, insightT_) : 0; haze = stage_.id == StageId::Kalisimbi ? 1.f : 0.f; break;
    case Mode::Result: drawResult(); break;
    case Mode::Rhythm: drawRhythm(); break;
    case Mode::RhythmResult: drawRhythmResult(); break;
  }
  rt.setView(sf::View(sf::FloatRect({0, 0}, {W, H})));
  if (fade_ > 0) dimAll(sf::Color(0, 0, 0, std::uint8_t(255 * clampf(fade_, 0, 1))));
  // screenshots (test mode) need the text too, so draw a copy of it into the scene buffer
  if (!shotDir_.empty()) for (auto& t : textQueue_) rt.draw(t);
  rt.display();
  if (!shotDir_.empty()) {
    shotT_ += 1.f / 60.f;
    if (shotT_ > 1.3f) { shotT_ = 0; (void)rt.getTexture().copyToImage().saveToFile(shotDir_ + "/shot_" + std::to_string(shotN_++) + ".png"); }
  }

  window_.clear(sf::Color::Black);
  sf::Sprite sp(rt.getTexture());
  sp.setPosition(rtOffset_);
  if (shaderOk_) {
    sf::Glsl::Vec4 lp[10], lc[10];
    for (int i = 0; i < 10; i++) {
      if (i < int(lights_.size())) {
        const Light& L = lights_[i];
        lp[i] = {L.pos.x, L.pos.y, std::max(1.f, L.radius), L.intensity};
        lc[i] = {L.col.r / 255.f, L.col.g / 255.f, L.col.b / 255.f, 1.f};
      } else { lp[i] = {-9999, -9999, 1, 0}; lc[i] = {0, 0, 0, 0}; }
    }
    float lightning = (mode_ == Mode::Fight ? stage_.lightning : 0.f) * .25f;
    post_.setUniform("tex", sf::Shader::CurrentTexture);
    post_.setUniform("time", time_);
    post_.setUniform("aberr", aberr_);
    post_.setUniform("fxaaOn", settings_.msaa ? 0.f : 1.f);
    post_.setUniform("flash", clampf(flash_ + lightning, 0, .8f));
    post_.setUniform("res", sf::Glsl::Vec2(float(rtSize_.x), float(rtSize_.y)));
    post_.setUniform("ambient", ambient_);
    post_.setUniform("ambientCol", sf::Glsl::Vec3(ambientCol_.r / 255.f, ambientCol_.g / 255.f, ambientCol_.b / 255.f));
    post_.setUniformArray("lights", lp, 10);
    post_.setUniformArray("lightCols", lc, 10);
    post_.setUniform("desat", desat);
    post_.setUniform("haze", haze);
    post_.setUniform("oldFilm", oldFilm_);
    window_.draw(sp, &post_);
  } else {
    window_.draw(sp);
  }
  // crisp text pass: drawn after post-processing, mapped 1:1 onto screen pixels
  sf::View tv(sf::FloatRect({0, 0}, {W, H}));
  auto ws = window_.getSize();
  tv.setViewport(sf::FloatRect({rtOffset_.x / ws.x, rtOffset_.y / ws.y}, {float(rtSize_.x) / ws.x, float(rtSize_.y) / ws.y}));
  window_.setView(tv);
  for (auto& t : textQueue_) window_.draw(t);
  window_.setView(sf::View(sf::FloatRect({0, 0}, {float(ws.x), float(ws.y)})));
  window_.display();
}

}  // namespace ig
