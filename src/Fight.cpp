// IGIHU - fights: rounds, villain powers, arena hazards, status effects, AI, lighting and HUD.
#include "Game.hpp"

namespace ig {

// Generic "move" descriptions used for non-melee damage (projectiles, eruptions, rocks).
static Move projMove(float knockX, float knockY, bool knockdown) {
  Move m = move(MoveId::Jab);
  m.knock = {knockX, knockY}; m.knockdown = knockdown; m.heavy = knockdown; m.overhead = false; m.low = false; m.hitstun = .35f;
  return m;
}

// ================================================================== setup
void Game::startFight() {
  const LevelDef& L = data_.levels[level_];
  int act = actOf(level_);
  stage_.init(data_.acts[act].stage, L.weather);
  fx_.clear();
  if (lastLevelTried_ != level_) { blessing_ = 0; lastLevelTried_ = level_; }
  p1_ = Fighter(&data_.heroes[hero_], 900, 1, 0);
  p1_.maxHp = data_.heroes[hero_].maxHp + settings_.drums * 10 + blessing_ * 12;
  p1_.dmgMul = (1.f + settings_.drums * .04f) * (settings_.difficulty == 0 ? 1.15f : 1.f);
  p2_ = Fighter(&data_.villains[L.villain], 1500, -1, 1);
  const float mul[] = {.7f, 1.f, 1.25f};
  p2_.dmgMul = mul[settings_.difficulty];
  for (Power p : p2_.def->powers) if (p == Power::Armor) p2_.armorMax = 35.f + level_ * 2.5f;
  float fr = L.hazard == Hazard::IceFloor ? .22f : 1.f;
  p1_.friction = p2_.friction = fr;
  ai_ = AIBrain{}; ai1_ = AIBrain{};
  wins1_ = wins2_ = 0; round_ = 1; won_ = false; rageAnnounced_ = halfAnnounced_ = false;
  matchTime_ = 0; bestCombo_ = 0;
  mInterrupts_ = mBlocks_ = mShieldBreaks_ = mProjHits_ = mBestCombo_ = 0; mUsedProjectile_ = false; missionDone_ = false;
  audio_.playMusic(level_ == 19 ? Track::Final : battleTrack(act), 1.5f);
  audio_.setAmbience(true, L.weather == "rain");
  setMode(Mode::Fight); fade_ = 1; paused_ = false;
  startRound();
}

void Game::startRound() {
  p1_.resetForRound(900, 1); p2_.resetForRound(1500, -1);
  proj_.clear(); zones_.clear(); clones_.clear(); hits_.clear(); spawns_.clear();
  cast_ = {};
  phase_ = Phase::Intro; phaseT_ = 0; timer_ = 99; timeScale_ = 1; hitstop_ = 0;
  darkT_ = insightT_ = 0; hazardT_ = 3; gustT_ = 0;
  camX_ = 1200; zoom_ = 1; banner_.clear(); bannerT_ = 0;
  const LevelDef& L = data_.levels[level_];
  if (L.hazard == Hazard::PoisonPools)
    for (float x : {620.f, 1780.f}) zones_.push_back({ZoneKind::PoisonPool, x, 190, 0, 0, 0, 1e9f, 1});
}

// ================================================================== input + AI
Intent Game::playerIntent() {
  using K = sf::Keyboard::Key;
  auto held = [](K a, K b) { return sf::Keyboard::isKeyPressed(a) || sf::Keyboard::isKeyPressed(b); };
  Intent in;
  bool left = held(K::A, K::Left), right = held(K::D, K::Right);
  in.moveX = float(right) - float(left);
  in.jump = pressed(K::W) || pressed(K::Up);
  in.crouch = held(K::S, K::Down);
  in.block = held(K::Space, K::LShift);
  if (pressed(K::J) || pressed(K::Z)) in.attack = Intent::Light;
  else if (pressed(K::K) || pressed(K::X)) in.attack = Intent::Kick;
  else if (pressed(K::L) || pressed(K::C)) in.attack = Intent::Heavy;
  else if (pressed(K::I) || pressed(K::V)) in.attack = Intent::Special;
  in.power = pressed(K::U) || pressed(K::B);
  for (K k : {K::A, K::Left, K::D, K::Right})
    if (pressed(k)) {
      int d = (k == K::A || k == K::Left) ? -1 : 1;
      while (!taps_.empty() && time_ - taps_.front().second > .28f) taps_.pop_front();
      if (!taps_.empty() && taps_.back().first == d) { in.dash = true; in.dashDir = d; taps_.clear(); }
      else taps_.push_back({d, time_});
    }
  return in;
}

Intent AIBrain::decide(float dt, Fighter& me, const Fighter& foe, int difficulty, float threat) {
  Intent in;
  wantPower = Power::None;
  think -= dt; holdBlock -= dt;
  for (auto& [p, cd] : cooldown) cd -= dt;
  const FighterDef& d = *me.def;
  float dx = foe.pos.x - me.pos.x, dist = std::abs(dx), dir = dx > 0 ? 1.f : -1.f;
  const float reactMul[] = {1.5f, 1.f, .75f}, blockMul[] = {.55f, 1.f, 1.3f}, comboP[] = {.25f, .55f, .85f};
  float rage = me.rageT > 0 ? 1.f : 0.f;
  float react = d.react * reactMul[difficulty] * (1 - rage * .3f);
  float blockP = std::min(.9f, d.blockSkill * blockMul[difficulty]);
  if (foe.state == St::KO || me.state == St::KO) return in;
  if (me.state == St::Attack && me.moveConnected && rnd(0, 1) < comboP[difficulty] * dt * 20) in.attack = Intent::Light;
  if (holdBlock > 0) { in.block = true; in.crouch = blockLow; return in; }
  const Move& fm = move(foe.curMove);
  bool danger = foe.state == St::Attack && foe.stateT < (fm.startup + fm.active) / foe.def->attackSpeed && dist < 300;
  if ((danger || threat > 0) && think <= 0) {
    think = react;
    if (rnd(0, 1) < blockP) {
      holdBlock = .38f; blockLow = danger && fm.low;
      if (threat > 0 && rnd(0, 1) < .4f) { holdBlock = 0; in.jump = true; in.moveX = dir; return in; }
      in.block = true; in.crouch = blockLow; return in;
    }
  }
  if (think > 0) { in.moveX = moveDir; return in; }
  think = react * rnd(.6f, 1.3f);
  moveDir = 0;

  // powers
  const float cdMul[] = {1.35f, 1.f, .8f};
  if (me.grounded && me.idleLike() && rnd(0, 1) < d.powerRate * (.7f + .2f * difficulty) * (1 + rage * .5f)) {
    std::vector<Power> ok;
    for (Power p : d.powers) {
      if (cooldown[p] > 0) continue;
      switch (p) {
        case Power::Teleport: if (dist > 300) ok.push_back(p); break;
        case Power::Charge: if (dist > 240) ok.push_back(p); break;
        case Power::Heal: if (me.hp < me.maxHp * .65f) ok.push_back(p); break;
        case Power::Armor: if (me.armor <= 0 && me.armorMax > 0) ok.push_back(p); break;
        case Power::Rage: break;
        case Power::FanGust: if (dist < 380) ok.push_back(p); break;
        case Power::FireBolt: case Power::IceShard: case Power::PoisonBolt: case Power::VoidOrb: case Power::ArcaneBolt:
        case Power::ShadowDaggers: case Power::BloodDrain: if (dist > 180) ok.push_back(p); break;
        default: ok.push_back(p);
      }
    }
    if (!ok.empty()) {
      Power p = ok[size_t(rndi(0, int(ok.size()) - 1))];
      float base = 4.f;
      switch (p) {
        case Power::Heal: base = 13; break; case Power::Armor: base = 11; break; case Power::Darkness: base = 16; break;
        case Power::Clone: base = 9; break; case Power::Mirror: base = 10; break; case Power::Eruption: case Power::IceSpikes: base = 6; break;
        case Power::PoisonCloud: base = 8; break; case Power::Teleport: case Power::Charge: base = 6; break; default: base = 4.f;
      }
      cooldown[p] = base * cdMul[difficulty];
      if (p == Power::Teleport) { in.attack = Intent::Teleport; return in; }
      if (p == Power::Charge) { in.attack = Intent::Charge; return in; }
      wantPower = p; return in;
    }
  }
  float range = (me.def->look.weapon == Weapon::Spear || me.def->look.weapon == Weapon::Glaive || me.def->look.weapon == Weapon::Staff ? 175.f : 135.f) * me.def->build.s / 1.3f;
  if (dist > range + 30) {
    if (me.energy >= 50 && dist > 360 && rnd(0, 1) < .25f) in.attack = Intent::Special;
    else if (dist > 480 && rnd(0, 1) < .3f) { in.dash = true; in.dashDir = int(dir); }
    else if (rnd(0, 1) < .08f) { in.jump = true; in.moveX = dir; }
    else moveDir = dir;
  } else {
    float r = rnd(0, 1), aggr = d.aggression + rage * .2f;
    if (!foe.grounded && rnd(0, 1) < .5f) { in.crouch = true; in.attack = Intent::Light; }
    else if (r < aggr) {
      float w = rnd(0, 1);
      if (w < .42f) in.attack = Intent::Light;
      else if (w < .64f) in.attack = Intent::Kick;
      else if (w < .82f) in.attack = Intent::Heavy;
      else { in.crouch = true; in.attack = Intent::Kick; }
    } else if (r < aggr + .18f) moveDir = -dir;
    else if (r < aggr + .3f) { holdBlock = .3f; blockLow = false; in.block = true; }
    else if (dist < 60) moveDir = -dir;
  }
  in.moveX = moveDir;
  return in;
}

// ================================================================== powers
sf::Color Game::projColor(ProjKind k) const {
  switch (k) {
    case ProjKind::HeroBlade: return {130, 190, 255}; case ProjKind::HeroSpear: return {255, 220, 140};
    case ProjKind::Fire: return {255, 120, 40}; case ProjKind::Ice: return {160, 230, 255};
    case ProjKind::Poison: return {110, 255, 120}; case ProjKind::Void: return {150, 130, 255};
    case ProjKind::Arcane: return {255, 220, 120}; case ProjKind::Shadow: return {170, 140, 220};
    case ProjKind::Blood: return {255, 50, 70}; case ProjKind::Gust: return {230, 235, 255};
  }
  return sf::Color::White;
}

void Game::spawnProjectile(ProjKind k, V2 pos, V2 vel, int owner, float dmg) {
  Projectile p{k, pos, vel, owner, dmg};
  p.col = projColor(k);
  p.size = k == ProjKind::Gust ? 2.2f : (k == ProjKind::Void ? 1.4f : 1.f);
  proj_.push_back(p);
}

void Game::heroPower() {
  if (p1_.energy < 40 || !p1_.idleLike()) return;
  p1_.energy -= 40;
  if (p1_.def->heroPower == HeroPower::Insight) {
    insightT_ = 3.5f; p2_.slowT = 3.5f;
    audio_.play(Sfx::SlowMo, 1.f);
    banner_ = "INSIGHT"; bannerSub_ = "Ubushishozi - time slows for the enemy"; bannerT_ = 1.4f;
  } else {
    p2_.markT = 5.f;
    audio_.play(Sfx::Mark, 1.f);
    banner_ = "MARKED"; bannerSub_ = "Ikimenyetso - strike the weak point (+60%)"; bannerT_ = 1.4f;
  }
  fx_.burst(p1_.j.chest, p1_.def->rim, 40, 500);
}

void Game::castPower(Fighter& caster, Fighter& target, Power p) {
  float dur = .55f;
  switch (p) {
    case Power::Heal: dur = 1.3f; break; case Power::Darkness: case Power::Clone: case Power::Mirror: dur = .7f; break;
    case Power::Eruption: case Power::IceSpikes: dur = .6f; break; default: dur = .5f;
  }
  caster.startCast(dur);
  cast_ = {p, dur * (p == Power::Heal ? 1.f : .7f), true};
  castLabel_ = std::string(powerName(p)) + "  (" + powerKin(p) + ")"; castLabelT_ = dur + .5f;
  audio_.play(Sfx::SpecialCharge, .6f, .8f);
  (void)target;
}

void Game::firePower(Fighter& c, Fighter& t, Power p) {
  V2 hand = c.j.haF + V2{c.facing * 20.f, 0};
  float dir = float(c.facing);
  float pw = c.def->power * c.dmgMul;
  switch (p) {
    case Power::FireBolt: spawnProjectile(ProjKind::Fire, hand, {dir * 700, 0}, c.index, 9 * pw); audio_.play(Sfx::Fire, 1.f); break;
    case Power::IceShard: spawnProjectile(ProjKind::Ice, hand, {dir * 780, 0}, c.index, 7 * pw); audio_.play(Sfx::Ice, 1.f); break;
    case Power::PoisonBolt: spawnProjectile(ProjKind::Poison, hand, {dir * 640, 0}, c.index, 6 * pw); audio_.play(Sfx::Poison, 1.f); break;
    case Power::VoidOrb: spawnProjectile(ProjKind::Void, hand, {dir * 480, 0}, c.index, 10 * pw); audio_.play(Sfx::Void, 1.f); break;
    case Power::ArcaneBolt: spawnProjectile(ProjKind::Arcane, hand, {dir * 600, -120}, c.index, 8 * pw); audio_.play(Sfx::Arcane, 1.f); break;
    case Power::BloodDrain: spawnProjectile(ProjKind::Blood, hand, {dir * 720, 0}, c.index, 9 * pw); audio_.play(Sfx::Void, 1.f, 1.3f); break;
    case Power::ShadowDaggers:
      for (int k = -1; k <= 1; k++) spawnProjectile(ProjKind::Shadow, hand, V2{dir * 900, k * 140.f}, c.index, 5 * pw);
      audio_.play(Sfx::LightWhoosh, 1.f, 1.3f); break;
    case Power::FanGust: spawnProjectile(ProjKind::Gust, hand + V2{0, -10}, {dir * 650, 0}, c.index, 4 * pw); audio_.play(Sfx::Gust, 1.f); break;
    case Power::Eruption: case Power::IceSpikes: {
      ZoneKind k = p == Power::Eruption ? ZoneKind::Eruption : ZoneKind::IceSpike;
      zones_.push_back({k, t.pos.x, 120, 0, .85f, .35f, 1.3f, c.index});
      if (level_ >= 12) zones_.push_back({k, t.pos.x + (rnd(0, 1) < .5f ? -160.f : 160.f), 110, -.35f, .85f, .35f, 1.3f, c.index});
      audio_.play(Sfx::Rock, .6f, .7f); break;
    }
    case Power::PoisonCloud: {
      Zone z{ZoneKind::PoisonCloud, c.pos.x + dir * 120, 170, 0, 0, 0, 5.5f, c.index};
      z.vx = dir * 70; zones_.push_back(z); audio_.play(Sfx::Poison, 1.f, .8f); break;
    }
    case Power::Heal:
      if (c.state == St::Cast) {
        c.hp = std::min(c.maxHp, c.hp + c.maxHp * .14f);
        fx_.burst(c.j.chest, sf::Color(120, 255, 150), 50, 300); audio_.play(Sfx::Heal, 1.f);
      }
      break;
    case Power::Armor: c.armor = c.armorMax; audio_.play(Sfx::Block, 1.f, .6f); fx_.burst(c.j.chest, sf::Color(255, 210, 120), 40, 400); break;
    case Power::Darkness: darkT_ = 6.f; audio_.play(Sfx::Void, 1.f, .7f); banner_ = "DARKNESS"; bannerSub_ = "Umwijima"; bannerT_ = 1.5f; break;
    case Power::Clone: {
      Clone cl;
      cl.f = Fighter(c.def, clampf(t.pos.x - t.facing * 170.f, stage_.left + 80, stage_.right - 80), t.facing, c.index);
      cl.f.isClone = true; cl.f.dmgMul = c.dmgMul * .6f; cl.f.alphaMul = .9f;
      clones_.push_back(cl);
      audio_.play(Sfx::Teleport, .9f, 1.2f);
      fx_.burst(cl.f.pos + V2{0, -90}, c.def->rim, 40, 400);
      break;
    }
    case Power::Mirror:
      banner_ = "MIRROR"; bannerSub_ = "Indorerwamo - your own power turned against you"; bannerT_ = 1.5f;
      if (hero_ == 0) { t.slowT = 2.5f; audio_.play(Sfx::SlowMo, 1.f, 1.2f); }
      else { t.markT = 3.5f; audio_.play(Sfx::Mark, 1.f, .8f); }
      spawnProjectile(hero_ == 0 ? ProjKind::HeroBlade : ProjKind::HeroSpear, hand, {dir * 820, 0}, c.index, 10 * pw);
      break;
    default: break;
  }
}

// ================================================================== missions
bool Game::missionPassed() const {
  const LevelDef& L = data_.levels[level_];
  const std::string& t = L.missionType; int v = L.missionValue;
  if (t == "interrupt") return mInterrupts_ >= v;
  if (t == "block") return mBlocks_ >= v;
  if (t == "breakShield") return mShieldBreaks_ >= v;
  if (t == "projectile") return mProjHits_ >= v;
  if (t == "combo") return mBestCombo_ >= v;
  if (t == "noProjectile") return !mUsedProjectile_;
  if (t == "health") return p1_.hp >= p1_.maxHp * v / 100.f;
  if (t == "time") return matchTime_ <= float(v);
  return true;
}

std::string Game::missionProgress() const {
  const LevelDef& L = data_.levels[level_];
  const std::string& t = L.missionType; int v = L.missionValue;
  auto frac = [&](int a) { return std::to_string(std::min(a, v)) + " / " + std::to_string(v); };
  if (t == "interrupt") return "Interrupts " + frac(mInterrupts_);
  if (t == "block") return "Blocks " + frac(mBlocks_);
  if (t == "breakShield") return "Shields broken " + frac(mShieldBreaks_);
  if (t == "projectile") return "Projectile hits " + frac(mProjHits_);
  if (t == "combo") return "Best combo " + frac(mBestCombo_);
  if (t == "noProjectile") return mUsedProjectile_ ? "Projectile used - failed" : "No projectile used";
  if (t == "health") return "Keep " + std::to_string(v) + "% health  (now " + std::to_string(int(p1_.hp / p1_.maxHp * 100)) + "%)";
  if (t == "time") return "Time " + std::to_string(int(matchTime_)) + "s / " + std::to_string(v) + "s";
  return "Defeat the villain";
}

// ================================================================== hits
void Game::onHit(const HitEvent& h) {
  Fighter& atk = h.attacker == 0 ? p1_ : p2_;
  int dir = atk.facing;
  if (h.parried) {
    fx_.sparks(h.pos, -dir, sf::Color(255, 230, 150), 30, 1.3f);
    hitstop_ = .12f; shake_ = std::max(shake_, 8.f); flash_ = std::max(flash_, .15f);
    banner_ = "PARRY"; bannerSub_ = "Wakingiye neza"; bannerT_ = 1.f;
    return;
  }
  if (h.blocked) {
    if (h.attacker == 1) mBlocks_++;
    fx_.sparks(h.pos, dir, sf::Color(255, 240, 200), 10, .7f);
    hitstop_ = .04f; shake_ = std::max(shake_, 4.f);
    return;
  }
  sf::Color c = mix(atk.def->rim, sf::Color::White, .3f);
  fx_.sparks(h.pos, dir, c, h.heavy ? 26 : 14, h.heavy ? 1.3f : 1.f);
  fx_.ink(h.pos, dir, h.heavy ? 16 : 7);
  hitstop_ = h.heavy ? .11f : .055f;
  shake_ = std::max(shake_, h.heavy ? 14.f : 6.f);
  aberr_ = std::max(aberr_, h.heavy ? .018f : .008f);
  if (h.heavy) flash_ = std::max(flash_, .12f);
  if (atk.comboCount >= 2) { comboShow_ = atk.comboCount; comboShowT_ = 1.4f; }
  if (h.attacker == 0) { bestCombo_ = std::max(bestCombo_, atk.comboCount); mBestCombo_ = std::max(mBestCombo_, atk.comboCount); }
  if (h.attacker == 0 && h.special) mProjHits_++;
}

// ================================================================== hazards, projectiles, zones
void Game::updateHazards(float dt) {
  const LevelDef& L = data_.levels[level_];
  hazardT_ -= dt;
  float mid = (p1_.pos.x + p2_.pos.x) * .5f;
  switch (L.hazard) {
    case Hazard::FallingRocks:
      if (hazardT_ <= 0) {
        hazardT_ = rnd(3.2f, 5.f) - level_ * .05f;
        float x = rnd(0, 1) < .6f ? p1_.pos.x + rnd(-60, 60) : mid + rnd(-300, 300);
        zones_.push_back({ZoneKind::Rock, clampf(x, stage_.left + 60, stage_.right - 60), 90, 0, 1.1f, .2f, 1.4f, -1});
      }
      break;
    case Hazard::Lava:
      if (hazardT_ <= 0) {
        hazardT_ = rnd(3.5f, 5.5f);
        float x = rnd(0, 1) < .5f ? p1_.pos.x + rnd(-80, 80) : mid + rnd(-350, 350);
        zones_.push_back({ZoneKind::Lava, clampf(x, stage_.left + 60, stage_.right - 60), 110, 0, 1.2f, .6f, 2.f, -1});
        audio_.play(Sfx::Rock, .5f, .6f);
      }
      break;
    case Hazard::Wind:
      if (hazardT_ <= 0 && gustT_ <= 0) { hazardT_ = rnd(6, 8); gustT_ = 1.8f; gustDir_ = rnd(0, 1) < .5f ? -1.f : 1.f; audio_.play(Sfx::Gust, 1.f); }
      break;
    default: break;
  }
  if (gustT_ > 0) {
    gustT_ -= dt;
    float k = std::sin(clampf(gustT_ / 1.8f, 0, 1) * PI);
    stage_.windGust = gustDir_ * k;
    for (Fighter* f : {&p1_, &p2_}) if (f->state != St::KO) f->pos.x = clampf(f->pos.x + gustDir_ * 170.f * k * dt, stage_.left + 30, stage_.right - 30);
  } else stage_.windGust *= .95f;
}

void Game::applyStatusDamage(Fighter& f, float dt) {
  if (f.state == St::KO) return;
  float dmg = 0;
  if (f.burnT > 0) { dmg += 3.5f * dt; if (rnd(0, 1) < dt * 30) { Particle& p = fx_.spawn(); p = Particle{f.j.chest + V2{rnd(-15, 15), rnd(-30, 40)}, {rnd(-20, 20), rnd(-160, -80)}, .5f, .5f, rnd(6, 12), 0, 0, 0, sf::Color(255, rndi(90, 170), 40, 200), 0}; } }
  if (f.poisonT > 0) { dmg += 2.6f * dt; if (rnd(0, 1) < dt * 15) { Particle& p = fx_.spawn(); p = Particle{f.j.head + V2{rnd(-15, 15), rnd(-10, 10)}, {rnd(-10, 10), rnd(-60, -30)}, .8f, .8f, rnd(4, 8), 0, 0, 0, sf::Color(120, 255, 120, 180), 0}; } }
  f.hp = std::max(f.hp > 1 ? 1.f : f.hp, f.hp - dmg);
}

void Game::updateProjectiles(float dt) {
  static const Move hit = projMove(260, -120, false), heavyHit = projMove(380, -360, true), gust = projMove(900, -200, false);
  for (auto& p : proj_) {
    if (!p.alive) continue;
    Fighter& target = p.owner == 0 ? p2_ : p1_;
    Fighter& owner = p.owner == 0 ? p1_ : p2_;
    if (p.kind == ProjKind::Arcane) {  // gently homing
      float dy = target.j.chest.y - p.pos.y;
      p.vel.y += clampf(dy * 4.f, -900, 900) * dt; p.vel.y *= .97f;
    }
    p.pos += p.vel * dt; p.life -= dt;
    if (dt > 0) for (int k = 0; k < 2; k++) {
      Particle& q = fx_.spawn();
      q = Particle{p.pos + V2{rnd(-8, 8), rnd(-8, 8)} * p.size, {-p.vel.x * rnd(.05f, .2f), rnd(-50, 50)}, rnd(.2f, .45f), .45f, rnd(5, 11) * p.size, 2, 0, 0, alpha(p.col, .8f), 0};
    }
    if (target.state != St::KO && target.invuln <= 0 && target.hitTest(p.pos, 20 * p.size)) {
      int dir = p.vel.x > 0 ? 1 : -1;
      bool big = p.kind == ProjKind::HeroBlade || p.kind == ProjKind::HeroSpear || p.kind == ProjKind::Void;
      bool blocked = target.receiveHit(p.kind == ProjKind::Gust ? gust : big ? heavyHit : hit, p.dmg, dir, p.pos, audio_, true);
      if (p.kind == ProjKind::Gust && blocked) target.vel.x = dir * 520.f;
      if (!blocked) {
        switch (p.kind) {
          case ProjKind::Fire: target.burnT = 3.f; audio_.play(Sfx::Fire, .8f); break;
          case ProjKind::Ice:
            if (target.slowT > 0) { target.frozenT = .9f; audio_.play(Sfx::Shatter, .7f, 1.3f); }
            target.slowT = 2.5f; audio_.play(Sfx::Ice, .8f); break;
          case ProjKind::Poison: target.poisonT = 4.f; break;
          case ProjKind::Void: case ProjKind::Blood:
            owner.hp = std::min(owner.maxHp, owner.hp + p.dmg * .8f);
            fx_.burst(owner.j.chest, p.col, 20, 200); break;
          default: break;
        }
        audio_.play(big ? Sfx::HitHeavy : Sfx::HitLight, 1.f, .9f);
      }
      owner.energy = std::min(100.f, owner.energy + 5);
      onHit({p.pos, p.dmg, blocked, big, target.hp <= 0, true, false, p.owner});
      fx_.burst(p.pos, p.col, 30, 500);
      p.alive = false;
    }
    if (p.life <= 0 || p.pos.x < stage_.left - 100 || p.pos.x > stage_.right + 100) p.alive = false;
  }
  for (size_t a = 0; a < proj_.size(); a++)
    for (size_t b = a + 1; b < proj_.size(); b++)
      if (proj_[a].alive && proj_[b].alive && proj_[a].owner != proj_[b].owner && len(proj_[a].pos - proj_[b].pos) < 40) {
        proj_[a].alive = proj_[b].alive = false;
        fx_.burst((proj_[a].pos + proj_[b].pos) * .5f, sf::Color(255, 240, 255), 60, 700);
        audio_.play(Sfx::SpecialBlast, 1.f, 1.2f); shake_ = 12; flash_ = .2f;
      }
  std::erase_if(proj_, [](const Projectile& p) { return !p.alive; });
}

void Game::updateZones(float dt) {
  static const Move erupt = projMove(120, -900, true), rock = projMove(200, -300, true);
  for (auto& z : zones_) {
    z.t += dt;
    if (z.t < 0) continue;
    switch (z.kind) {
      case ZoneKind::Eruption: case ZoneKind::IceSpike: case ZoneKind::Lava: case ZoneKind::Rock: {
        if (z.t >= z.warn && !z.hitDone) {
          z.hitDone = true;
          bool ice = z.kind == ZoneKind::IceSpike;
          sf::Color c = ice ? sf::Color(170, 230, 255) : z.kind == ZoneKind::Rock ? sf::Color(170, 150, 130) : sf::Color(255, 130, 40);
          fx_.burst({z.x, GROUND_Y - 20}, c, 50, 700);
          if (z.kind == ZoneKind::Rock) { fx_.dust({z.x, GROUND_Y}, 14); audio_.play(Sfx::Rock, 1.f); }
          else audio_.play(ice ? Sfx::Shatter : Sfx::Eruption, .9f, ice ? 1.f : .8f);
          shake_ = std::max(shake_, 10.f);
          for (Fighter* f : {&p1_, &p2_}) {
            if (z.owner >= 0 && f->index == z.owner) continue;   // casters are immune to their own magic
            if (std::abs(f->pos.x - z.x) > z.w * .5f + 20 || f->pos.y < GROUND_Y - 160 || f->state == St::KO || f->invuln > 0) continue;
            float dmg = (z.kind == ZoneKind::Rock ? 10.f : z.kind == ZoneKind::Lava ? 12.f : 13.f) * (z.owner == 1 ? p2_.def->power * p2_.dmgMul : 1.f);
            bool blocked = f->receiveHit(z.kind == ZoneKind::Rock ? rock : erupt, dmg, f->facing, {z.x, GROUND_Y - 40}, audio_, true);
            if (!blocked) {
              if (ice) f->frozenT = 1.f;
              if (z.kind == ZoneKind::Lava || z.kind == ZoneKind::Eruption) f->burnT = 2.5f;
            }
            onHit({{f->pos.x, f->pos.y - 80}, dmg, blocked, true, f->hp <= 0, true, false, f->index == 0 ? 1 : 0});
          }
        }
        if (dt > 0 && z.t >= z.warn && z.t < z.warn + z.active && z.kind != ZoneKind::Rock)
          for (int k = 0; k < 6; k++) {
            Particle& p = fx_.spawn();
            bool ice = z.kind == ZoneKind::IceSpike;
            p = Particle{{z.x + rnd(-z.w * .4f, z.w * .4f), GROUND_Y}, {rnd(-60, 60), rnd(-900, -400)}, .6f, .6f, rnd(6, 14), 1, 1200, 0,
                         ice ? sf::Color(200, 240, 255, 230) : sf::Color(255, rndi(90, 180), 40, 230), 0};
          }
        break;
      }
      case ZoneKind::PoisonCloud: case ZoneKind::PoisonPool:
        z.x += z.vx * dt;
        for (Fighter* f : {&p1_, &p2_}) {
          if (z.kind == ZoneKind::PoisonCloud && f->index == z.owner) continue;
          if (z.kind == ZoneKind::PoisonPool && !f->grounded) continue;
          if (std::abs(f->pos.x - z.x) < z.w * .5f) f->poisonT = std::max(f->poisonT, 1.2f);
        }
        if (dt > 0 && rnd(0, 1) < dt * (z.kind == ZoneKind::PoisonCloud ? 30 : 8)) {
          Particle& p = fx_.spawn();
          p = Particle{{z.x + rnd(-z.w * .45f, z.w * .45f), GROUND_Y - (z.kind == ZoneKind::PoisonCloud ? rnd(20, 160) : 4.f)},
                       {rnd(-15, 15), rnd(-40, -10)}, 1.2f, 1.2f, rnd(20, 40), 0, 0, 0, sf::Color(90, 200, 90, 70), 3};
        }
        break;
    }
  }
  std::erase_if(zones_, [](const Zone& z) { return z.t > z.life; });
}

// ================================================================== main update
void Game::updateFight(float realDt) {
  using K = sf::Keyboard::Key;
  if (pressed(K::Escape) || pressed(K::P)) { paused_ = !paused_; pauseSel_ = 0; audio_.play(Sfx::UiMove); }
  if (paused_) {
    std::vector<sf::FloatRect> rects;
    for (int i = 0; i < 4; i++) rects.push_back(sf::FloatRect({W / 2 - 180, 300 + i * 56.f}, {360, 48}));
    int r = menuInput(pauseSel_, 4, rects);
    if (r == 0) paused_ = false;
    else if (r == 1) startFight();
    else if (r == 2) { paused_ = false; settingsSel_ = 0; settingsReturn_ = Mode::Fight; setMode(Mode::Settings); }
    else if (r == 3) { paused_ = false; setMode(Mode::Map); audio_.playMusic(Track::Story, 2.f); audio_.setAmbience(true, false); }
    return;
  }
  float dt = realDt * timeScale_;
  if (hitstop_ > 0) { hitstop_ -= realDt; dt = 0; }
  shake_ = std::max(0.f, shake_ - realDt * 40.f);
  aberr_ = std::max(0.f, aberr_ - realDt * .06f);
  flash_ = std::max(0.f, flash_ - realDt * 1.2f);
  bannerT_ = std::max(0.f, bannerT_ - realDt);
  comboShowT_ = std::max(0.f, comboShowT_ - realDt);
  castLabelT_ = std::max(0.f, castLabelT_ - realDt);
  darkT_ = std::max(0.f, darkT_ - dt);
  insightT_ = std::max(0.f, insightT_ - dt);
  phaseT_ += realDt;
  stage_.update(dt);
  fx_.update(dt);

  Intent in1, in2;
  bool live = phase_ == Phase::Fighting;
  if (live) {
    if (test_.empty()) in1 = playerIntent();
    else { in1 = ai1_.decide(dt, p1_, p2_, 1, 0); in1.power = rnd(0, 1) < dt * .3f; }
    if (in1.power) heroPower();
    float threat = 0;
    for (auto& p : proj_) if (p.owner == 0 && std::abs(p.pos.x - p2_.pos.x) < 380 && (p2_.pos.x - p.pos.x) * p.vel.x > 0) threat = 1;
    // the villain thinks in its own (possibly slowed) time
    float vdt = dt * (p2_.slowT > 0 ? .45f : 1.f);
    in2 = ai_.decide(vdt, p2_, p1_, settings_.difficulty, threat);
    if (ai_.wantPower != Power::None && !cast_.active) castPower(p2_, p1_, ai_.wantPower);
    timer_ -= dt; matchTime_ += dt;
    updateHazards(dt);
  }
  if (p1_.state == St::Attack && p1_.curMove == MoveId::Ultimate) mUsedProjectile_ = true;
  const float armorBefore = p2_.armor;
  if (dt > 0) {
    hits_.clear(); spawns_.clear();
    float d1 = dt * (p1_.slowT > 0 ? .55f : 1.f), d2 = dt * (p2_.slowT > 0 ? .45f : 1.f);
    p1_.update(d1, in1, p2_, audio_, hits_, spawns_, stage_.left, stage_.right);
    p2_.update(d2, in2, p1_, audio_, hits_, spawns_, stage_.left, stage_.right);
    // pending villain cast
    if (cast_.active) {
      if (p2_.state != St::Cast && p2_.stateT < .05f && cast_.fireAt > 0) {}
      if (p2_.state == St::Cast && p2_.stateT >= cast_.fireAt) { firePower(p2_, p1_, cast_.power); cast_.active = false; }
      else if (p2_.state != St::Cast) {
        cast_.active = false; mInterrupts_++;
        banner_ = "INTERRUPTED"; bannerSub_ = "Byahagaritswe"; bannerT_ = 1.f; castLabelT_ = 0;
      }
    }
    // clones
    for (auto& c : clones_) {
      c.life -= dt;
      Intent ci; float dx = p1_.pos.x - c.f.pos.x;
      if (!c.attacked && std::abs(dx) < 150 && c.f.idleLike()) { ci.attack = Intent::Heavy; c.attacked = true; }
      else if (!c.attacked) ci.moveX = dx > 0 ? 1.f : -1.f;
      c.f.update(dt, ci, p1_, audio_, hits_, spawns_, stage_.left, stage_.right);
      c.f.alphaMul = clampf(c.life / .4f, 0, .85f);
    }
    std::erase_if(clones_, [](const Clone& c) { return c.life <= 0; });
    for (auto& h : hits_) onHit(h);
    for (auto& s : spawns_) {
      Fighter& o = s.owner == 0 ? p1_ : p2_;
      if (s.owner == 0) mUsedProjectile_ = true;
      ProjKind k = s.owner == 0 ? (hero_ == 0 ? ProjKind::HeroBlade : ProjKind::HeroSpear) : ProjKind::Shadow;
      spawnProjectile(k, s.pos, {s.dir * 820.f, 0}, s.owner, 15.f * o.def->power * o.dmgMul);
      audio_.play(Sfx::SpecialBlast, .8f, s.owner == 0 ? 1.1f : .8f);
    }
    if (p2_.state == St::Idle || p2_.state == St::Walk || p2_.state == St::Block) p1_.comboCount = 0;
    if (p1_.state == St::Idle || p1_.state == St::Walk || p1_.state == St::Block) p2_.comboCount = 0;
    applyStatusDamage(p1_, dt); applyStatusDamage(p2_, dt);
  }
  if (armorBefore > 0 && p2_.armor <= 0) mShieldBreaks_++;
  updateProjectiles(dt);
  updateZones(dt);
  for (Fighter* f : {&p1_, &p2_})
    if ((f->state == St::Knockdown || f->state == St::KO) && f->grounded && f->stateT < .05f + dt) fx_.dust({f->pos.x, GROUND_Y}, 10);

  // rage + halfway banners
  bool hasRage = std::find(p2_.def->powers.begin(), p2_.def->powers.end(), Power::Rage) != p2_.def->powers.end();
  if (hasRage && !rageAnnounced_ && p2_.hp < p2_.maxHp * .4f && p2_.hp > 0) {
    rageAnnounced_ = true; p2_.rageT = 999;
    banner_ = "RAGE"; bannerSub_ = "Uburakari - faster and stronger"; bannerT_ = 2.f;
    audio_.play(Sfx::Roar, 1.f, .8f); shake_ = 16;
  }
  if (level_ == 19 && !halfAnnounced_ && p2_.hp < p2_.maxHp * .5f && p2_.hp > 0) {
    halfAnnounced_ = true; p2_.rageT = 999;
    banner_ = "\"BEHIND THIS MASK THERE IS ONLY SILENCE!\""; bannerSub_ = "Ituze ryuzuye"; bannerT_ = 2.6f;
    audio_.play(Sfx::Teleport, 1.f, .6f); audio_.play(Sfx::KO, .5f, .7f); shake_ = 18; flash_ = .25f; darkT_ = 4;
    fx_.burst(p2_.j.chest, sf::Color(255, 200, 80), 120, 900);
  }

  // ---------------------------------------------------------- round flow
  switch (phase_) {
    case Phase::Intro:
      if (phaseT_ > 1.5f && phaseT_ - realDt <= 1.5f) { audio_.play(Sfx::Gong, 1.f); shake_ = 8; }
      if (phaseT_ > 2.3f) { phase_ = Phase::Fighting; phaseT_ = 0; }
      break;
    case Phase::Fighting:
      if (p1_.hp <= 0 || p2_.hp <= 0 || timer_ <= 0) {
        phase_ = Phase::KO; phaseT_ = 0;
        if (timer_ <= 0 && p1_.hp > 0 && p2_.hp > 0) {
          banner_ = "TIME"; bannerSub_ = "Igihe kirarangiye"; bannerT_ = 2.5f; audio_.play(Sfx::Gong, 1.f);
          if (p1_.hp / p1_.maxHp >= p2_.hp / p2_.maxHp) p2_.hp = 0.0001f; else p1_.hp = 0.0001f;
        } else { timeScale_ = .22f; audio_.play(Sfx::KO, 1.f); flash_ = .35f; shake_ = 20; aberr_ = .03f; }
      }
      break;
    case Phase::KO:
      timeScale_ = phaseT_ < 1.4f ? .22f : std::min(1.f, timeScale_ + realDt * 2);
      if (phaseT_ > 3.f) {
        bool p1won = p1_.hp > .001f && (p2_.hp <= .001f || p1_.hp / p1_.maxHp >= p2_.hp / p2_.maxHp);
        if (p1won) wins1_++; else wins2_++;
        (p1won ? p1_ : p2_).setVictory();
        phase_ = (wins1_ >= 2 || wins2_ >= 2) ? Phase::MatchOver : Phase::RoundOver; phaseT_ = 0; timeScale_ = 1;
        if (phase_ == Phase::MatchOver) {
          won_ = wins1_ >= 2;
          missionDone_ = won_ && missionPassed();
          if (won_ && !missionDone_) won_ = false;   // the fight was won, but the mission was not
          if (!won_) { losses_++; blessing_ = std::min(3, blessing_ + 1); }
          audio_.playMusic(Track::None, 1.f);
          audio_.play(won_ ? Sfx::Victory : Sfx::Defeat, 1.f);
        }
      }
      break;
    case Phase::RoundOver:
      if (phaseT_ > 2.f) { round_++; startRound(); }
      break;
    case Phase::MatchOver:
      if (phaseT_ > 2.5f) { resultSel_ = 0; setMode(Mode::Result); }
      break;
  }

  // ---------------------------------------------------------- camera
  float mid = (p1_.pos.x + p2_.pos.x) * .5f, dist = std::abs(p1_.pos.x - p2_.pos.x);
  float targetZoom = clampf(1.3f - (dist - 160) / 1500.f, 1.f, 1.3f);
  if (phase_ == Phase::KO && phaseT_ < 1.6f) targetZoom = 1.55f;
  if (phase_ == Phase::Intro) targetZoom = 1.15f + .1f * smooth(phaseT_ / 2.3f);
  zoom_ += (targetZoom - zoom_) * std::min(1.f, realDt * 3.f);
  float half = W / 2 / zoom_;
  float targetX = clampf(mid, stage_.left + half, stage_.right - half);
  if (phase_ == Phase::KO && phaseT_ < 1.6f) targetX = (p1_.hp <= 0 ? p1_ : p2_).pos.x;
  camX_ += (targetX - camX_) * std::min(1.f, realDt * 5.f);
  camY_ = GROUND_Y - (600.f + 30.f * (zoom_ - 1) - H / 2) / zoom_;
  camY_ -= std::min(std::max(GROUND_Y - p1_.pos.y, GROUND_Y - p2_.pos.y) * .3f, 90.f);
}

// ================================================================== rendering
void Game::collectLights() {
  const LevelDef& L = data_.levels[level_];
  ambient_ = L.ambient;
  if (L.hazard == Hazard::Darkness) ambient_ *= .7f;
  if (darkT_ > 0) ambient_ *= .4f + .6f * (1 - std::min(1.f, darkT_));
  ambientCol_ = L.tint;
  auto scr = [&](V2 w) { return (w - V2{camX_, camY_}) * zoom_ + V2{W / 2, H / 2}; };
  auto add = [&](V2 w, float r, float i, sf::Color c) { if (lights_.size() < 10) lights_.push_back({scr(w), r * zoom_, i, c}); };
  float dark = clampf(1.f - ambient_, 0, 1);
  add(p1_.j.chest, 260, .25f + dark * .9f, sf::Color(255, 235, 210));
  add(p2_.j.chest, 220, .2f + dark * .8f, p2_.def->look.glow.a ? p2_.def->look.glow : p2_.def->rim);
  for (auto& p : proj_) add(p.pos, 170 * p.size, .9f, p.col);
  for (auto& z : zones_)
    if (z.t >= 0 && (z.kind == ZoneKind::Eruption || z.kind == ZoneKind::Lava || z.kind == ZoneKind::IceSpike)) {
      float k = z.t < z.warn ? z.t / z.warn * .4f : 1.f - (z.t - z.warn) / (z.life - z.warn);
      add({z.x, GROUND_Y - 30}, 240, 1.2f * k, z.kind == ZoneKind::IceSpike ? sf::Color(150, 220, 255) : sf::Color(255, 120, 40));
    }
  if (insightT_ > 0) add(p1_.j.head, 200, .5f, sf::Color(120, 170, 255));
}

void Game::drawZones(sf::RenderTarget& rt, bool front) {
  for (auto& z : zones_) {
    if (z.t < 0) continue;
    bool warn = z.t < z.warn;
    sf::Color c = z.kind == ZoneKind::IceSpike ? sf::Color(150, 220, 255) : z.kind == ZoneKind::Rock ? sf::Color(220, 200, 170)
                : (z.kind == ZoneKind::PoisonCloud || z.kind == ZoneKind::PoisonPool) ? sf::Color(100, 230, 100) : sf::Color(255, 110, 40);
    if (!front) {
      // ground telegraph ellipse
      float pulse = warn ? .5f + .5f * std::sin(z.t * 18) : 1.f;
      sf::CircleShape e(1, 30); e.setOrigin({1, 1}); e.setScale({z.w * .5f, 10}); e.setPosition({z.x, GROUND_Y + 4});
      e.setFillColor(alpha(c, (z.kind == ZoneKind::PoisonPool ? .45f : warn ? .25f * pulse : .5f)));
      e.setOutlineThickness(.15f); e.setOutlineColor(alpha(c, .8f * pulse));
      rt.draw(e, sf::BlendAdd);
      if (z.kind == ZoneKind::Rock && warn && z.t > z.warn - .35f) {  // falling boulder
        float k = (z.t - (z.warn - .35f)) / .35f;
        sf::CircleShape rock(26, 7); rock.setOrigin({26, 26}); rock.setPosition({z.x, lerp(-200, GROUND_Y - 26, k * k)});
        rock.setFillColor(sf::Color(70, 60, 54)); rock.setOutlineThickness(3); rock.setOutlineColor(sf::Color(40, 34, 30)); rt.draw(rock);
      }
    } else if (!warn && (z.kind == ZoneKind::IceSpike || z.kind == ZoneKind::Eruption || z.kind == ZoneKind::Lava)) {
      float k = 1.f - (z.t - z.warn) / std::max(.01f, z.life - z.warn);
      if (z.kind == ZoneKind::IceSpike) {
        for (int i = 0; i < 5; i++) {
          float x = z.x + (i - 2) * z.w * .18f, h = (90.f + (i % 2) * 40.f) * std::min(1.f, (z.t - z.warn) * 8) * k;
          sf::ConvexShape sp(3); sp.setPoint(0, {x - 12, GROUND_Y}); sp.setPoint(1, {x + 2, GROUND_Y - h}); sp.setPoint(2, {x + 12, GROUND_Y});
          sp.setFillColor(sf::Color(190, 235, 255, std::uint8_t(220 * k))); rt.draw(sp);
        }
      } else {
        sf::Sprite g(gfx_.glow); g.setOrigin({64, 64}); g.setScale({z.w / 70.f, 3.2f * k}); g.setPosition({z.x, GROUND_Y - 120 * k});
        g.setColor(alpha(sf::Color(255, 140, 40), .8f * k)); rt.draw(g, sf::BlendAdd);
      }
    }
  }
}

void Game::drawProjectiles(sf::RenderTarget& rt) {
  for (auto& p : proj_) {
    sf::Sprite g(gfx_.glow); g.setOrigin({64, 64}); g.setPosition(p.pos);
    g.setScale(V2{2.f, 1.3f} * p.size); g.setColor(alpha(p.col, .8f)); rt.draw(g, sf::BlendAdd);
    g.setScale(V2{.7f, .55f} * p.size); g.setColor(sf::Color::White); rt.draw(g, sf::BlendAdd);
    if (p.kind == ProjKind::HeroBlade || p.kind == ProjKind::Shadow || p.kind == ProjKind::Ice) {
      V2 d = norm(p.vel), n{-d.y, d.x};
      sf::ConvexShape cres(4);
      cres.setPoint(0, p.pos + d * 18.f); cres.setPoint(1, p.pos + n * 26.f - d * 6.f); cres.setPoint(2, p.pos - d * 2.f); cres.setPoint(3, p.pos - n * 26.f - d * 6.f);
      cres.setFillColor(alpha(mix(p.col, sf::Color::White, .5f), .9f)); rt.draw(cres, sf::BlendAdd);
    }
    if (p.kind == ProjKind::HeroSpear) {
      V2 d = norm(p.vel);
      sf::Vertex ln[2] = {{p.pos - d * 60.f, alpha(p.col, 0)}, {p.pos + d * 20.f, sf::Color::White}};
      rt.draw(ln, 2, sf::PrimitiveType::Lines, sf::BlendAdd);
    }
  }
}

void Game::drawFight() {
  sf::RenderTarget& rt = *rt_;
  V2 sh{0, 0};
  if (settings_.shake && shake_ > 0) sh = {rnd(-shake_, shake_), rnd(-shake_, shake_) * .6f};
  float cx = camX_ + sh.x / zoom_, cy = camY_ + sh.y / zoom_;
  drawBack(stage_, cx, zoom_, cy);
  rt.setView(sf::View(V2{cx, cy}, V2{W / zoom_, H / zoom_}));
  stage_.drawGround(rt, gfx_);
  drawZones(rt, false);
  sf::Color tint = data_.levels[level_].tint;
  p1_.drawShadow(rt); p2_.drawShadow(rt);
  for (auto& c : clones_) c.f.draw(rt, gfx_.glow, time_, tint);
  bool p1Front = p1_.state == St::Attack || p2_.state == St::Hitstun || p2_.state == St::Knockdown;
  if (p1Front) { p2_.draw(rt, gfx_.glow, time_, tint); p1_.draw(rt, gfx_.glow, time_, tint); }
  else { p1_.draw(rt, gfx_.glow, time_, tint); p2_.draw(rt, gfx_.glow, time_, tint); }
  // Lysandros reads attacks: a red warning over the villain during wind-ups and casts
  if (p1_.def->heroPower == HeroPower::Insight && phase_ == Phase::Fighting) {
    const Move& m = move(p2_.curMove);
    bool winding = (p2_.state == St::Attack && p2_.stateT < m.startup / p2_.def->attackSpeed) || p2_.state == St::Cast;
    if (winding) {
      V2 p = p2_.j.head + V2{0, -55};
      sf::Sprite g(gfx_.glow); g.setOrigin({64, 64}); g.setScale({.6f, .6f}); g.setPosition(p); g.setColor(sf::Color(255, 60, 40, 220)); rt.draw(g, sf::BlendAdd);
      sf::ConvexShape tri(3); tri.setPoint(0, p + V2{0, -16}); tri.setPoint(1, p + V2{14, 10}); tri.setPoint(2, p + V2{-14, 10});
      tri.setFillColor(sf::Color(255, 70, 50)); tri.setOutlineThickness(2); tri.setOutlineColor(sf::Color(40, 0, 0)); rt.draw(tri);
    }
  }
  drawProjectiles(rt);
  drawZones(rt, true);
  fx_.draw(rt, gfx_);
  collectLights();
  // casting label above the villain (everyone can read the telegraph)
  V2 castPos = (p2_.j.head - V2{camX_, camY_}) * zoom_ + V2{W / 2, H / 2 - 70};
  rt.setView(sf::View(sf::FloatRect({0, 0}, {W, H})));
  stage_.drawFront(rt, gfx_, cx, zoom_);
  if (castLabelT_ > 0 && p2_.state == St::Cast)
    text(castLabel_, gfx_.title, 18, castPos, alpha(p2_.def->rim, std::min(1.f, castLabelT_ * 2)), .5f, 2, sf::Color::Black, 2);
  if (phase_ == Phase::KO && phaseT_ < 1.6f) {
    sf::RectangleShape t({W, H}); t.setFillColor(sf::Color(120, 0, 0, std::uint8_t(50 * (1 - phaseT_ / 1.6f)))); rt.draw(t);
  }
  drawHUD();
}

void Game::drawHUD() {
  sf::RenderTarget& rt = *rt_;
  auto bar = [&](const Fighter& f, bool right) {
    float x0 = right ? W - 150 : 150, wMax = 420, h = 22, y = 40;
    auto para = [&](float frac, float yy, float hh, sf::Color c, sf::Color c2) {
      float w = wMax * clampf(frac, 0, 1); float sl = 10;
      sf::VertexArray va(sf::PrimitiveType::TriangleStrip);
      if (!right) { va.append({{x0 + sl, yy}, c}); va.append({{x0 + sl + w, yy}, c2}); va.append({{x0, yy + hh}, c}); va.append({{x0 + w, yy + hh}, c2}); }
      else { va.append({{x0 - sl - w, yy}, c2}); va.append({{x0 - sl, yy}, c}); va.append({{x0 - w, yy + hh}, c2}); va.append({{x0, yy + hh}, c}); }
      rt.draw(va);
    };
    // portrait
    portraitAt(f.def->portrait, sf::FloatRect({right ? W - 130.f : 30.f, 22}, {100, 128}), 1.f, false, f.def->rim);
    para(1, y - 3, h + 6, sf::Color(0, 0, 0, 170), sf::Color(0, 0, 0, 170));
    para(f.shownHp / f.maxHp, y, h, sf::Color(255, 240, 230), sf::Color(255, 120, 100));
    float hpf = f.hp / f.maxHp;
    sf::Color hc = hpf < .3f ? mix(sf::Color(255, 60, 60), sf::Color(255, 140, 90), .5f + .5f * std::sin(time_ * 10)) : f.def->rim;
    para(hpf, y, h, mix(hc, sf::Color::Black, .25f), hc);
    para(hpf, y, 5, alpha(sf::Color::White, .35f), alpha(sf::Color::White, .1f));
    if (f.armorMax > 0) para(f.armor / f.armorMax, y + h - 5, 5, sf::Color(255, 215, 120), sf::Color(255, 240, 180));
    para(1, y + h + 8, 8, sf::Color(0, 0, 0, 150), sf::Color(0, 0, 0, 150));
    bool ready = f.energy >= 40;
    sf::Color ec = ready ? mix(sf::Color(140, 200, 255), sf::Color::White, .5f + .5f * std::sin(time_ * 8)) : sf::Color(90, 140, 200);
    para(f.energy / 100.f, y + h + 8, 8, ec, ec);
    float tw = text(f.def->name, gfx_.title, 20, {x0, y + h + 22}, sf::Color::White, right ? 1.f : 0.f, 1.5f, sf::Color::Black, 2);
    text("(" + f.def->kin + ")", gfx_.italic, 13, {right ? x0 - tw - 10 : x0 + tw + 10, y + h + 27}, sf::Color(230, 220, 210), right ? 1.f : 0.f, 1);
    // status tags
    std::vector<std::pair<std::string, sf::Color>> tags;
    if (f.burnT > 0) tags.push_back({"BURNING", {255, 130, 50}});
    if (f.poisonT > 0) tags.push_back({"POISON", {120, 255, 120}});
    if (f.slowT > 0) tags.push_back({"SLOWED", {150, 200, 255}});
    if (f.frozenT > 0) tags.push_back({"FROZEN", {190, 240, 255}});
    if (f.markT > 0) tags.push_back({"MARKED", {255, 215, 110}});
    if (f.armor > 0) tags.push_back({"SHIELD", {255, 215, 120}});
    if (f.rageT > 0) tags.push_back({"RAGE", {255, 70, 60}});
    float tx = right ? x0 : x0;
    for (auto& [s, c] : tags) {
      float w = text(s, gfx_.ui, 12, {tx, y + h + 52}, c, right ? 1.f : 0.f, 1, sf::Color::Black, 1.5f);
      tx += right ? -(w + 12) : (w + 12);
    }
    if (f.index == 0) {
      const char* pw = f.def->heroPower == HeroPower::Insight ? "[U] INSIGHT" : "[U] MARK";
      text(std::string(pw) + (f.energy >= 50 ? "   [I] PROJECTILE" : ""), gfx_.ui, 12, {x0 + wMax, y + h + 52}, ready ? ec : sf::Color(120, 130, 150), 1.f, 1);
    }
    int wins = f.index == 0 ? wins1_ : wins2_;
    for (int k = 0; k < 2; k++) {
      sf::CircleShape c(6); c.setOrigin({6, 6});
      c.setPosition({right ? x0 - wMax + 16 + k * 18.f : x0 + wMax - 16 - k * 18.f, y - 12});
      c.setFillColor(k < wins ? sf::Color(255, 200, 120) : sf::Color(0, 0, 0, 150));
      c.setOutlineThickness(1.5f); c.setOutlineColor(sf::Color(255, 220, 180)); rt.draw(c);
    }
  };
  bar(p1_, false); bar(p2_, true);
  sf::ConvexShape dia(4);
  dia.setPoint(0, {W / 2, 20}); dia.setPoint(1, {W / 2 + 38, 50}); dia.setPoint(2, {W / 2, 80}); dia.setPoint(3, {W / 2 - 38, 50});
  dia.setFillColor(sf::Color(0, 0, 0, 190)); dia.setOutlineThickness(2); dia.setOutlineColor(sf::Color(255, 200, 140)); rt.draw(dia);
  text(std::to_string(std::max(0, int(std::ceil(timer_)))), gfx_.title, 26, {W / 2, 33}, sf::Color::White, .5f);
  const LevelDef& L = data_.levels[level_];
  text(L.place, gfx_.ui, 12, {W / 2, 88}, sf::Color(230, 220, 200, 200), .5f, 1, sf::Color::Black, 2);
  {
    bool ok = missionPassed();
    std::string mtxt = "MISSION: " + missionProgress();
    text(mtxt, gfx_.ui, 15, {W / 2, 106}, ok ? sf::Color(170, 255, 170) : sf::Color(255, 215, 150), .5f, 1.2f, sf::Color::Black, 1);
  }

  if (comboShowT_ > 0 && comboShow_ >= 2) {
    float a = std::min(1.f, comboShowT_ * 2), sc = 1 + .3f * std::max(0.f, comboShowT_ - 1.1f) * 3;
    text(std::to_string(comboShow_) + " HITS", gfx_.title, 38 * sc, {60, 220}, alpha(sf::Color(255, 210, 150), a), 0, 2, sf::Color::Black, 2);
    text("(inshuro " + std::to_string(comboShow_) + ")", gfx_.italic, 17, {64, 266}, alpha(sf::Color::White, a), 0, 1);
  }
  auto big = [&](const std::string& a, const std::string& b, float t, sf::Color c) {
    float al = std::min(1.f, t * 4), sc = 1 + std::max(0.f, .25f - t) * 2;
    text(a, gfx_.title, 80 * sc, {W / 2, 250 - 20 * (sc - 1)}, alpha(c, al), .5f, 3, sf::Color(0, 0, 0, 200), 6);
    if (!b.empty()) text("(" + b + ")", gfx_.italic, 26, {W / 2, 356}, alpha(sf::Color::White, al), .5f, 1.5f);
  };
  if (phase_ == Phase::Intro) {
    if (phaseT_ < 1.5f) big("ROUND " + std::to_string(round_), "Icyiciro cya " + std::to_string(round_), phaseT_, sf::Color(255, 230, 200));
    else big("FIGHT!", "Rwana!", phaseT_ - 1.5f, sf::Color(255, 170, 90));
  } else if (phase_ == Phase::KO && phaseT_ > .15f && banner_ != "TIME") {
    big("K.O.", "Yatsinzwe", phaseT_ - .15f, sf::Color(255, 70, 60));
  } else if ((phase_ == Phase::RoundOver || phase_ == Phase::MatchOver) && mode_ != Mode::Result) {
    bool p1won = p1_.state == St::Victory;
    if (phase_ == Phase::MatchOver) big(p1won ? "VICTORY" : "DEFEATED", p1won ? "Intsinzi" : "Watsinzwe", phaseT_, p1won ? sf::Color(255, 210, 120) : sf::Color(200, 60, 60));
    else big(p1won ? "ROUND WON" : "ROUND LOST", "", phaseT_, p1won ? sf::Color(255, 210, 120) : sf::Color(220, 90, 90));
  }
  if (bannerT_ > 0 && !banner_.empty() && phase_ == Phase::Fighting) {
    float a = std::min(1.f, bannerT_ * 2);
    text(banner_, gfx_.title, 30, {W / 2, 160}, alpha(sf::Color(255, 210, 120), a), .5f, 2, sf::Color::Black, 3);
    text("(" + bannerSub_ + ")", gfx_.italic, 18, {W / 2, 202}, alpha(sf::Color::White, a), .5f, 1);
  }
  if (paused_) {
    dimAll(sf::Color(0, 0, 0, 170));
    text("PAUSED", gfx_.title, 56, {W / 2, 170}, sf::Color::White, .5f, 0, sf::Color::Black, 6);
    text("(Hagarara)", gfx_.italic, 20, {W / 2, 240}, sf::Color(255, 200, 140), .5f);
    drawMenuList({"RESUME", "RESTART", "SETTINGS", "WORLD MAP"}, {"Komeza", "Ongera utangire", "Igenamiterere", "Ikarita"}, pauseSel_, {W / 2 - 150, 300}, 56);
  }
}

void Game::drawResult() {
  drawFight();
  sf::RenderTarget& rt = *rt_;
  float a = smooth(modeT_ * 2);
  dimAll(sf::Color(0, 0, 0, std::uint8_t(160 * a)));
  const FighterDef& V = *p2_.def;
  if (won_) {
    text("MISSION COMPLETE", gfx_.title, 72, {W / 2, 140}, alpha(sf::Color(255, 210, 120), a), .5f, 3, sf::Color::Black, 4);
    text("(Ubutumwa burangiye)  -  " + data_.levels[level_].missionGoal, gfx_.italic, 20, {W / 2, 245}, alpha(sf::Color::White, a), .5f);
    char buf[160];
    std::snprintf(buf, sizeof buf, "%s defeated      Time %d:%02d      Best combo %d hits", V.name.c_str(), int(matchTime_) / 60, int(matchTime_) % 60, bestCombo_);
    text(buf, gfx_.ui, 20, {W / 2, 320}, alpha(sf::Color(230, 230, 230), a), .5f);
    if (modeT_ > 1) text("ENTER  continue  (Komeza)", gfx_.ui, 20, {W / 2, 470}, alpha(sf::Color::White, .5f + .5f * std::sin(time_ * 4)), .5f);
  } else {
    bool wonFight = wins1_ >= 2;
    text(wonFight ? "MISSION FAILED" : "DEFEATED", gfx_.title, wonFight ? 70.f : 80.f, {W / 2, 70}, alpha(sf::Color(220, 70, 70), a), .5f, 3, sf::Color::Black, 4);
    text(wonFight ? "(Ubutumwa ntibwagezweho) - you won the fight, but: " + data_.levels[level_].missionGoal : std::string("(Watsinzwe)"),
         gfx_.italic, wonFight ? 19.f : 24.f, {W / 2, 168}, alpha(sf::Color::White, a), .5f);
    sf::FloatRect pr({W / 2 - 330, 215}, {660, 230});
    panel(pr, .9f * a, V.rim);
    portraitAt(V.portrait, sf::FloatRect({pr.position.x + 20, pr.position.y + 20}, {145, 190}), a, false, V.rim);
    text("HOW TO BEAT " + V.name, gfx_.ui, 14, {pr.position.x + 185, pr.position.y + 24}, alpha(sf::Color(255, 210, 150), a), 0, 0, sf::Color::Black, 2);
    textWrapped(V.tip, gfx_.italic, 18, {pr.position.x + 185, pr.position.y + 52}, 450, alpha(sf::Color::White, a), 25);
    if (blessing_ > 0)
      text("Ancestors' blessing (Umugisha): +" + std::to_string(blessing_ * 12) + " health on your next try", gfx_.ui, 14,
           {pr.position.x + 185, pr.position.y + 190}, alpha(sf::Color(255, 220, 140), a));
    drawMenuList({"TRY AGAIN", "CHANGE HERO", "WORLD MAP"}, {"Ongera ugerageze", "Hindura intwari", "Ikarita"}, resultSel_, {W / 2 - 160, 470}, 50);
  }
}

}  // namespace ig
