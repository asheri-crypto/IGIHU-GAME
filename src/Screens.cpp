// IGIHU - menus, world map of Rwanda, hero select, villain codex, settings and info screens.
#include "Game.hpp"
#include "rig/CharacterRig.hpp"

namespace ig {

// ------------------------------------------------------------------ geography
// Simplified outline of Rwanda (longitude, latitude) for the world map.
static const V2 kRwanda[] = {
  {29.45f, -1.35f}, {29.6f, -1.38f}, {29.8f, -1.3f}, {30.0f, -1.07f}, {30.2f, -1.06f}, {30.47f, -1.06f}, {30.6f, -1.3f},
  {30.8f, -1.5f}, {30.85f, -1.75f}, {30.9f, -2.0f}, {30.85f, -2.2f}, {30.8f, -2.35f}, {30.55f, -2.4f}, {30.4f, -2.32f},
  {30.3f, -2.35f}, {30.1f, -2.42f}, {29.95f, -2.55f}, {29.85f, -2.75f}, {29.6f, -2.8f}, {29.3f, -2.83f}, {29.0f, -2.75f},
  {28.9f, -2.55f}, {28.95f, -2.4f}, {29.05f, -2.2f}, {29.1f, -1.9f}, {29.25f, -1.7f}, {29.35f, -1.5f}};
static const V2 kKivu[] = {{29.25f, -1.66f}, {29.33f, -1.8f}, {29.3f, -2.0f}, {29.27f, -2.2f}, {29.12f, -2.4f}, {29.0f, -2.48f},
                           {28.92f, -2.45f}, {28.88f, -2.2f}, {28.95f, -1.95f}, {29.1f, -1.72f}};
static const V2 kLevelGeo[20] = {
  {29.92f, -1.98f}, {30.05f, -2.08f}, {30.2f, -1.95f}, {30.08f, -1.82f},
  {29.45f, -2.55f}, {29.3f, -2.42f}, {29.18f, -2.58f}, {29.34f, -2.7f},
  {29.36f, -1.76f}, {29.4f, -2.05f}, {29.2f, -2.22f}, {29.02f, -2.5f},
  {29.75f, -2.62f}, {29.55f, -2.44f}, {29.88f, -2.52f}, {29.76f, -2.3f},
  {29.65f, -1.58f}, {29.86f, -1.47f}, {29.5f, -1.44f}, {29.38f, -1.5f}};

V2 Game::mapPoint(float lon, float lat) const { return {120.f + (lon - 28.85f) * 300.f, 92.f + (-1.0f - lat) * 300.f}; }
V2 Game::levelNode(int level) const { V2 g = kLevelGeo[std::clamp(level, 0, 19)]; return mapPoint(g.x, g.y); }
int Game::actOf(int level) const {
  for (size_t a = 0; a < data_.acts.size(); a++)
    for (int l : data_.acts[a].levels) if (l == level) return int(a);
  return 0;
}

// ------------------------------------------------------------------ studio intro (film style)
void Game::drawIntro() {
  sf::RenderTarget& rt = *rt_;
  rt.clear(sf::Color(8, 6, 5));
  for (int i = 0; i < 7; i++) {   // slow fog
    sf::Sprite p(gfx_.puff); p.setOrigin({128, 128}); p.setScale({4.f, 2.f});
    p.setPosition({std::fmod(i * 230.f + modeT_ * 15.f, W + 500) - 250, 160.f + (i % 4) * 140.f});
    p.setColor(sf::Color(210, 200, 180, 20)); rt.draw(p);
  }
  // projector beam
  sf::VertexArray beam(sf::PrimitiveType::Triangles);
  sf::Color bc(255, 230, 190, std::uint8_t(26 + 6 * std::sin(modeT_ * 30)));
  beam.append({{W / 2 - 30, -10}, bc}); beam.append({{W / 2 + 30, -10}, bc}); beam.append({{W / 2 + 520, H}, sf::Color(255, 230, 190, 0)});
  beam.append({{W / 2 - 30, -10}, bc}); beam.append({{W / 2 + 520, H}, sf::Color(255, 230, 190, 0)}); beam.append({{W / 2 - 520, H}, sf::Color(255, 230, 190, 0)});
  rt.draw(beam, sf::BlendAdd);
  auto card = [&](float t0, float t1, auto&& body) {
    if (modeT_ < t0 || modeT_ > t1) return;
    float a = clampf((modeT_ - t0) / .8f, 0, 1) * clampf((t1 - modeT_) / .8f, 0, 1);
    body(a);
  };
  card(.2f, 3.4f, [&](float a) {
    text("ASHERI PICTURES", gfx_.title, 62, {W / 2, 260}, alpha(sf::Color(245, 230, 200), a), .5f, 2);
    text("presents", gfx_.italic, 26, {W / 2, 352}, alpha(sf::Color(220, 200, 170), a), .5f);
  });
  card(3.4f, 6.6f, [&](float a) {
    text("a story based game by", gfx_.italic, 24, {W / 2, 250}, alpha(sf::Color(220, 200, 170), a), .5f);
    text("ASHERI LUCKY DAVID", gfx_.title, 64, {W / 2, 290}, alpha(sf::Color(255, 236, 200), a), .5f, 2);
  });
  card(6.6f, 10.5f, [&](float a) {
    imigongo(250, 10, sf::Color(255, 205, 140), .7f * a, 340, 940);
    text("IGIHU", gfx_.title, 110, {W / 2, 270}, alpha(sf::Color(250, 240, 225), a), .5f, 3);
    text(data_.tagline, gfx_.italic, 28, {W / 2, 420}, alpha(sf::Color(255, 210, 150), a), .5f, 1);
  });
  text("any key to skip", gfx_.ui, 13, {W - 30, H - 30}, sf::Color(160, 150, 130, 120), 1.f);
}

// Intore dancers jumping with their long white headdresses - celebration after a drum piece returns.
void Game::drawIntore(float t) {
  sf::RenderTarget& rt = *rt_;
  float camX = 1200, zoom = 1.f, camY = GROUND_Y - 250.f;
  rt.setView(sf::View(V2{camX, camY}, V2{W / zoom, H / zoom}));
  for (size_t i = 0; i < intore_.size(); i++) {
    Fighter& f = intore_[i];
    float ph = t * 7.f + i * 1.3f;
    float jump = std::max(0.f, std::sin(ph)) * 55.f;
    f.facing = i % 2 ? -1 : 1;
    f.pos = {camX - 520 + i * 260.f, GROUND_Y - jump};
    f.grounded = jump < 1.f;
    f.setPoseOverride(&namedPose(std::sin(ph) > 0 ? PoseName::Raise : PoseName::Victory), std::sin(ph) > 0 ? "raise" : "victory");
    f.update(1.f / 60.f, {}, intore_[0], audio_, hits_, spawns_, -9999, 9999);
    f.drawShadow(rt); f.draw(rt, gfx_.glow, time_, sf::Color(235, 225, 210));
  }
  rt.setView(sf::View(sf::FloatRect({0, 0}, {W, H})));
}

// ------------------------------------------------------------------ character studio
// A turntable to inspect the C++ characters: every animation, full body or face close-up.
static const char* kStudioClips[] = {"idle", "walk", "run", "jump", "land", "light", "heavy", "block", "dodge", "hit",
                                     "knockback", "getup", "victory", "defeat", "special", "ultimate"};
static const char* kStudioNames[] = {"1. Idle", "2. Walking", "3. Running", "4. Jumping", "5. Landing", "6. Light attack",
                                     "7. Heavy attack", "8. Blocking", "9. Dodging", "10. Taking damage", "11. Knockback",
                                     "12. Getting up", "13. Victory", "14. Defeat", "15. Special attack", "16. Ultimate attack"};

void Game::updateStudio(float dt) {
  using K = sf::Keyboard::Key;
  if (!studioF_.def) { studioF_ = Fighter(&data_.heroes[0], 1200, 1, 0); studioDummy_ = Fighter(&data_.heroes[1], 2000, -1, 1); }
  const int n = int(std::size(kStudioClips));
  bool restart = false;
  if (pressed(K::Right) || pressed(K::D)) { studioClip_ = (studioClip_ + 1) % n; restart = true; studioAuto_ = false; }
  if (pressed(K::Left) || pressed(K::A)) { studioClip_ = (studioClip_ + n - 1) % n; restart = true; studioAuto_ = false; }
  if (pressed(K::C)) studioClose_ = !studioClose_;
  if (pressed(K::Space)) restart = true;
  if (back()) { setMode(Mode::Menu); return; }
  studioT_ += dt;
  const auto* model = rig::modelFor(studioF_.def->id);
  float dur = model ? model->clips.at(kStudioClips[studioClip_]).duration : 1.f;
  bool loops = model && model->clips.at(kStudioClips[studioClip_]).loop;
  if (!loops && studioT_ > dur + .8f) { restart = true; }
  if (studioAuto_ && studioT_ > std::max(2.6f, dur + .8f) && loops) { studioClip_ = (studioClip_ + 1) % n; restart = true; }
  if (restart) { studioT_ = 0; studioF_.anim.play(kStudioClips[studioClip_], .1f, true); }
  studioF_.pos = {1200, GROUND_Y};
  studioF_.setPoseOverride(&namedPose(PoseName::Idle), kStudioClips[studioClip_]);
  Intent none;
  studioF_.update(dt, none, studioDummy_, audio_, hits_, spawns_, -9999, 9999);
}

void Game::drawStudio() {
  sf::RenderTarget& rt = *rt_;
  if (!studioF_.def) return;
  // studio backdrop with a floor grid
  sf::VertexArray bg(sf::PrimitiveType::TriangleStrip);
  bg.append({{0, 0}, sf::Color(46, 48, 62)}); bg.append({{W, 0}, sf::Color(46, 48, 62)});
  bg.append({{0, H}, sf::Color(16, 16, 22)}); bg.append({{W, H}, sf::Color(16, 16, 22)});
  rt.draw(bg);
  sf::Sprite g(gfx_.glow); g.setOrigin({64, 64}); g.setScale({7, 6}); g.setPosition({W / 2, H / 2});
  g.setColor(sf::Color(120, 150, 255, 40)); rt.draw(g, sf::BlendAdd);
  float zoom = studioClose_ ? 5.2f : 1.75f;
  V2 focus = studioClose_ ? studioF_.j.head + V2{6, 4} : V2{1200, GROUND_Y - 120};
  rt.setView(sf::View(focus, V2{W / zoom, H / zoom}));
  if (!studioClose_) {
    sf::VertexArray grid(sf::PrimitiveType::Lines);
    for (int i = -12; i <= 12; i++) {
      grid.append({{1200 + i * 40.f, GROUND_Y}, sf::Color(120, 130, 170, 60)});
      grid.append({{1200 + i * 70.f, GROUND_Y + 120}, sf::Color(120, 130, 170, 0)});
    }
    grid.append({{900, GROUND_Y}, sf::Color(150, 160, 200, 120)}); grid.append({{1500, GROUND_Y}, sf::Color(150, 160, 200, 120)});
    rt.draw(grid);
    studioF_.drawShadow(rt);
  }
  studioF_.draw(rt, gfx_.glow, time_, sf::Color(245, 242, 238));
  rt.setView(sf::View(sf::FloatRect({0, 0}, {W, H})));
  text("CHARACTER STUDIO", gfx_.title, 34, {40, 24}, sf::Color::White, 0, 2);
  text(studioF_.def->name + "  -  " + studioF_.def->title, gfx_.ui, 20, {42, 78}, alpha(studioF_.def->rim, 1), 0, 1);
  text(kStudioNames[studioClip_], gfx_.title, 30, {W - 40, 26}, sf::Color(255, 215, 150), 1.f, 2);
  if (const auto* m = rig::modelFor(studioF_.def->id)) {
    char buf[160]; size_t tris = 0; for (auto& s : m->shapes) tris += s.tris.size() / 3;
    std::snprintf(buf, sizeof buf, "Rendered live in C++: %zu vector shapes, %zu triangles, %d bones, cloth cape, hair springs",
                  m->shapes.size(), tris, int(rig::BONE_COUNT));
    text(buf, gfx_.ui, 15, {42, H - 60}, sf::Color(200, 205, 220), 0, 1);
  }
  text("LEFT / RIGHT animation     C face close-up     SPACE replay     ESC back", gfx_.ui, 14, {42, H - 34}, sf::Color(170, 170, 185), 0, 1);
}

// ------------------------------------------------------------------ title + loading
void Game::drawLoading() {
  sf::RenderTarget& rt = *rt_;
  drawBack(menuStage_, 1200, 1, 360);
  sf::RectangleShape dim({W, H}); dim.setFillColor(sf::Color(0, 0, 0, 150)); rt.draw(dim);
  text("IGIHU", gfx_.title, 90, {W / 2, 210}, sf::Color(240, 236, 228), .5f, 0, sf::Color::Black, 6.f);
  text(data_.tagline, gfx_.italic, 22, {W / 2, 320}, sf::Color(255, 210, 150), .5f);
  float p = audio_.progress();
  sf::RectangleShape bg({500, 6}); bg.setPosition({W / 2 - 250, 420}); bg.setFillColor(sf::Color(255, 255, 255, 40)); rt.draw(bg);
  sf::RectangleShape fg({500 * p, 6}); fg.setPosition({W / 2 - 250, 420}); fg.setFillColor(sf::Color(255, 180, 100)); rt.draw(fg);
  const char* msgs[] = {"Tuning the drums (ingoma)...", "Stringing the inanga...", "Rolling in the fog (igihu)...", "Waking the volcano (ikirunga)..."};
  text(msgs[int(p * 3.99f)], gfx_.italic, 20, {W / 2, 445}, sf::Color(220, 215, 205), .5f);
  text("Composing the soundtrack in C++ - the first launch takes a few seconds, later launches are instant", gfx_.ui, 14, {W / 2, 480}, sf::Color(160, 160, 160), .5f);
}

void Game::drawTitle() {
  sf::RenderTarget& rt = *rt_;
  float camX = 1200 + std::sin(time_ * .05f) * 200, zoom = 1.15f;
  float camY = GROUND_Y - 250 / zoom;
  drawBack(menuStage_, camX, zoom, camY);
  rt.setView(sf::View(V2{camX, camY}, V2{W / zoom, H / zoom}));
  menuStage_.drawGround(rt, gfx_);
  menuHeroA_.pos = {camX + 300, GROUND_Y}; menuHeroA_.facing = -1;
  menuHeroB_.pos = {camX + 190, GROUND_Y}; menuHeroB_.facing = -1;
  for (Fighter* f : {&menuHeroB_, &menuHeroA_}) { f->drawShadow(rt); f->draw(rt, gfx_.glow, time_, sf::Color(200, 205, 235)); }
  rt.setView(sf::View(sf::FloatRect({0, 0}, {W, H})));
  menuStage_.drawFront(rt, gfx_, camX, zoom);
  float a = smooth(modeT_ * .6f);
  bool menu = mode_ != Mode::Title;
  V2 tp = menu ? V2{80, 60} : V2{W / 2, 140};
  float al = menu ? 0.f : .5f;
  sf::Sprite g(gfx_.glow); g.setOrigin({64, 64}); g.setScale({5.5f, 2.f});
  g.setPosition({menu ? 300.f : W / 2, tp.y + 75}); g.setColor(alpha(sf::Color(255, 170, 90), .22f * a)); rt.draw(g, sf::BlendAdd);
  text("IGIHU", gfx_.title, menu ? 90.f : 120.f, tp, alpha(sf::Color(245, 240, 230), a), al, 2, sf::Color(0, 0, 0, 120), 4.f);
  text(data_.tagline, gfx_.italic, 22, {tp.x, tp.y + (menu ? 118.f : 160.f)}, alpha(sf::Color(255, 200, 140), a), al);
  if (mode_ == Mode::Title) {
    float b = .5f + .5f * std::sin(time_ * 3);
    text("PRESS ANY KEY  (Kanda buto iyo ari yo yose)", gfx_.ui, 20, {W / 2, 600}, alpha(sf::Color::White, a * b), .5f, 0, sf::Color::Black, 3.f);
  }
}

// ------------------------------------------------------------------ main menu
void Game::updateMenu(float dt) {
  menuStage_.update(dt);
  Intent none;
  menuHeroA_.update(dt, none, menuHeroB_, audio_, hits_, spawns_, -5000, 5000);
  menuHeroB_.update(dt, none, menuHeroA_, audio_, hits_, spawns_, -5000, 5000);
  if (audio_.currentTrack() != Track::Menu) audio_.playMusic(Track::Menu, 2.f);
  const int n = 9;
  std::vector<sf::FloatRect> rects;
  for (int i = 0; i < n; i++) rects.push_back(sf::FloatRect({80, 215 + i * 48.f - 6}, {440, 44}));
  int r = menuInput(menuSel_, n, rects);
  if (back()) menuSel_ = n - 1;
  switch (r) {
    case 0:
      if (!settings_.prologueSeen) {
        storyMixed_ = true;
        startStory(data_.prologue, [this] { settings_.prologueSeen = true; settings_.save(settingsPath_); mapSel_ = 0; setMode(Mode::Map); audio_.playMusic(Track::Story, 2.f); });
      } else { mapSel_ = std::min(settings_.unlocked - 1, 19); setMode(Mode::Map); audio_.playMusic(Track::Story, 2.f); }
      break;
    case 1: storyMixed_ = true; startStory(data_.prologue, [this] { settings_.prologueSeen = true; setMode(Mode::Map); audio_.playMusic(Track::Story, 2.f); }); break;
    case 2: codexSel_ = 0; setMode(Mode::Codex); break;
    case 3: {
      int cleared = settings_.unlocked - 1;
      if (settings_.drums < 5 && cleared >= (settings_.drums + 1) * 4) startRhythm(settings_.drums, true);   // a piece is waiting
      else startRhythm(std::clamp(cleared / 4 - (cleared % 4 == 0 && cleared > 0 ? 1 : 0), 0, 4), false);
      break;
    }
    case 4: studioClip_ = 0; studioAuto_ = true; setMode(Mode::Studio); break;
    case 5: setMode(Mode::HowTo); break;
    case 6: settingsSel_ = 0; settingsReturn_ = Mode::Menu; setMode(Mode::Settings); break;
    case 7: setMode(Mode::Credits); break;
    case 8: quit_ = true; break;
    default: break;
  }
}

void Game::drawMenu() {
  drawTitle();
  sf::RenderTarget& rt = *rt_;
  sf::VertexArray side(sf::PrimitiveType::TriangleStrip);
  side.append({{0, 0}, sf::Color(0, 0, 0, 180)}); side.append({{640, 0}, sf::Color(0, 0, 0, 0)});
  side.append({{0, H}, sf::Color(0, 0, 0, 180)}); side.append({{640, H}, sf::Color(0, 0, 0, 0)});
  rt.draw(side);
  std::string first = settings_.prologueSeen ? "CONTINUE JOURNEY" : "NEW JOURNEY";
  std::string firstKin = settings_.prologueSeen ? "Komeza urugendo" : "Urugendo rushya";
  drawMenuList({first, "REPLAY PROLOGUE", "VILLAIN CODEX", "INGOMA DRUM", "CHARACTER STUDIO", "HOW TO PLAY", "SETTINGS", "CREDITS", "QUIT"},
               {firstKin, "Intangiriro", "Ibicucu", "Ingoma", "Abakinnyi", "Uko bakina", "Igenamiterere", "Abayikoze", "Sohoka"}, menuSel_, {80, 215}, 48);
  // progress summary
  panel(sf::FloatRect({W - 330, 30}, {300, 92}), .75f);
  text("PROGRESS  (Aho ugeze)", gfx_.ui, 14, {W - 310, 44}, sf::Color(255, 210, 150), 0, 0, sf::Color::Black, 2);
  text(std::to_string(std::max(0, settings_.unlocked - 1)) + " / 20 shadows defeated", gfx_.ui, 17, {W - 310, 66}, sf::Color::White);
  for (int k = 0; k < 5; k++) {
    sf::CircleShape d(9, 6); d.setOrigin({9, 9}); d.setPosition({W - 300 + k * 26.f, 104});
    d.setFillColor(k < settings_.drums ? sf::Color(255, 200, 110) : sf::Color(40, 34, 30)); d.setOutlineThickness(1.5f); d.setOutlineColor(sf::Color(210, 170, 100));
    rt.draw(d);
  }
  text("drum pieces", gfx_.italic, 13, {W - 160, 96}, sf::Color(200, 190, 180));
  text("v2.0  -  Made in Rwanda with C++", gfx_.ui, 13, {W - 20, H - 30}, sf::Color(200, 200, 200, 140), 1.f);
}

// ------------------------------------------------------------------ world map
void Game::updateMap(float dt) {
  menuStage_.update(dt);
  using K = sf::Keyboard::Key;
  int maxSel = std::min(settings_.unlocked, 20) - 1;
  if (pressed(K::Right) || pressed(K::D) || pressed(K::Down) || pressed(K::S)) { mapSel_ = std::min(mapSel_ + 1, maxSel); audio_.play(Sfx::UiMove, .6f); }
  if (pressed(K::Left) || pressed(K::A) || pressed(K::Up) || pressed(K::W)) { mapSel_ = std::max(mapSel_ - 1, 0); audio_.play(Sfx::UiMove, .6f); }
  V2 m = mouseLogical();
  for (int i = 0; i <= maxSel; i++)
    if (len(m - levelNode(i)) < 16) {
      if (mouseMoved_ && mapSel_ != i) { mapSel_ = i; audio_.play(Sfx::UiMove, .5f); }
      if (click_) pressed_.push_back(K::Enter);
    }
  if (pressed(K::C)) { codexSel_ = mapSel_; setMode(Mode::Codex); return; }
  if (back()) { setMode(Mode::Menu); audio_.playMusic(Track::Menu, 2.f); return; }
  if (confirm()) { audio_.play(Sfx::UiSelect); level_ = mapSel_; retrySelect_ = false; heroSel_ = hero_; setMode(Mode::HeroSelect); }
}

void Game::drawMap() {
  sf::RenderTarget& rt = *rt_;
  // background
  sf::VertexArray bg(sf::PrimitiveType::TriangleStrip);
  bg.append({{0, 0}, sf::Color(24, 20, 26)}); bg.append({{W, 0}, sf::Color(30, 24, 22)});
  bg.append({{0, H}, sf::Color(10, 9, 12)}); bg.append({{W, H}, sf::Color(14, 11, 10)});
  rt.draw(bg);
  for (int i = 0; i < 6; i++) {  // slow drifting fog over the whole map
    sf::Sprite p(gfx_.puff); p.setOrigin({128, 128}); p.setScale({3.5f, 2.f});
    p.setPosition({std::fmod(i * 260.f + time_ * 12.f, W + 400) - 200, 120.f + i * 95.f});
    p.setColor(sf::Color(200, 200, 220, 18)); rt.draw(p);
  }
  // lake Kivu
  sf::ConvexShape lake(std::size(kKivu));
  for (size_t i = 0; i < std::size(kKivu); i++) lake.setPoint(i, mapPoint(kKivu[i].x, kKivu[i].y));
  lake.setFillColor(sf::Color(40, 70, 100, 200)); lake.setOutlineThickness(1.5f); lake.setOutlineColor(sf::Color(120, 170, 210, 120));
  rt.draw(lake);
  // Rwanda: triangle fan from the centroid (the outline is star-shaped around it)
  V2 ctr = mapPoint(29.9f, -1.95f);
  sf::VertexArray land(sf::PrimitiveType::TriangleFan);
  land.append({ctr, sf::Color(58, 64, 40)});
  for (size_t i = 0; i <= std::size(kRwanda); i++) { V2 g = kRwanda[i % std::size(kRwanda)]; land.append({mapPoint(g.x, g.y), sf::Color(34, 40, 26)}); }
  rt.draw(land);
  sf::VertexArray border(sf::PrimitiveType::LineStrip);
  for (size_t i = 0; i <= std::size(kRwanda); i++) { V2 g = kRwanda[i % std::size(kRwanda)]; border.append({mapPoint(g.x, g.y), sf::Color(220, 180, 100)}); }
  rt.draw(border);
  // hills texture: little contour arcs
  for (int i = 0; i < 70; i++) {
    float lon = 29.1f + std::fmod(i * .37f, 1.6f), lat = -1.25f - std::fmod(i * .23f, 1.5f);
    V2 p = mapPoint(lon, lat);
    sf::CircleShape h(6.f, 10); h.setOrigin({6, 6}); h.setScale({1.6f, .5f}); h.setPosition(p);
    h.setFillColor(sf::Color::Transparent); h.setOutlineThickness(1.f); h.setOutlineColor(sf::Color(90, 100, 60, 70)); rt.draw(h);
  }
  // volcano icons
  for (V2 g : {V2{29.45f, -1.51f}, V2{29.49f, -1.44f}, V2{29.6f, -1.38f}}) {
    V2 p = mapPoint(g.x, g.y);
    sf::ConvexShape v(3); v.setPoint(0, p + V2{-12, 8}); v.setPoint(1, p + V2{0, -12}); v.setPoint(2, p + V2{12, 8});
    v.setFillColor(sf::Color(70, 40, 34)); rt.draw(v);
  }
  // fog over acts that are still locked
  int unlockedAct = (settings_.unlocked - 1) / 4;
  for (size_t a = 0; a < data_.acts.size(); a++) {
    if (int(a) <= unlockedAct) continue;
    V2 c = levelNode(data_.acts[a].levels[0]) * .5f + levelNode(data_.acts[a].levels[3]) * .5f;
    for (int k = 0; k < 4; k++) {
      sf::Sprite p(gfx_.puff); p.setOrigin({128, 128}); p.setScale({.75f, .55f});
      p.setPosition(c + V2{std::sin(time_ * .3f + k * 2.f + a) * 20.f + (k - 1.5f) * 22.f, std::cos(time_ * .25f + k) * 10.f});
      p.setColor(sf::Color(220, 220, 235, 150)); rt.draw(p);
    }
  }
  // path + nodes
  for (int i = 0; i < 19; i++) {
    if (actOf(i) != actOf(i + 1)) continue;   // paths only inside an act
    bool open = i + 1 < settings_.unlocked;
    sf::Vertex ln[2] = {{levelNode(i), alpha(sf::Color(255, 200, 120), open ? .7f : .15f)}, {levelNode(i + 1), alpha(sf::Color(255, 200, 120), open ? .7f : .15f)}};
    rt.draw(ln, 2, sf::PrimitiveType::Lines);
  }
  for (int i = 0; i < 20; i++) {
    bool cleared = i < settings_.unlocked - 1, open = i < settings_.unlocked, sel = i == mapSel_;
    V2 p = levelNode(i);
    if (sel) {
      sf::Sprite gl(gfx_.glow); gl.setOrigin({64, 64}); gl.setScale({.7f, .7f}); gl.setPosition(p);
      gl.setColor(sf::Color(255, 190, 100, std::uint8_t(160 + 80 * std::sin(time_ * 5)))); rt.draw(gl, sf::BlendAdd);
    }
    float r = sel ? 11.f : 8.f;
    sf::CircleShape c(r, i == 19 ? 4 : 20); c.setOrigin({r, r}); c.setPosition(p);
    c.setFillColor(cleared ? sf::Color(255, 200, 110) : open ? sf::Color(200, 60, 60) : sf::Color(60, 56, 56));
    c.setOutlineThickness(2); c.setOutlineColor(sf::Color(30, 20, 14)); rt.draw(c);
    if (open) text(std::to_string(i + 1), gfx_.ui, 11, p + V2{0, -6}, sf::Color(20, 14, 10), .5f);
  }
  // region labels
  for (size_t a = 0; a < data_.acts.size(); a++) {
    V2 c = levelNode(data_.acts[a].levels[0]) * .5f + levelNode(data_.acts[a].levels[2]) * .5f;
    text(data_.acts[a].name, gfx_.title, 13, c + V2{0, 26}, alpha(sf::Color(240, 220, 180), int(a) <= unlockedAct ? .9f : .4f), .5f, 1.5f);
  }
  text("RWANDA", gfx_.title, 30, {470, 40}, sf::Color(240, 220, 180), .5f, 0, sf::Color::Black, 8);
  text("(Ikarita y'u Rwanda)", gfx_.italic, 15, {470, 76}, sf::Color(200, 180, 150), .5f);
  // drum pieces
  for (int k = 0; k < 5; k++) {
    sf::CircleShape d(10, 6); d.setOrigin({10, 10}); d.setPosition({60 + k * 28.f, 660});
    d.setFillColor(k < settings_.drums ? sf::Color(255, 200, 110) : sf::Color(40, 34, 30)); d.setOutlineThickness(1.5f); d.setOutlineColor(sf::Color(210, 170, 100));
    rt.draw(d);
  }
  text("Drum of Unity (Ingoma y'Ubumwe)", gfx_.italic, 14, {205, 652}, sf::Color(220, 200, 170));

  // info panel
  const LevelDef& L = data_.levels[mapSel_];
  const FighterDef& V = data_.villains[L.villain];
  const ActDef& A = data_.acts[actOf(mapSel_)];
  sf::FloatRect pr({820, 30}, {430, 660});
  panel(pr, .9f);
  text("ACT " + std::to_string(actOf(mapSel_) + 1) + "  -  " + A.name, gfx_.ui, 14, {840, 48}, sf::Color(255, 210, 150), 0, 0, sf::Color::Black, 2);
  text("LEVEL " + std::to_string(mapSel_ + 1), gfx_.title, 16, {1230, 46}, sf::Color(200, 190, 180), 1.f);
  if (!L.chapter.empty()) text(L.chapter, gfx_.italic, 13, {840, 64}, sf::Color(220, 210, 190));
  portraitAt(V.portrait, sf::FloatRect({840, 76}, {170, 220}), 1.f, false, V.rim);
  text(V.name, gfx_.title, 18, {1025, 84}, sf::Color::White, 0, 1.5f);
  text("(" + V.kin + ")", gfx_.italic, 15, {1025, 110}, alpha(V.rim, .95f));
  textWrapped(V.title, gfx_.ui, 14, {1025, 136}, 210, sf::Color(210, 205, 195), 18);
  text("PLACE  (Ahantu)", gfx_.ui, 12, {1025, 186}, sf::Color(255, 210, 150), 0, 0, sf::Color::Black, 2);
  textWrapped(L.place, gfx_.title, 14, {1025, 204}, 210, sf::Color::White, 18);
  text("(" + L.placeKin + ")", gfx_.italic, 13, {1025, 244}, sf::Color(200, 195, 185));
  text("DIFFICULTY", gfx_.ui, 12, {1025, 268}, sf::Color(255, 210, 150), 0, 0, sf::Color::Black, 2);
  int stars = 1 + mapSel_ / 4;
  for (int k = 0; k < 5; k++) {
    sf::CircleShape st(6, 5); st.setOrigin({6, 6}); st.setPosition({1032 + k * 18.f, 292});
    st.setFillColor(k < stars ? sf::Color(255, 190, 90) : sf::Color(60, 50, 40)); rt.draw(st);
  }
  float y = 316;
  text("POWERS  (Imbaraga)", gfx_.ui, 13, {840, y}, sf::Color(255, 210, 150), 0, 0, sf::Color::Black, 2); y += 22;
  for (Power p : V.powers) { text(std::string("- ") + powerName(p) + "  (" + powerKin(p) + ")", gfx_.ui, 15, {852, y}, sf::Color::White); y += 21; }
  y += 6;
  text("ARENA  (Ikibuga)", gfx_.ui, 13, {840, y}, sf::Color(255, 210, 150), 0, 0, sf::Color::Black, 2); y += 22;
  text(hazardName(L.hazard), gfx_.ui, 15, {852, y}, sf::Color::White); y += 30;
  textWrapped("MISSION: " + L.missionGoal, gfx_.ui, 15, {840, y}, 390, sf::Color(255, 220, 160), 19); y += 44;
  bool cleared = mapSel_ < settings_.unlocked - 1;
  text(cleared ? "DEFEATED (Yatsinzwe)" : "NOT YET DEFEATED", gfx_.title, 15, {840, y}, cleared ? sf::Color(255, 200, 110) : sf::Color(230, 90, 90)); y += 30;
  if (cleared && !V.tip.empty()) { textWrapped("Tip: " + V.tip, gfx_.italic, 14, {840, y}, 390, sf::Color(210, 205, 195), 19); }
  text("ENTER  fight      ARROWS  choose      C  codex      ESC  back", gfx_.ui, 13, {1035, 662}, sf::Color(190, 185, 175), .5f);
}

// ------------------------------------------------------------------ hero select
void Game::updateHeroSelect(float dt) {
  menuStage_.update(dt);
  using K = sf::Keyboard::Key;
  if (pressed(K::Left) || pressed(K::A) || pressed(K::Right) || pressed(K::D)) { heroSel_ = 1 - heroSel_; audio_.play(Sfx::UiMove, .7f); }
  V2 m = mouseLogical();
  for (int i = 0; i < 2; i++)
    if (sf::FloatRect({120 + i * 540.f, 110}, {500, 470}).contains(m)) {
      if (mouseMoved_ && heroSel_ != i) { heroSel_ = i; audio_.play(Sfx::UiMove, .5f); }
      if (click_) pressed_.push_back(K::Enter);
    }
  if (back()) { setMode(retrySelect_ ? Mode::Result : Mode::Map); return; }
  if (confirm()) {
    audio_.play(Sfx::Gong, .7f);
    hero_ = heroSel_; settings_.hero = hero_; settings_.save(settingsPath_);
    if (retrySelect_) startFight(); else beginLevel(level_);
  }
}

void Game::drawHeroSelect() {
  sf::RenderTarget& rt = *rt_;
  drawBack(menuStage_, 1200 + time_ * 8, 1, 360);
  sf::RectangleShape dim({W, H}); dim.setFillColor(sf::Color(0, 0, 0, 160)); rt.draw(dim);
  text("CHOOSE YOUR HERO", gfx_.title, 40, {W / 2, 36}, sf::Color::White, .5f, 0, sf::Color::Black, 4);
  text("(Hitamo intwari yawe)", gfx_.italic, 18, {W / 2, 86}, sf::Color(255, 200, 140), .5f);
  const char* powers[2] = {"INSIGHT (Ubushishozi)  [U]: slows the enemy's time for a few seconds.",
                           "MARK (Ikimenyetso)  [U]: reveals a weak point - your hits deal +60% damage."};
  const char* passives[2] = {"READS ATTACKS: a red warning flashes before every enemy strike.",
                             "PARRY: press block just before a hit lands to stun the enemy."};
  for (int i = 0; i < 2; i++) {
    const FighterDef& h = data_.heroes[i];
    bool sel = i == heroSel_;
    sf::FloatRect r({120 + i * 540.f, 110}, {500, 470});
    panel(r, sel ? .95f : .6f, sel ? h.rim : sf::Color(120, 110, 100));
    portraitAt(h.portrait, sf::FloatRect(r.position + V2{20, 20}, {190, 250}), sel ? 1.f : .6f, false, h.rim);
    text(h.name, gfx_.title, 30, r.position + V2{230, 26}, sel ? sf::Color::White : sf::Color(170, 165, 160), 0, 1.5f, sf::Color::Black, 3);
    text(h.title + "  (" + h.kin + ")", gfx_.italic, 17, r.position + V2{230, 68}, alpha(h.rim, sel ? 1.f : .6f));
    auto stat = [&](const char* nm, float v, float y) {
      text(nm, gfx_.ui, 13, r.position + V2{230, y}, sf::Color(220, 210, 190));
      sf::RectangleShape b({200, 6}); b.setPosition(r.position + V2{230, y + 18}); b.setFillColor(sf::Color(255, 255, 255, 40)); rt.draw(b);
      sf::RectangleShape f({200 * v, 6}); f.setPosition(r.position + V2{230, y + 18}); f.setFillColor(h.rim); rt.draw(f);
    };
    stat("HEALTH (Ubuzima)", (h.maxHp + settings_.drums * 10) / 180.f, 110);
    stat("SPEED (Umuvuduko)", h.speed / 1.3f, 146);
    stat("POWER (Imbaraga)", h.power / 1.3f, 182);
    stat("REACH", h.look.weapon == Weapon::Spear ? .9f : .7f, 218);
    textWrapped(powers[i], gfx_.ui, 15, r.position + V2{24, 290}, 450, sf::Color::White, 20);
    textWrapped(passives[i], gfx_.ui, 15, r.position + V2{24, 344}, 450, sf::Color(220, 215, 200), 20);
    text(i == 0 ? "Weapon: sword (inkota)" : "Weapon: spear (icumu)", gfx_.italic, 14, r.position + V2{24, 400}, sf::Color(200, 190, 170));
    if (settings_.drums > 0) text("Drum blessing: +" + std::to_string(settings_.drums * 10) + " health, +" + std::to_string(settings_.drums * 4) + "% power",
                                  gfx_.italic, 14, r.position + V2{24, 424}, sf::Color(255, 210, 120));
  }
  text("LEFT / RIGHT  choose      ENTER  fight      ESC  back", gfx_.ui, 15, {W / 2, 620}, sf::Color(200, 195, 185), .5f);
}

// ------------------------------------------------------------------ villain codex
void Game::updateCodex(float dt) {
  menuStage_.update(dt);
  using K = sf::Keyboard::Key;
  if (pressed(K::Right) || pressed(K::D)) { codexSel_ = (codexSel_ + 1) % 20; audio_.play(Sfx::UiMove, .6f); }
  if (pressed(K::Left) || pressed(K::A)) { codexSel_ = (codexSel_ + 19) % 20; audio_.play(Sfx::UiMove, .6f); }
  if (pressed(K::Down) || pressed(K::S)) { codexSel_ = (codexSel_ + 5) % 20; audio_.play(Sfx::UiMove, .6f); }
  if (pressed(K::Up) || pressed(K::W)) { codexSel_ = (codexSel_ + 15) % 20; audio_.play(Sfx::UiMove, .6f); }
  V2 m = mouseLogical();
  for (int i = 0; i < 20; i++)
    if (sf::FloatRect({40 + (i % 5) * 118.f, 110 + (i / 5) * 146.f}, {108, 138}).contains(m) && mouseMoved_ && codexSel_ != i) { codexSel_ = i; audio_.play(Sfx::UiMove, .5f); }
  if (back() || confirm()) { setMode(Mode::Menu); audio_.playMusic(Track::Menu, 2.f); }
}

void Game::drawCodex() {
  sf::RenderTarget& rt = *rt_;
  drawBack(menuStage_, 1200 + time_ * 8, 1, 360);
  sf::RectangleShape dim({W, H}); dim.setFillColor(sf::Color(0, 0, 0, 170)); rt.draw(dim);
  text("THE TWENTY SHADOWS", gfx_.title, 34, {340, 30}, sf::Color::White, .5f, 0, sf::Color::Black, 3);
  text("(Ibicucu makumyabiri)", gfx_.italic, 16, {340, 74}, sf::Color(255, 200, 140), .5f);
  for (int i = 0; i < 20; i++) {
    const FighterDef& V = data_.villains[data_.levels[i].villain];
    bool known = i < settings_.unlocked;
    sf::FloatRect r({40 + (i % 5) * 118.f, 110 + (i / 5) * 146.f}, {108, 138});
    portraitAt(V.portrait, r, i == codexSel_ ? 1.f : .7f, !known, i == codexSel_ ? V.rim : sf::Color(110, 90, 70));
  }
  const FighterDef& V = data_.villains[data_.levels[codexSel_].villain];
  bool known = codexSel_ < settings_.unlocked, beaten = codexSel_ < settings_.unlocked - 1;
  sf::FloatRect pr({660, 30}, {590, 660});
  panel(pr, .92f);
  if (known) {
    portraitAt(V.portrait, sf::FloatRect({680, 50}, {240, 310}), 1.f, false, V.rim);
    text(V.name, gfx_.title, 22, {940, 56}, sf::Color::White, 0, 1.5f);
    text("(" + V.kin + ")", gfx_.italic, 16, {940, 88}, V.rim);
    textWrapped(V.title, gfx_.ui, 15, {940, 116}, 290, sf::Color(210, 205, 195), 19);
    text("Level " + std::to_string(codexSel_ + 1) + "  -  " + data_.levels[codexSel_].place, gfx_.ui, 14, {940, 160}, sf::Color(255, 210, 150));
    float y = 196;
    text("POWERS", gfx_.ui, 13, {940, y}, sf::Color(255, 210, 150), 0, 0, sf::Color::Black, 2); y += 22;
    for (Power p : V.powers) { text(std::string(powerName(p)) + "  (" + powerKin(p) + ")", gfx_.ui, 15, {950, y}, sf::Color::White); y += 21; }
    char buf[96]; std::snprintf(buf, sizeof buf, "Health %d    Power %.2f    Speed %.2f", int(V.maxHp), V.power, V.speed);
    text(buf, gfx_.ui, 14, {680, 380}, sf::Color(220, 210, 190));
    if (beaten) {
      text("HOW TO BEAT (Uko watsinda)", gfx_.ui, 13, {680, 414}, sf::Color(255, 210, 150), 0, 0, sf::Color::Black, 2);
      textWrapped(V.tip, gfx_.italic, 16, {680, 438}, 550, sf::Color::White, 22);
      text("DEFEATED (Yatsinzwe)", gfx_.title, 18, {680, 620}, sf::Color(255, 200, 110));
    } else text("Defeat this shadow to learn its weakness.", gfx_.italic, 16, {680, 430}, sf::Color(200, 190, 180));
  } else {
    text("UNKNOWN SHADOW", gfx_.title, 24, {W - 335, 300}, sf::Color(180, 170, 160), .5f);
    text("(Igicucu kitazwi)", gfx_.italic, 17, {W - 335, 340}, sf::Color(160, 150, 140), .5f);
  }
}

// ------------------------------------------------------------------ settings
static const char* kDiff[] = {"EASY (Byoroshye)", "NORMAL", "HARD (Bikomeye)"};
static const char* kSpeed[] = {"SLOW (Buhoro)", "NORMAL", "FAST (Vuba)"};

void Game::updateSettings(float dt) {
  menuStage_.update(dt);
  using K = sf::Keyboard::Key;
  const int count = 11;
  std::vector<sf::FloatRect> rects;
  for (int i = 0; i < count; i++) rects.push_back(sf::FloatRect({240, 140 + i * 41.f}, {800, 40}));
  int chosen = menuInput(settingsSel_, count, rects);
  int dir = 0;
  if (pressed(K::Left) || pressed(K::A)) dir = -1;
  if (pressed(K::Right) || pressed(K::D)) dir = 1;
  if (chosen >= 0 && chosen != 10) dir = 1;
  if (back() || chosen == 10) {
    settings_.save(settingsPath_);
    setMode(settingsReturn_);
    if (settingsReturn_ == Mode::Menu) audio_.playMusic(Track::Menu, 1.f);
    return;
  }
  if (dir == 0) return;
  audio_.play(Sfx::UiMove, .8f);
  bool video = false;
  switch (settingsSel_) {
    case 0: settings_.master = std::clamp(settings_.master + dir * 5, 0, 100); break;
    case 1: settings_.music = std::clamp(settings_.music + dir * 5, 0, 100); break;
    case 2: settings_.sfx = std::clamp(settings_.sfx + dir * 5, 0, 100); audio_.play(Sfx::HitLight, .9f); break;
    case 3: settings_.resolution = (settings_.resolution + dir + kNumResolutions) % kNumResolutions; settings_.fullscreen = false; video = true; break;
    case 4: settings_.fullscreen = !settings_.fullscreen; video = true; break;
    case 5: settings_.vsync = !settings_.vsync; video = true; break;
    case 6: settings_.shake = !settings_.shake; break;
    case 7: settings_.difficulty = (settings_.difficulty + dir + 3) % 3; break;
    case 8: settings_.textSpeed = (settings_.textSpeed + dir + 3) % 3; break;
    case 9: settings_.msaa = !settings_.msaa; resizeTarget(); break;
  }
  if (video) applyVideo();
  settings_.save(settingsPath_);
}

void Game::drawSettings() {
  sf::RenderTarget& rt = *rt_;
  drawBack(menuStage_, 1200 + time_ * 10, 1, 360);
  sf::RectangleShape dim({W, H}); dim.setFillColor(sf::Color(0, 0, 0, 170)); rt.draw(dim);
  text("SETTINGS", gfx_.title, 46, {W / 2, 40}, sf::Color::White, .5f, 0, sf::Color::Black, 4);
  text("(Igenamiterere)", gfx_.italic, 20, {W / 2, 98}, sf::Color(255, 200, 140), .5f);
  auto bar = [&](float x, float y, int v) {
    sf::RectangleShape b({300, 6}); b.setPosition({x, y + 14}); b.setFillColor(sf::Color(255, 255, 255, 50)); rt.draw(b);
    sf::RectangleShape f({3.f * v, 6}); f.setPosition({x, y + 14}); f.setFillColor(sf::Color(255, 180, 100)); rt.draw(f);
    sf::CircleShape k(9); k.setOrigin({9, 9}); k.setPosition({x + 3.f * v, y + 17}); k.setFillColor(sf::Color::White); rt.draw(k);
    text(std::to_string(v), gfx_.ui, 18, {x + 330, y + 4}, sf::Color::White);
  };
  struct Row { std::string name, kin, value; int slider; };
  const Resolution& r = kResolutions[settings_.resolution];
  std::vector<Row> rows = {
    {"MASTER VOLUME", "Ijwi rusange", "", settings_.master}, {"MUSIC", "Umuziki", "", settings_.music},
    {"SOUND EFFECTS", "Amajwi", "", settings_.sfx}, {"WINDOW SIZE", "Ingano y'idirishya", r.name, -1},
    {"FULLSCREEN", "", settings_.fullscreen ? "ON" : "OFF", -1}, {"VSYNC", "", settings_.vsync ? "ON" : "OFF", -1},
    {"SCREEN SHAKE", "", settings_.shake ? "ON" : "OFF", -1}, {"DIFFICULTY", "", kDiff[settings_.difficulty], -1},
    {"TEXT SPEED", "", kSpeed[settings_.textSpeed], -1},
    {"ANTI-ALIASING", "", settings_.msaa ? "MSAA x4 (sharpest)" : "FXAA (fastest)", -1},
    {"BACK", "Subira inyuma", "", -1}};
  for (int i = 0; i < int(rows.size()); i++) {
    float y = 140 + i * 41.f; bool s = i == settingsSel_;
    if (s) { sf::RectangleShape h({800, 40}); h.setPosition({240, y}); h.setFillColor(sf::Color(255, 170, 80, 50)); rt.draw(h);
             sf::RectangleShape b({4, 42}); b.setPosition({240, y}); b.setFillColor(sf::Color(255, 190, 110)); rt.draw(b); }
    float w = text(rows[i].name, gfx_.ui, 20, {262, y + 9}, s ? sf::Color::White : sf::Color(200, 196, 190), 0, 0, sf::Color::Black, 1.5f);
    if (!rows[i].kin.empty()) text("(" + rows[i].kin + ")", gfx_.italic, 15, {262 + w + 10, y + 13}, sf::Color(255, 200, 140, 200));
    if (rows[i].slider >= 0) bar(640, y + 4, rows[i].slider);
    else if (!rows[i].value.empty()) text("<  " + rows[i].value + "  >", gfx_.ui, 20, {790, y + 9}, s ? sf::Color(255, 210, 160) : sf::Color(220, 220, 220), .5f);
  }
  text("LEFT / RIGHT change      ESC back      F11 fullscreen", gfx_.ui, 15, {W / 2, 660}, sf::Color(190, 190, 190), .5f);
}

// ------------------------------------------------------------------ info screens
void Game::drawHowTo() {
  sf::RenderTarget& rt = *rt_;
  drawBack(menuStage_, 1200 + time_ * 10, 1, 360);
  sf::RectangleShape dim({W, H}); dim.setFillColor(sf::Color(0, 0, 0, 180)); rt.draw(dim);
  text("HOW TO PLAY", gfx_.title, 40, {W / 2, 30}, sf::Color::White, .5f, 0, sf::Color::Black, 4);
  text("(Uko bakina)", gfx_.italic, 18, {W / 2, 80}, sf::Color(255, 200, 140), .5f);
  std::vector<std::array<std::string, 3>> rows = {
    {"MOVE", "Genda", "A / D   or   LEFT / RIGHT"}, {"JUMP", "Simbuka", "W   or   UP"},
    {"CROUCH", "Unama", "S   or   DOWN"}, {"BLOCK", "Kwirinda", "SPACE  (hold S too to block low)"},
    {"STRIKE", "Gukubita", "J   - press 3x for a combo"}, {"KICK", "Umugeri", "K   (S + K = sweep, knocks down)"},
    {"WHIRLWIND", "Imbaraga", "L   - heavy, breaks shields"}, {"RISING STRIKE", "", "S + J  - launches airborne enemies"},
    {"PROJECTILE", "", "I   - needs half the energy bar"},
    {"HERO POWER", "", "U   - Insight (Lysandros) or Mark (Keza), 40 energy"},
    {"DASH", "Iruka", "double-tap  A  or  D"}, {"PAUSE", "Hagarara", "ESC"}};
  for (size_t i = 0; i < rows.size(); i++) {
    float y = 130 + i * 34.f;
    float w = text(rows[i][0], gfx_.ui, 19, {170, y}, sf::Color(255, 210, 160), 0, 0, sf::Color::Black, 1.5f);
    if (!rows[i][1].empty()) text("(" + rows[i][1] + ")", gfx_.italic, 15, {170 + w + 10, y + 3}, sf::Color(220, 220, 220, 200));
    text(rows[i][2], gfx_.ui, 18, {560, y}, sf::Color::White);
  }
  textWrapped("Each villain has unique powers and an arena hazard. Watch for glowing circles on the ground, they warn of eruptions. "
              "Lose a fight? Read the tip, change hero, and try again. Restore each piece of the Drum of Unity in the Ingoma rhythm game "
              "(keys J K L or A S D) to grow stronger.", gfx_.italic, 16, {W / 2, 552}, 1000, sf::Color(215, 210, 200), 22, .5f);
}

// Movie-style rolling credits with the whole cast.
void Game::drawCredits() {
  sf::RenderTarget& rt = *rt_;
  drawBack(menuStage_, 1200 + time_ * 10, 1, 360);
  sf::RectangleShape dim({W, H}); dim.setFillColor(sf::Color(0, 0, 0, 185)); rt.draw(dim);
  float y = H - modeT_ * 48.f;
  float total = 0;
  auto head = [&](const std::string& a, float size, sf::Color c, float gap) { if (y > -80 && y < H + 20) text(a, gfx_.title, size, {W / 2, y}, c, .5f, 2); y += gap; total += gap; };
  auto line = [&](const std::string& a, const std::string& b) {
    if (y > -80 && y < H + 20) {
      text(a, gfx_.ui, 16, {W / 2, y}, sf::Color(255, 200, 140), .5f, 0, sf::Color::Black, 3);
      text(b, gfx_.title, 26, {W / 2, y + 24}, sf::Color::White, .5f);
    }
    y += 78; total += 78;
  };
  head("IGIHU", 90, sf::Color(250, 240, 225), 120);
  if (y > -80 && y < H) text(data_.tagline, gfx_.italic, 24, {W / 2, y - 10}, sf::Color(255, 210, 150), .5f);
  y += 70;
  line("ASHERI PICTURES PRESENTS", "A STORY BASED GAME BY ASHERI LUCKY DAVID");
  line("CLASS", "Y2A");
  line("SCHOOL", "RWANDA CODING ACADEMY");
  line("STORY, DESIGN & CHARACTER ART", "ASHERI LUCKY DAVID");
  y += 30;
  head("THE CAST", 40, sf::Color(255, 215, 150), 70);
  std::vector<const FighterDef*> cast;
  for (auto& h : data_.heroes) cast.push_back(&h);
  for (auto& lv : data_.levels) cast.push_back(&data_.villains[lv.villain]);
  for (size_t i = 0; i < cast.size(); i += 2) {
    for (size_t k = 0; k < 2 && i + k < cast.size(); k++) {
      const FighterDef* d = cast[i + k];
      float x = k == 0 ? W / 2 - 330 : W / 2 + 40;
      if (y > -140 && y < H + 20) {
        portraitAt(d->portrait, sf::FloatRect({x, y}, {80, 104}), 1.f, false, d->rim);
        text(d->name, gfx_.title, 20, {x + 96, y + 20}, sf::Color::White);
        text("(" + d->kin + ")", gfx_.italic, 15, {x + 96, y + 52}, alpha(d->rim, .9f));
      }
    }
    y += 122; total += 122;
  }
  y += 40;
  line("ENGINE", "C++20  -  SFML 3  -  GLSL  -  Python  -  JSON");
  line("MUSIC & SOUND  (Umuziki n'amajwi)", "Composed and synthesised in code");
  line("FONTS", "UnifrakturMaguntia  &  Pirata One  (Open Font Licence)");
  line("FILMED ON LOCATION IN  (Ahantu)", "Kigali - Nyungwe - Kivu - Nyanza - Huye - Virunga");
  y += 60;
  if (y > -80 && y < H) text("Murakoze gukina - Thank you for playing", gfx_.title, 34, {W / 2, y}, sf::Color(255, 220, 160), .5f, 2);
  y += 200;
  if (y < -40) modeT_ = 0;   // loop the roll
  text("ESC  back", gfx_.ui, 13, {W - 30, H - 30}, sf::Color(170, 160, 150), 1.f);
}

}  // namespace ig
