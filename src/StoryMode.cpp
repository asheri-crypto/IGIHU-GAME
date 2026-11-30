// IGIHU - story mode: cinematic scenes, portrait dialogue boxes and the campaign flow.
#include "Game.hpp"
#include <sstream>

namespace ig {

const FighterDef* Game::speakerDef(const std::string& who) const {
  if (who.empty()) return nullptr;
  if (who == "HERO") return &data_.heroes[hero_];
  if (who == "VILLAIN") return &data_.villains[data_.levels[level_].villain];
  return data_.byId(who);
}

void Game::startStory(std::vector<Line> lines, std::function<void()> done) {
  lines_ = std::move(lines); slideIdx_ = 0; storyDone_ = std::move(done);
  if (lines_.empty()) { if (storyDone_) storyDone_(); return; }
  sHero_ = Fighter(&data_.heroes[hero_], 0, 1, 0);
  sPartner_ = Fighter(&data_.heroes[1 - hero_], 0, 1, 0);
  const FighterDef* v = storyMixed_ ? data_.byId("masked_herald") : &data_.villains[data_.levels[level_].villain];
  sVillain_ = Fighter(v, 0, -1, 1);
  sShadows_.clear();
  for (const char* id : {"fallen_count", "warlord", "frost_enchantress", "ogre_chieftain", "dread_queen", "shadow_general"})
    if (const FighterDef* d = data_.byId(id)) sShadows_.emplace_back(d, 0, -1, 1);
  audio_.playMusic(Track::Story, 2.f);
  setMode(Mode::Story);
  setupSlide();
}

void Game::setupSlide() {
  const Line& l = lines_[slideIdx_];
  slideT_ = 0; typed_ = 0; slideFade_ = 1; storyShot_ = 0;
  StageId st = storyStageId_;
  if (storyMixed_) {
    static const StageId cycle[] = {StageId::Kigali, StageId::Nyanza, StageId::Nyungwe, StageId::Kivu};
    if (l.scene == "villain") st = StageId::Kalisimbi;
    else if (l.scene == "legend") st = StageId::Nyanza;
    else if (l.scene == "heroes" || l.scene == "triumph") st = StageId::Kigali;
    else st = cycle[slideIdx_ % 4];
  }
  storyStage_.init(st, storyMixed_ ? "" : storyWeather_);
  storyStage_.left = -2000; storyStage_.right = 5000;
  if (l.scene == "reveal") { audio_.play(Sfx::Gong, .8f, .55f); audio_.play(Sfx::SlowMo, .5f, .6f); }
  if (l.scene == "river" || l.scene == "boat") audio_.play(Sfx::Splash, .5f, .9f);
  if (!l.voice.empty()) audio_.playVoice(l.voice);
  else audio_.stopVoice();
}

void Game::updateStory(float dt) {
  if (lines_.empty()) return;
  const Line& l = lines_[slideIdx_];
  slideT_ += dt; slideFade_ = std::max(0.f, slideFade_ - dt * .9f); cutFlash_ = std::max(0.f, cutFlash_ - dt);
  storyStage_.update(dt);
  const float speeds[] = {16.f, 26.f, 45.f};   // characters per second
  size_t total = l.text.size();
  float before = typed_;
  typed_ = std::min(float(total), typed_ + dt * speeds[settings_.textSpeed]);
  typeTick_ += typed_ - before;
  if (typeTick_ >= 3) { typeTick_ = 0; audio_.play(Sfx::Type, .35f, rnd(.9f, 1.2f)); }
  Intent none;
  for (Fighter* f : {&sHero_, &sPartner_, &sVillain_}) f->update(dt, none, sPartner_, audio_, hits_, spawns_, -5000, 5000);
  for (auto& f : sShadows_) f.update(dt, none, sHero_, audio_, hits_, spawns_, -5000, 5000);

  float readTime = float(total) / speeds[settings_.textSpeed] + 6.f;   // time to read, then breathe
  bool autoNext = (!test_.empty() && slideT_ > 4.f) || (l.speaker.empty() && slideT_ > readTime);
  if (autoNext) typed_ = float(total);
  if (back()) { audio_.stopVoice(); auto d = storyDone_; storyMixed_ = false; d(); return; }
  if (confirm() || click_ || autoNext) {
    if (typed_ < total) typed_ = float(total);
    else if (slideIdx_ + 1 < lines_.size()) { slideIdx_++; audio_.play(Sfx::UiMove, .5f); setupSlide(); }
    else { audio_.stopVoice(); auto d = storyDone_; storyMixed_ = false; d(); }
  }
}

// ------------------------------------------------------------------ cinematic props
void Game::drawRiver(sf::RenderTarget& rt, float x0, float x1, bool abyss, float camX) {
  // water (or a misty drop for the canopy walkway) cut into the ground
  sf::VertexArray w(sf::PrimitiveType::TriangleStrip);
  sf::Color top = abyss ? sf::Color(20, 40, 30) : sf::Color(40, 70, 95), bot = abyss ? sf::Color(5, 10, 8) : sf::Color(12, 24, 40);
  w.append({{x0, GROUND_Y + 2}, top}); w.append({{x1, GROUND_Y + 2}, top});
  w.append({{x0, GROUND_Y + 300}, bot}); w.append({{x1, GROUND_Y + 300}, bot});
  rt.draw(w);
  if (!abyss) {
    sf::VertexArray rip(sf::PrimitiveType::Lines);
    for (int i = 0; i < 60; i++) {
      float x = x0 + std::fmod(i * 97.f + time_ * (30 + i % 3 * 20), x1 - x0), y = GROUND_Y + 14 + (i % 7) * 12.f;
      float l = 12 + (i % 4) * 8;
      rip.append({{x, y}, sf::Color(200, 220, 255, 90)}); rip.append({{x + l, y}, sf::Color(200, 220, 255, 0)});
    }
    rt.draw(rip, sf::BlendAdd);
  } else {
    for (int i = 0; i < 8; i++) {   // tree tops far below
      sf::CircleShape c(60 + i % 3 * 20.f, 16); c.setOrigin({70, 70}); c.setPosition({x0 + 60 + i * (x1 - x0) / 8.f, GROUND_Y + 140 + (i % 2) * 30.f});
      c.setFillColor(sf::Color(16, 36, 26)); rt.draw(c);
    }
    sf::Sprite f(gfx_.band); f.setTextureRect(sf::IntRect({int(time_ * 20), 0}, {1400, 128})); f.setScale({(x1 - x0) / 1400.f, 1.2f});
    f.setPosition({x0, GROUND_Y + 40}); f.setColor(sf::Color(200, 220, 210, 140)); rt.draw(f);
  }
  // wooden bridge: planks, posts and sagging rope rails
  sf::Color wood(70, 46, 28), rope(120, 96, 60);
  for (float x = x0 - 30; x < x1 + 30; x += 14) {
    sf::RectangleShape pl({12, 7}); pl.setPosition({x, GROUND_Y - 3}); pl.setFillColor(mix(wood, sf::Color(90, 60, 36), std::fmod(x, 3.f) / 3.f)); rt.draw(pl);
  }
  for (float x = x0 - 30; x < x1 + 40; x += 160) {
    sf::RectangleShape post({8, abyss ? 70.f : 140.f}); post.setPosition({x, GROUND_Y - 62}); post.setFillColor(sf::Color(50, 32, 20)); rt.draw(post);
  }
  for (float h : {-60.f, -34.f}) {
    sf::VertexArray r(sf::PrimitiveType::LineStrip);
    for (int i = 0; i <= 40; i++) { float u = i / 40.f, x = lerp(x0 - 30, x1 + 30, u); r.append({{x, GROUND_Y + h + std::sin(std::fmod(u * 6.f, 1.f) * PI) * 10.f}, rope}); }
    rt.draw(r);
  }
  (void)camX;
}

void Game::drawBoat(sf::RenderTarget& rt, V2 at, float t) {
  float bob = std::sin(t * 2.f) * 3.f;
  sf::ConvexShape hull(6);
  hull.setPoint(0, at + V2{-170, -14 + bob}); hull.setPoint(1, at + V2{170, -20 + bob}); hull.setPoint(2, at + V2{150, 6 + bob});
  hull.setPoint(3, at + V2{100, 18 + bob}); hull.setPoint(4, at + V2{-110, 18 + bob}); hull.setPoint(5, at + V2{-155, 4 + bob});
  hull.setFillColor(sf::Color(64, 40, 26)); hull.setOutlineThickness(2); hull.setOutlineColor(sf::Color(20, 12, 8)); rt.draw(hull);
  sf::RectangleShape rim({330, 4}); rim.setPosition(at + V2{-165, -17 + bob}); rim.setFillColor(sf::Color(110, 76, 44)); rt.draw(rim);
  // oar sweeping through the water
  float oa = std::sin(t * 2.2f) * .5f;
  sf::Vertex oar[2] = {{at + V2{40, -40 + bob}, sf::Color(90, 62, 36)}, {at + V2{40 + std::sin(oa) * 120, 40 + bob}, sf::Color(90, 62, 36)}};
  rt.draw(oar, 2, sf::PrimitiveType::Lines);
}

void Game::drawCampfire(sf::RenderTarget& rt, V2 at, float t) {
  for (int k = -1; k <= 1; k += 2) { sf::RectangleShape log({60, 9}); log.setOrigin({30, 4}); log.setPosition(at + V2{0, -4}); log.setRotation(sf::degrees(k * 18.f)); log.setFillColor(sf::Color(60, 36, 20)); rt.draw(log); }
  for (int k = 0; k < 5; k++) {
    float h = 34 + 14 * std::sin(t * 9 + k * 1.7f), w = 12 - k * 1.5f, x = (k - 2) * 6.f;
    sf::ConvexShape fl(3); fl.setPoint(0, at + V2{x - w, -6}); fl.setPoint(1, at + V2{x + std::sin(t * 7 + k) * 4, -6 - h}); fl.setPoint(2, at + V2{x + w, -6});
    fl.setFillColor(k % 2 ? sf::Color(255, 200, 80, 220) : sf::Color(255, 120, 40, 220)); rt.draw(fl, sf::BlendAdd);
  }
  sf::Sprite g(gfx_.glow); g.setOrigin({64, 64}); g.setScale({4.5f, 3.f}); g.setPosition(at + V2{0, -30});
  g.setColor(sf::Color(255, 150, 60, std::uint8_t(120 + 30 * std::sin(t * 11)))); rt.draw(g, sf::BlendAdd);
  if (rnd(0, 1) < .3f) {
    Particle& p = storyStage_.ambient.spawn();
    p = Particle{at + V2{rnd(-10, 10), -30}, {rnd(-20, 20), rnd(-120, -60)}, 1.2f, 1.2f, rnd(2, 4), 0, -20, 0, sf::Color(255, rndi(120, 200), 60, 230), 0};
  }
}

void Game::drawScene(const Line& l, float t) {
  sf::RenderTarget& rt = *rt_;
  const std::string& sc = l.scene;
  const LevelDef& lv = data_.levels[level_];
  sf::Color tint = storyMixed_ ? sf::Color(235, 235, 245) : lv.tint;
  // --- camera per shot
  float camX = 1200 + (slideIdx_ % 2 ? -1 : 1) * (t * 8.f - 60);
  float zoom = 1.08f + t * .012f;
  float walkX = 620 + t * 62.f;    // travelling heroes (slow, steady walk)
  if (sc == "villain") zoom = 1.18f + t * .015f;
  if (sc == "face" || sc == "heroes") zoom = 1.2f + t * .01f;
  if (sc == "walk" || sc == "river" || sc == "bridge") { camX = walkX + 160; zoom = 1.12f; }
  if (sc == "boat") { camX = 900 + t * 45.f; zoom = 1.05f; }
  if (sc == "camp") { camX = 1200; zoom = 1.3f + t * .01f; }
  if (sc == "reveal") { camX = 1200 + t * 12.f; zoom = 1.05f + std::min(t, 12.f) * .015f; }
  if (sc == "approach") { camX = 1250; zoom = 1.15f + t * .015f; }
  // ---- film camera: every few seconds the shot cuts to a new angle (wide, close-up, over-the-shoulder...)
  const float baseCamX = camX;
  enum Cam { Med, Wide, Close, Over, Low, High };
  auto who = [&]() -> V2 {   // where the speaker stands (head height), used to frame close-ups
    const FighterDef* sp = speakerDef(l.speaker);
    bool villainTalks = sp && !sp->hero;
    bool partnerTalks = sp && sp->hero && sp != sHero_.def;
    float x = baseCamX;
    if (sc == "face") x = villainTalks ? baseCamX + 180 : partnerTalks ? baseCamX - 300 : baseCamX - 170;
    else if (sc == "heroes") x = partnerTalks ? baseCamX + 70 : baseCamX - 90;
    else if (sc == "villain") x = baseCamX + 20;
    else if (sc == "aftermath") x = villainTalks ? baseCamX + 140 : baseCamX - 120;
    else if (sc == "triumph") x = baseCamX - 80;
    else if (sc == "walk" || sc == "river" || sc == "bridge") x = walkX;
    else if (sc == "boat") x = 900 + t * 45.f + 50;
    else if (sc == "camp") x = partnerTalks ? 1290 : 1110;
    else if (sc == "approach") x = villainTalks ? baseCamX + 80 : baseCamX - 170;
    float h = (sp ? sp->build.s : 1.3f) * 150.f;
    return {x, GROUND_Y - h};
  };
  std::vector<Cam> plan = {Med};
  if (sc == "face") plan = {Med, Close, Over, Low};
  else if (sc == "heroes") plan = {Wide, Close, Med};
  else if (sc == "villain") plan = {Low, Close, Wide};
  else if (sc == "walk" || sc == "river" || sc == "bridge") plan = {Med, High, Close, Low};
  else if (sc == "boat") plan = {Wide, Med, Close};
  else if (sc == "camp") plan = {High, Close, Over, Med};
  else if (sc == "approach") plan = {Med, Low, Close};
  else if (sc == "aftermath") plan = {Med, Close, Wide};
  else if (sc == "triumph") plan = {Low, High};
  else if (sc == "landscape" || sc == "legend") plan = {Wide, High};
  // One continuous camera per line: the angle is chosen once for the whole line and only drifts
  // slowly. Conversations frame whoever is speaking; the next line may answer from another angle.
  bool talking = !l.speaker.empty() && (sc == "face" || sc == "heroes" || sc == "camp" || sc == "approach" ||
                                         sc == "villain" || sc == "aftermath" || sc == "triumph");
  if (talking) plan = {Close, Over, Close};
  if (sc == "reveal") plan = {Med};
  int shot = int(slideIdx_) % int(plan.size());
  float st = clampf(t / 14.f, 0, 1);   // very slow push-in across the whole line
  float camY = GROUND_Y - (480.f - 360.f) / zoom;
  V2 tgt = who();
  switch (plan[shot]) {
    case Med: break;
    case Wide: zoom = .82f + st * .05f; camY = GROUND_Y - (530.f - 360.f) / zoom; break;
    case Close: zoom = 2.2f + st * .12f; camX = tgt.x + (tgt.x < baseCamX ? 40.f : -40.f); camY = tgt.y + 22; break;
    case Over: zoom = 1.6f + st * .08f; camX = lerp(tgt.x, baseCamX, .45f); camY = tgt.y + 70; break;
    case Low: zoom = 1.4f + st * .05f; camX = tgt.x; camY = GROUND_Y - (690.f - 360.f) / zoom; break;
    case High: zoom = .74f; camY = GROUND_Y - (600.f - 360.f) / zoom - (1 - st) * 90.f; break;
  }
  zoom *= 1.f + st * .02f;
  drawBack(storyStage_, camX, zoom, camY);
  rt.setView(sf::View(V2{camX, camY}, V2{W / zoom, H / zoom}));
  storyStage_.drawGround(rt, gfx_);
  lensX_ = camX;
  camX = baseCamX;   // actors stay anchored to the scene, only the lens moves
  auto clipFor = [](PoseName pn) -> const char* {
    switch (pn) {
      case PoseName::Stand: return "stand"; case PoseName::Look: return "look"; case PoseName::Raise: return "raise";
      case PoseName::Bow: return "bow"; case PoseName::Kneel: return "kneel"; case PoseName::KO: return "defeat";
      case PoseName::Victory: return "victory"; case PoseName::Block: return "block"; case PoseName::Crouch: return "crouch";
      case PoseName::Cast: return "cast"; default: return "idle";
    }
  };
  auto place = [&](Fighter& f, float x, int face, PoseName pn, float a = 1, const Pose* custom = nullptr, float y = GROUND_Y) {
    f.pos = {x, y}; f.facing = face; f.alphaMul = a;
    f.setPoseOverride(custom ? custom : &namedPose(pn), custom ? "walk" : clipFor(pn));
    f.update(0, {}, sPartner_, audio_, hits_, spawns_, -5000, 5000);
    f.drawShadow(rt); f.draw(rt, gfx_.glow, time_, tint);
  };
  auto walkers = [&](float x, float phase, float y = GROUND_Y) {
    Pose a = walkPose(phase), b = walkPose(phase + 2.2f);
    place(sPartner_, x - 95, 1, PoseName::Stand, 1, &b, y);
    place(sHero_, x, 1, PoseName::Stand, 1, &a, y);
    int step = int(phase / PI);
    if (step != stepCount_) { stepCount_ = step; audio_.play(Sfx::Land, .18f, rnd(1.2f, 1.5f)); }
  };
  if (sc == "heroes") { place(sPartner_, camX + 70, -1, PoseName::Stand); place(sHero_, camX - 90, 1, PoseName::Look); }
  else if (sc == "face") {
    place(sPartner_, camX - 300, 1, PoseName::Stand, .9f);
    place(sHero_, camX - 170, 1, PoseName::Idle); place(sVillain_, camX + 180, -1, PoseName::Idle);
  } else if (sc == "villain") {
    if (storyMixed_ && slideIdx_ >= 4)
      for (size_t i = 0; i < sShadows_.size(); i++)
        place(sShadows_[i], camX - 480 + i * 190.f + (i >= 3 ? 190.f : 0.f), i < 3 ? 1 : -1, PoseName::Stand, .55f + .2f * std::sin(time_ + i));
    place(sVillain_, camX + 20, -1, PoseName::Raise);
  } else if (sc == "aftermath") {
    place(sVillain_, camX + 140, -1, PoseName::KO, std::max(.15f, 1 - t / 6.f));
    place(sHero_, camX - 120, 1, PoseName::Stand);
    if (rnd(0, 1) < .4f) {
      Particle& p = storyStage_.ambient.spawn();
      p = Particle{sVillain_.j.chest + V2{rnd(-40, 40), rnd(-30, 30)}, {rnd(-20, 40), rnd(-80, -20)}, 2, 2, rnd(10, 20), 0, 0, 0, sf::Color(220, 220, 240, 110), 3};
    }
  } else if (sc == "triumph") { place(sPartner_, camX + 80, -1, PoseName::Victory); place(sHero_, camX - 80, 1, PoseName::Victory); }
  else if (sc == "walk") walkers(walkX, t * 4.2f);
  else if (sc == "river" || sc == "bridge") {
    drawRiver(rt, 900, 1900, sc == "bridge", camX);
    walkers(walkX, t * 4.2f);
  } else if (sc == "boat") {
    drawRiver(rt, camX - 1400, camX + 1400, false, camX);
    float bx = 900 + t * 45.f, bob = std::sin(t * 2.f) * 3.f;
    place(sPartner_, bx - 60, 1, PoseName::Stand, 1, nullptr, GROUND_Y - 14 + bob);
    place(sHero_, bx + 50, 1, PoseName::Look, 1, nullptr, GROUND_Y - 16 + bob);
    drawBoat(rt, {bx, GROUND_Y}, t);
  } else if (sc == "camp") {
    V2 fire{1200, GROUND_Y};
    place(sHero_, 1110, 1, PoseName::Kneel);
    place(sPartner_, 1290, -1, PoseName::Kneel);
    drawCampfire(rt, fire, time_);
  } else if (sc == "reveal") {
    place(sPartner_, camX - 330, 1, PoseName::Look);
    place(sHero_, camX - 230, 1, PoseName::Look);
    // the villain far away on a ridge, half hidden in fog
    const float k = 2.4f;   // distance scale
    V2 vScreen{W * .72f, H * .47f};
    V2 vWorld{8000, GROUND_Y};
    V2 c = vWorld - (vScreen - V2{W / 2, H / 2}) * k;
    rt.setView(sf::View(c, V2{W * k, H * k}));
    sf::ConvexShape ridge(4);
    ridge.setPoint(0, vWorld + V2{-900, 40}); ridge.setPoint(1, vWorld + V2{-300, 0}); ridge.setPoint(2, vWorld + V2{400, 0}); ridge.setPoint(3, vWorld + V2{1000, 60});
    ridge.setFillColor(shade(stageInfo(storyStage_.id).hillNear, .8f)); rt.draw(ridge);
    sVillain_.pos = vWorld; sVillain_.facing = -1; sVillain_.alphaMul = std::min(1.f, t * .6f);
    sVillain_.setPoseOverride(&namedPose(PoseName::Stand), "stand");
    sVillain_.update(0, {}, sPartner_, audio_, hits_, spawns_, -99999, 99999);
    sVillain_.draw(rt, gfx_.glow, time_, mul(tint, sf::Color(150, 150, 170)));
    for (int i = 0; i < 4; i++) {
      sf::Sprite p(gfx_.puff); p.setOrigin({128, 128}); p.setScale({3.2f, 1.2f});
      p.setPosition(vWorld + V2{(i - 1.5f) * 260.f + std::sin(time_ * .4f + i) * 60.f, -40.f});
      p.setColor(alpha(stageInfo(storyStage_.id).fog, .55f)); rt.draw(p);
    }
    rt.setView(sf::View(V2{lensX_, camY}, V2{W / zoom, H / zoom}));
  } else if (sc == "approach") {
    float hx = std::min(camX - 170, camX - 520 + t * 75.f);
    bool walking = hx < camX - 170;
    if (walking) walkers(hx, t * 4.2f);
    else { place(sPartner_, hx - 95, 1, PoseName::Stand); place(sHero_, hx, 1, PoseName::Idle); }
    place(sVillain_, camX + 230, -1, PoseName::Idle);
  }
  rt.setView(sf::View(sf::FloatRect({0, 0}, {W, H})));
  storyStage_.drawFront(rt, gfx_, lensX_, zoom);
  if (cutFlash_ > 0) { sf::RectangleShape f({W, H}); f.setFillColor(sf::Color(0, 0, 0, std::uint8_t(255 * clampf(cutFlash_ / .14f, 0, 1)))); rt.draw(f); }
  if (sc == "camp") {   // warm firelight, darker surroundings
    lights_.push_back({{W / 2, 470}, 520.f, 1.3f, sf::Color(255, 150, 70)});
    ambient_ = .5f;
  }
  if (!l.caption.empty()) {   // location caption, like a film title card
    float a = clampf(t * 1.5f, 0, 1) * clampf(4.5f - t, 0, 1);
    imigongo(118, 7, sf::Color(255, 205, 140), .6f * a, 60, 420);
    text(l.caption, gfx_.title, 34, {60, 72}, alpha(sf::Color(255, 240, 220), a), 0, 2, sf::Color::Black, 1.5f);
  }
}

void Game::drawStory() {
  sf::RenderTarget& rt = *rt_;
  const Line& l = lines_[slideIdx_];
  drawScene(l, slideT_);
  // letterbox
  float bar = 54 * easeOut(std::min(1.f, modeT_ * 1.5f));
  sf::RectangleShape b({W, bar}); b.setFillColor(sf::Color::Black); rt.draw(b);

  const FighterDef* sp = speakerDef(l.speaker);
  std::string shown = l.text.substr(0, size_t(typed_));
  float in = easeOut(std::min(1.f, slideT_ * 3.f));
  if (sp) {
    // dialogue box with the speaker's portrait; heroes on the left, villains on the right
    bool right = !sp->hero;
    sf::FloatRect box({40, 520 + (1 - in) * 30}, {W - 80, 170});
    panel(box, .93f * in, sp->rim);
    imigongo(box.position.y - 7, 7, sp->rim, .55f * in, box.position.x + 20, box.position.x + box.size.x - 20);
    float px = right ? box.position.x + box.size.x - 190 : box.position.x + 20;
    sf::FloatRect pr({px, box.position.y - 60}, {170, 215});
    sf::Sprite glow(gfx_.glow); glow.setOrigin({64, 64}); glow.setScale({2.6f, 2.6f}); glow.setPosition(pr.position + pr.size * .5f);
    glow.setColor(alpha(sp->rim, .25f * in)); rt.draw(glow, sf::BlendAdd);
    portraitAt(sp->portrait, pr, in, false, sp->rim);
    float tx = right ? box.position.x + 30 : box.position.x + 210;
    float nw = text(sp->name, gfx_.title, 22, {tx, box.position.y + 16}, alpha(sp->rim, in), 0, 1.5f, sf::Color::Black, 2);
    text("(" + sp->kin + ")  -  " + sp->title, gfx_.italic, 15, {tx + nw + 14, box.position.y + 22}, alpha(sf::Color(220, 212, 200), in));
    textWrapped(shown, gfx_.ui, 21, {tx, box.position.y + 56}, box.size.x - 260, alpha(sf::Color(245, 240, 232), in), 29);
  } else {
    // narrator: centred cinematic text
    sf::VertexArray grad(sf::PrimitiveType::TriangleStrip);
    grad.append({{0, H - 250}, sf::Color(0, 0, 0, 0)}); grad.append({{W, H - 250}, sf::Color(0, 0, 0, 0)});
    grad.append({{0, H - 60}, sf::Color(0, 0, 0, 215)}); grad.append({{W, H - 60}, sf::Color(0, 0, 0, 215)});
    grad.append({{0, H}, sf::Color(0, 0, 0, 230)}); grad.append({{W, H}, sf::Color(0, 0, 0, 230)});
    rt.draw(grad);
    imigongo(H - 175, 8, sf::Color(255, 205, 140), .5f * in, 340, 940);
    textWrapped(shown, gfx_.italic, 25, {W / 2, H - 150}, 980, alpha(sf::Color(245, 240, 230), in), 34, .5f);
  }
  if (typed_ >= l.text.size()) text("ENTER  >", gfx_.ui, 15, {W - 50, H - 26}, alpha(sf::Color(255, 220, 160), .5f + .5f * std::sin(time_ * 4)), 1.f);
  text("ESC  skip (simbuka)", gfx_.ui, 13, {50, H - 26}, sf::Color(180, 180, 180, 150));
  // progress dots
  for (size_t i = 0; i < lines_.size(); i++) {
    sf::CircleShape d(3); d.setOrigin({3, 3}); d.setPosition({W / 2 - lines_.size() * 6.f + i * 12.f, 30});
    d.setFillColor(i == slideIdx_ ? sf::Color(255, 200, 120) : sf::Color(255, 255, 255, 70)); rt.draw(d);
  }
  if (slideFade_ > 0) dimAll(sf::Color(0, 0, 0, std::uint8_t(200 * slideFade_)));
}

// ------------------------------------------------------------------ campaign flow
void Game::beginLevel(int level) {
  level_ = level;
  int act = actOf(level);
  const ActDef& A = data_.acts[act];
  const LevelDef& L = data_.levels[level];
  std::vector<Line> lines;
  if (A.levels.front() == level) lines.insert(lines.end(), A.intro.begin(), A.intro.end());
  // chapter title card, the briefing (who needs help and why), then the mission itself
  if (!L.chapter.empty()) lines.push_back({"", L.chapter + ".", "", "landscape", L.chapter});
  lines.insert(lines.end(), L.brief.begin(), L.brief.end());
  lines.push_back({"", "MISSION (Ubutumwa): " + L.missionGoal, "", "heroes", ""});
  lines.insert(lines.end(), L.journey.begin(), L.journey.end());
  lines.insert(lines.end(), L.before.begin(), L.before.end());
  storyMixed_ = false; storyStageId_ = A.stage; storyWeather_ = L.weather;
  startStory(lines, [this] { startFight(); });
}

void Game::afterVictory() {
  settings_.unlocked = std::max(settings_.unlocked, std::min(21, level_ + 2));
  settings_.save(settingsPath_);
  int act = actOf(level_);
  const ActDef& A = data_.acts[act];
  const LevelDef& L = data_.levels[level_];
  storyMixed_ = false; storyStageId_ = A.stage; storyWeather_ = L.weather;
  bool lastOfAct = A.levels.back() == level_;
  mapSel_ = std::min(settings_.unlocked, 20) - 1;
  startStory(L.after, [this, act, lastOfAct] {
    if (lastOfAct) startRhythm(act, settings_.drums <= act);
    else { setMode(Mode::Map); audio_.playMusic(Track::Story, 2.f); }
  });
}

}  // namespace ig
