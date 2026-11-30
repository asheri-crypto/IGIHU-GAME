// IGIHU - Ingoma rhythm game: play the three sacred drums in time to restore the Drum of Unity.
#include "Game.hpp"

namespace ig {

namespace {
constexpr float kHitY = 560.f, kTopY = 90.f, kApproach = 1.6f;
constexpr float kPerfect = .06f, kGood = .14f;
const float kLaneX[3] = {W / 2 - 220, W / 2, W / 2 + 220};
const sf::Color kLaneCol[3] = {{255, 110, 60}, {255, 205, 90}, {170, 220, 255}};
const char* kLaneName[3] = {"BIG DRUM", "MIDDLE DRUM", "HIGH DRUM"};
}  // namespace

void Game::startRhythm(int act, bool reward) {
  rhythmAct_ = std::clamp(act, 0, 4); rhythmReward_ = reward;
  notes_.clear();
  perfects_ = goods_ = misses_ = rhythmCombo_ = rhythmBest_ = 0;
  judgeT_ = 0; rhythmPassed_ = false;
  for (float& f : laneFlash_) f = 0;
  // Build the chart: one 8-slot pattern per bar, harder pools for later acts.
  static const char* easy[] = {"B...M...", "B...B.M.", "B.M.H...", "B...H.M.", "B.B.M...", "M...B.H."};
  static const char* med[]  = {"B.M.H.M.", "B..MB.H.", "B.HMB...", "BM..BMH.", "B.M.B.MH", "H.M.B.B."};
  static const char* hard[] = {"BMH.BMHM", "B.MHB.HM", "BHMHB.MH", "BBM.HHM.", "BMBMH.HM", "B.BMHMH."};
  std::mt19937 g(1000u + unsigned(rhythmAct_));
  const float beat = 60.f / rhythmBpm(rhythmAct_), bar = beat * 4;
  for (int b = 2; b < kRhythmBars - 1; b++) {
    float r = std::uniform_real_distribution<float>(0, 1)(g);
    float hardP = rhythmAct_ * .18f + (b > kRhythmBars / 2 ? .15f : 0.f), medP = .35f + rhythmAct_ * .12f;
    const char** pool = r < hardP ? hard : r < hardP + medP ? med : easy;
    const char* pat = pool[std::uniform_int_distribution<int>(0, 5)(g)];
    for (int k = 0; k < 8; k++) {
      int lane = pat[k] == 'B' ? 0 : pat[k] == 'M' ? 1 : pat[k] == 'H' ? 2 : -1;
      if (lane >= 0) notes_.push_back({b * bar + k * beat * .5f, lane});
    }
  }
  rhythmLen_ = notes_.empty() ? 10.f : notes_.back().time + 2.5f;
  menuStage_.init(data_.acts[rhythmAct_].stage);
  audio_.playMusic(Track::None, .1f);
  audio_.playMusic(rhythmTrack(rhythmAct_), .05f, false);
  setMode(Mode::Rhythm);
}

void Game::updateRhythm(float dt) {
  menuStage_.update(dt);
  for (float& f : laneFlash_) f = std::max(0.f, f - dt * 4);
  judgeT_ = std::max(0.f, judgeT_ - dt);
  float t = audio_.musicPosition();
  if (back()) { setMode(Mode::Map); audio_.playMusic(Track::Story, 2.f); return; }
  using K = sf::Keyboard::Key;
  const K keys[3][3] = {{K::J, K::A, K::Left}, {K::K, K::S, K::Down}, {K::L, K::D, K::Right}};
  auto judge = [&](const char* en, const char* kin, sf::Color c) { judge_ = en; judgeKin_ = kin; judgeCol_ = c; judgeT_ = .6f; };
  for (int lane = 0; lane < 3; lane++) {
    bool hit = false;
    for (K k : keys[lane]) hit |= pressed(k);
    if (!test_.empty()) {  // auto-play in test mode
      for (auto& n : notes_) if (n.state == 0 && n.lane == lane && std::abs(n.time - t) < .03f) hit = true;
    }
    if (!hit) continue;
    laneFlash_[lane] = 1;
    audio_.play(lane == 0 ? Sfx::DrumBig : lane == 1 ? Sfx::DrumMid : Sfx::DrumHigh, 1.f, rnd(.98f, 1.02f), (lane - 1) * .4f);
    Note* best = nullptr; float bestD = kGood;
    for (auto& n : notes_) if (n.state == 0 && n.lane == lane && std::abs(n.time - t) < bestD) { bestD = std::abs(n.time - t); best = &n; }
    if (best) {
      best->state = 1; rhythmCombo_++; rhythmBest_ = std::max(rhythmBest_, rhythmCombo_);
      if (bestD < kPerfect) { perfects_++; judge("PERFECT", "Byiza cyane", sf::Color(255, 220, 120)); }
      else { goods_++; judge("GOOD", "Byiza", sf::Color(170, 230, 255)); }
      fx_.burst({kLaneX[lane], kHitY}, kLaneCol[lane], bestD < kPerfect ? 30 : 15, 420);
    }
  }
  for (auto& n : notes_)
    if (n.state == 0 && t - n.time > kGood) { n.state = 2; misses_++; rhythmCombo_ = 0; judge("MISS", "Wahushije", sf::Color(230, 90, 90)); }
  fx_.update(dt);
  bool finished = t > rhythmLen_ || (modeT_ > 3 && audio_.currentTrack() == rhythmTrack(rhythmAct_) && t <= 0.001f && modeT_ > rhythmLen_);
  if (finished) {
    float total = float(std::max<size_t>(1, notes_.size()));
    float acc = (perfects_ + goods_ * .6f) / total;
    rhythmPassed_ = acc >= .6f;
    if (rhythmPassed_ && rhythmReward_ && settings_.drums == rhythmAct_) { settings_.drums++; settings_.save(settingsPath_); }
    audio_.play(rhythmPassed_ ? Sfx::Victory : Sfx::Defeat, .9f);
    setMode(Mode::RhythmResult);
  }
}

static void drawIngoma(sf::RenderTarget& rt, V2 base, float w, float h, sf::Color accent, float flash) {
  // tall drum: tapered wooden body with imigongo bands, stretched skin on top
  sf::ConvexShape body(4);
  body.setPoint(0, base + V2{-w * .5f, -h}); body.setPoint(1, base + V2{w * .5f, -h});
  body.setPoint(2, base + V2{w * .32f, 0}); body.setPoint(3, base + V2{-w * .32f, 0});
  body.setFillColor(sf::Color(96, 56, 32)); body.setOutlineThickness(2); body.setOutlineColor(sf::Color(40, 22, 12)); rt.draw(body);
  sf::VertexArray zig(sf::PrimitiveType::Triangles);
  for (int band = 0; band < 2; band++) {
    float y = base.y - h * (.35f + band * .3f), ww = w * (.42f + band * .05f);
    for (float x = -ww; x < ww - 12; x += 16) {
      zig.append({{base.x + x, y + 8}, sf::Color(20, 12, 8)}); zig.append({{base.x + x + 8, y - 6}, sf::Color(20, 12, 8)}); zig.append({{base.x + x + 16, y + 8}, sf::Color(20, 12, 8)});
      zig.append({{base.x + x + 4, y + 8}, sf::Color(230, 220, 200)}); zig.append({{base.x + x + 8, y + 1}, sf::Color(230, 220, 200)}); zig.append({{base.x + x + 12, y + 8}, sf::Color(230, 220, 200)});
    }
  }
  rt.draw(zig);
  sf::CircleShape skin(1, 40); skin.setOrigin({1, 1}); skin.setScale({w * .5f, 14}); skin.setPosition(base + V2{0, -h});
  skin.setFillColor(mix(sf::Color(225, 205, 170), sf::Color::White, flash)); skin.setOutlineThickness(.15f); skin.setOutlineColor(sf::Color(60, 36, 20)); rt.draw(skin);
  if (flash > 0) {
    sf::CircleShape ring(1, 40); ring.setOrigin({1, 1}); ring.setScale(V2{w * .5f, 14} * (1 + (1 - flash) * .8f)); ring.setPosition(base + V2{0, -h});
    ring.setFillColor(sf::Color::Transparent); ring.setOutlineThickness(.08f); ring.setOutlineColor(alpha(accent, flash)); rt.draw(ring, sf::BlendAdd);
  }
}

void Game::drawRhythm() {
  sf::RenderTarget& rt = *rt_;
  drawBack(menuStage_, 1200 + time_ * 6, 1.05f, 360);
  sf::RectangleShape dim({W, H}); dim.setFillColor(sf::Color(0, 0, 0, 150)); rt.draw(dim);
  float t = audio_.musicPosition();
  // lanes
  for (int l = 0; l < 3; l++) {
    sf::VertexArray lane(sf::PrimitiveType::TriangleStrip);
    sf::Color c = alpha(kLaneCol[l], .08f + laneFlash_[l] * .25f);
    lane.append({{kLaneX[l] - 70, kTopY}, alpha(c, 0)}); lane.append({{kLaneX[l] + 70, kTopY}, alpha(c, 0)});
    lane.append({{kLaneX[l] - 70, kHitY}, c}); lane.append({{kLaneX[l] + 70, kHitY}, c});
    rt.draw(lane, sf::BlendAdd);
    sf::CircleShape target(34, 32); target.setOrigin({34, 34}); target.setPosition({kLaneX[l], kHitY});
    target.setFillColor(sf::Color::Transparent); target.setOutlineThickness(3); target.setOutlineColor(alpha(kLaneCol[l], .6f + laneFlash_[l] * .4f));
    rt.draw(target);
  }
  imigongo(kHitY - 4, 8, sf::Color(255, 205, 140), .5f, W / 2 - 330, W / 2 + 330);
  // notes
  for (auto& n : notes_) {
    if (n.state == 1) continue;
    float dtn = n.time - t;
    if (dtn > kApproach || dtn < -.3f) continue;
    float y = kHitY - dtn / kApproach * (kHitY - kTopY);
    float a = n.state == 2 ? .3f : 1.f;
    sf::Sprite g(gfx_.glow); g.setOrigin({64, 64}); g.setScale({.8f, .8f}); g.setPosition({kLaneX[n.lane], y});
    g.setColor(alpha(kLaneCol[n.lane], .7f * a)); rt.draw(g, sf::BlendAdd);
    sf::CircleShape c(24, 24); c.setOrigin({24, 24}); c.setPosition({kLaneX[n.lane], y});
    c.setFillColor(alpha(kLaneCol[n.lane], a)); c.setOutlineThickness(3); c.setOutlineColor(alpha(sf::Color(40, 20, 10), a)); rt.draw(c);
  }
  // the three ingoma
  for (int l = 0; l < 3; l++) {
    float w = l == 0 ? 150.f : l == 1 ? 125.f : 100.f, h = l == 0 ? 130.f : l == 1 ? 115.f : 100.f;
    drawIngoma(rt, {kLaneX[l], H - 6.f + laneFlash_[l] * 4}, w, h, kLaneCol[l], laneFlash_[l]);
    text(kLaneName[l], gfx_.ui, 12, {kLaneX[l], H - 26}, sf::Color(255, 240, 220), .5f, 1.5f, sf::Color::Black, 2);
    const char* keys[3] = {"J / A", "K / S", "L / D"};
    text(keys[l], gfx_.title, 16, {kLaneX[l] + (l == 0 ? -135.f : l == 1 ? -110.f : 95.f), H - 100}, sf::Color(255, 220, 170), .5f, 1.5f);
  }
  fx_.draw(rt, gfx_);
  // header
  const ActDef& A = data_.acts[rhythmAct_];
  text("INGOMA Y'UBUMWE", gfx_.title, 30, {W / 2, 18}, sf::Color::White, .5f, 2, sf::Color::Black, 4);
  text(rhythmReward_ ? "Restore " + A.drumPiece : "Practice - " + A.name, gfx_.italic, 17, {W / 2, 58}, sf::Color(255, 205, 140), .5f, 1);
  float prog = clampf(t / std::max(1.f, rhythmLen_), 0, 1);
  sf::RectangleShape pb({300, 4}); pb.setPosition({W / 2 - 150, 84}); pb.setFillColor(sf::Color(255, 255, 255, 50)); rt.draw(pb);
  sf::RectangleShape pf({300 * prog, 4}); pf.setPosition({W / 2 - 150, 84}); pf.setFillColor(sf::Color(255, 190, 100)); rt.draw(pf);
  float done = float(perfects_ + goods_ + misses_);
  float acc = done > 0 ? (perfects_ + goods_ * .6f) / done : 1.f;
  char buf[64]; std::snprintf(buf, sizeof buf, "Accuracy %d%%", int(acc * 100));
  text(buf, gfx_.ui, 18, {60, 120}, acc >= .6f ? sf::Color(200, 255, 200) : sf::Color(255, 150, 150), 0, 1);
  text("Need 60% to restore the drum", gfx_.italic, 14, {60, 146}, sf::Color(220, 210, 200), 0, 1);
  if (rhythmCombo_ > 2) {
    text(std::to_string(rhythmCombo_), gfx_.title, 52, {W - 120, 110}, sf::Color(255, 220, 150), .5f, 2);
    text("COMBO", gfx_.ui, 14, {W - 120, 176}, sf::Color::White, .5f, 1, sf::Color::Black, 3);
  }
  if (judgeT_ > 0) {
    float a = std::min(1.f, judgeT_ * 3), sc = 1 + (judgeT_ - .4f) * .6f;
    text(judge_, gfx_.title, 40 * sc, {W / 2, 300}, alpha(judgeCol_, a), .5f, 2, sf::Color::Black, 3);
    text("(" + judgeKin_ + ")", gfx_.italic, 18, {W / 2, 352}, alpha(sf::Color::White, a), .5f, 1);
  }
  if (t < 60.f / rhythmBpm(rhythmAct_) * 8)
    text("Hit each drum when its note reaches the ring", gfx_.italic, 20, {W / 2, 220}, sf::Color(240, 230, 210), .5f, 1.5f);
}

void Game::drawRhythmResult() {
  sf::RenderTarget& rt = *rt_;
  drawBack(menuStage_, 1200 + time_ * 6, 1.05f, 360);
  sf::RectangleShape dim({W, H}); dim.setFillColor(sf::Color(0, 0, 0, 175)); rt.draw(dim);
  const ActDef& A = data_.acts[rhythmAct_];
  float total = float(std::max<size_t>(1, notes_.size()));
  float acc = (perfects_ + goods_ * .6f) / total;
  if (rhythmPassed_) drawIntore(modeT_);
  if (rhythmPassed_) {
    text(rhythmReward_ ? "THE DRUM SOUNDS AGAIN" : "WELL PLAYED", gfx_.title, 48, {W / 2, 110}, sf::Color(255, 210, 120), .5f, 2, sf::Color::Black, 4);
    text(rhythmReward_ ? "(Ingoma yongeye kuvuga)" : "(Wakinnye neza)", gfx_.italic, 22, {W / 2, 175}, sf::Color::White, .5f);
    if (rhythmReward_) {
      text("Restored: " + A.drumPiece, gfx_.ui, 22, {W / 2, 250}, sf::Color(255, 230, 190), .5f, 1);
      text("Blessing of the drum: +10 health and +4% power for both heroes", gfx_.italic, 18, {W / 2, 290}, sf::Color(220, 255, 220), .5f, 1);
    }
  } else {
    text("THE RHYTHM SLIPPED AWAY", gfx_.title, 44, {W / 2, 110}, sf::Color(230, 100, 90), .5f, 2, sf::Color::Black, 4);
    text("(Injyana yagucitse)", gfx_.italic, 22, {W / 2, 175}, sf::Color::White, .5f);
    text("Listen to the backing beat and hit on the notes. You need 60% accuracy.", gfx_.italic, 18, {W / 2, 260}, sf::Color(230, 220, 210), .5f);
  }
  char buf[128];
  std::snprintf(buf, sizeof buf, "Accuracy %d%%     Perfect %d     Good %d     Miss %d     Best combo %d", int(acc * 100), perfects_, goods_, misses_, rhythmBest_);
  text(buf, gfx_.ui, 20, {W / 2, 360}, sf::Color::White, .5f, 1);
  for (int k = 0; k < 5; k++) {
    sf::CircleShape d(16, 6); d.setOrigin({16, 16}); d.setPosition({W / 2 - 100 + k * 50.f, 440});
    d.setFillColor(k < settings_.drums ? sf::Color(255, 200, 110) : sf::Color(40, 34, 30)); d.setOutlineThickness(2); d.setOutlineColor(sf::Color(210, 170, 100));
    rt.draw(d);
  }
  if (modeT_ > 1)
    text(rhythmPassed_ ? "ENTER  continue" : "ENTER  try again      ESC  skip", gfx_.ui, 20, {W / 2, 540}, alpha(sf::Color::White, .5f + .5f * std::sin(time_ * 4)), .5f);
}

}  // namespace ig
