// IGIHU - fighter implementation: forward kinematics, animation, combat and cut-out rendering.
#include "Fighter.hpp"

namespace ig {

Pose lerpPose(const Pose& a, const Pose& b, float t) {
  Pose r;
  r.rot = lerp(a.rot, b.rot, t); r.torso = lerp(a.torso, b.torso, t); r.head = lerp(a.head, b.head, t);
  r.aFu = lerp(a.aFu, b.aFu, t); r.aFl = lerp(a.aFl, b.aFl, t); r.aBu = lerp(a.aBu, b.aBu, t);
  r.aBl = lerp(a.aBl, b.aBl, t); r.lFu = lerp(a.lFu, b.lFu, t); r.lFl = lerp(a.lFl, b.lFl, t);
  r.lBu = lerp(a.lBu, b.lBu, t); r.lBl = lerp(a.lBl, b.lBl, t); r.weap = lerp(a.weap, b.weap, t);
  return r;
}

// ---------------------------------------------------------------- poses
namespace P {
inline Pose make(float rot, float torso, float head, float aFu, float aFl, float aBu, float aBl, float lFu, float lFl,
                 float lBu, float lBl, float weap) {
  Pose p; p.rot = rot; p.torso = torso; p.head = head; p.aFu = aFu; p.aFl = aFl; p.aBu = aBu; p.aBl = aBl;
  p.lFu = lFu; p.lFl = lFl; p.lBu = lBu; p.lBl = lBl; p.weap = weap; return p;
}
const Pose idle      = make(0, 8, -6, 38, 82, 12, 100, 24, 30, -18, 16, -20);
const Pose crouch    = make(0, 28, -20, 50, 80, 25, 95, 82, 118, 30, 125, -10);
const Pose block     = make(0, -4, 6, 62, 98, 48, 112, 22, 26, -20, 18, -100);
const Pose cblock    = make(0, 18, -8, 70, 100, 50, 110, 82, 118, 30, 125, -100);
const Pose jump      = make(0, 14, -10, 70, 70, -20, 80, 75, 105, 20, 100, -10);
const Pose fall      = make(0, 6, -6, 80, 40, -40, 60, 30, 40, -10, 30, 0);
const Pose hurt      = make(-12, -22, -28, -30, 50, -55, 40, 10, 20, -30, 25, 60);
const Pose down      = make(-90, 0, -10, -95, 10, -110, 20, -5, 10, 8, 30, 0);
const Pose getup     = make(-10, 30, -10, 60, 30, 30, 40, 90, 125, 20, 120, 0);
const Pose dash      = make(18, 30, -18, -30, 30, -60, 20, 50, 60, -40, 50, 40);
const Pose victory   = make(0, -4, -20, 175, 10, 30, 80, 10, 5, -12, 6, -10);
const Pose ko        = make(-90, 0, -20, -100, 5, -120, 10, -8, 5, 5, 15, 0);
const Pose kneel     = make(0, 20, 10, 30, 60, 10, 80, 80, 90, -5, 160, -10);
const Pose stand     = make(0, 2, 0, 14, 20, 6, 14, 4, 4, -4, 4, -60);
const Pose look      = make(0, -6, -22, 10, 20, -10, 30, 6, 6, -6, 6, -60);
const Pose raise     = make(0, -2, -14, 160, 20, 10, 40, 8, 8, -8, 8, -90);
const Pose bow       = make(0, 40, 20, 20, 20, 10, 20, 6, 6, -6, 6, -60);
const Pose cast      = make(0, -10, -12, 100, 10, 130, 20, 26, 24, -22, 16, -60);
}  // namespace P

const Pose& namedPose(PoseName n) {
  switch (n) {
    case PoseName::Stand: return P::stand; case PoseName::Look: return P::look; case PoseName::Raise: return P::raise;
    case PoseName::Bow: return P::bow; case PoseName::Kneel: return P::kneel; case PoseName::KO: return P::ko;
    case PoseName::Victory: return P::victory; case PoseName::Block: return P::block; case PoseName::Crouch: return P::crouch;
    case PoseName::Cast: return P::cast;
    default: return P::idle;
  }
}

Pose walkPose(float phase) {
  Pose p = P::stand; float s = std::sin(phase), c = std::cos(phase);
  p.lFu = 4 + 28 * s; p.lFl = 8 + 30 * std::max(0.f, c);
  p.lBu = -4 - 28 * s; p.lBl = 8 + 30 * std::max(0.f, -c);
  p.aFu = 10 - 18 * s; p.aBu = 6 + 18 * s; p.torso = 6; p.head = -2;
  return p;
}

const Move& move(MoveId id) {
  static const std::array<Move, size_t(MoveId::COUNT)> moves = [] {
    std::array<Move, size_t(MoveId::COUNT)> m{};
    using P::make;
    m[0] = {"Jab", make(0, 0, -4, 60, 40, 10, 100, 24, 30, -18, 16, -40), make(0, 22, -10, 92, 4, -20, 80, 30, 34, -22, 14, 0),
            .08f, .09f, .15f, 5, {170, 0}, .28f, Limb::Weapon, 22};
    m[0].chain = MoveId::Swing; m[0].lunge = 120;
    m[1] = {"Swing", make(0, -10, 0, 150, 30, 20, 90, 26, 30, -18, 16, -30), make(0, 26, -10, 70, 10, -10, 70, 34, 36, -22, 14, 20),
            .1f, .1f, .18f, 6, {200, -40}, .32f, Limb::Weapon, 24};
    m[1].chain = MoveId::Slam; m[1].lunge = 160;
    m[2] = {"Slam", make(-6, -18, 10, 175, 40, 160, 40, 30, 34, -20, 16, -10), make(6, 38, -24, 40, 10, 30, 20, 50, 70, -20, 10, 30),
            .2f, .1f, .32f, 11, {420, -320}, .45f, Limb::Weapon, 28};
    m[2].overhead = true; m[2].knockdown = true; m[2].heavy = true; m[2].lunge = 220;
    m[3] = {"Kick", make(0, -6, 0, 50, 70, 10, 90, 70, 110, -14, 14, -20), make(0, -18, 4, 30, 90, -10, 90, 96, 0, -18, 6, -20),
            .1f, .1f, .2f, 7, {320, -60}, .32f, Limb::FootF, 22};
    m[3].lunge = 140;
    m[4] = {"Sweep", P::crouch, make(0, 38, -20, 70, 60, 30, 80, 86, 2, 30, 128, -10),
            .12f, .12f, .28f, 8, {120, -380}, .4f, Limb::FootF, 24};
    m[4].low = true; m[4].knockdown = true; m[4].lunge = 160;
    m[5] = {"Rising Strike", P::crouch, make(0, -10, -20, 168, 0, 20, 60, 20, 10, -20, 10, 0),
            .1f, .12f, .3f, 8, {140, -820}, .5f, Limb::Weapon, 28};
    m[5].knockdown = true; m[5].lunge = 80;
    m[6] = {"Whirlwind", make(-4, -14, 0, -60, 40, -80, 40, 20, 30, -24, 20, 60), make(0, 30, -10, 95, 0, 60, 10, 40, 40, -30, 20, 0),
            .26f, .16f, .34f, 14, {560, -300}, .55f, Limb::Weapon, 30};
    m[6].knockdown = true; m[6].heavy = true; m[6].lunge = 380;
    m[7] = {"Air Strike", P::jump, make(0, 30, -20, 120, 0, -20, 60, 70, 100, 20, 90, 30),
            .08f, .16f, .2f, 8, {260, 200}, .35f, Limb::Weapon, 26};
    m[8] = {"Flying Kick", P::jump, make(0, -20, 0, 40, 80, 0, 90, 100, 0, -20, 40, -20),
            .1f, .22f, .2f, 9, {380, -200}, .4f, Limb::FootF, 26};
    m[8].knockdown = true; m[8].lunge = 520;
    m[9] = {"Special", make(0, -10, 0, -40, 60, 120, 40, 30, 40, -30, 24, 60), make(0, 24, -10, 92, 0, -30, 60, 40, 50, -34, 14, 0),
            .32f, .1f, .38f, 0, {0, 0}, 0, Limb::HandF, 0};
    m[9].heavy = true;
    m[10] = {"Charge", make(0, 40, -10, 20, 60, -20, 60, 60, 90, -20, 60, -40), make(0, 48, -14, 60, 40, -40, 50, 50, 60, -40, 40, -30),
             .45f, .6f, .4f, 13, {620, -360}, .55f, Limb::Body, 34};
    m[10].knockdown = true; m[10].heavy = true; m[10].lunge = 880;
    m[11] = {"Ultimate", P::crouch, make(0, 30, -10, 60, 0, 50, 10, 50, 40, -30, 20, -10),
             .62f, .26f, .6f, 30, {700, -520}, .7f, Limb::Weapon, 44};
    m[11].knockdown = true; m[11].heavy = true; m[11].overhead = true; m[11].lunge = 460;
    return m;
  }();
  return moves[size_t(id)];
}

// ---------------------------------------------------------------- fighter
Fighter::Fighter(const FighterDef* d, float x, int face, int idx) : def(d), facing(face), index(idx) {
  maxHp = hp = shownHp = def->maxHp;
  if (const rig::CharacterModel* m = rig::modelFor(def->id)) rigInst = std::make_shared<rig::CharacterInstance>(m);
  resetForRound(x, face);
}

void Fighter::resetForRound(float x, int face) {
  pos = {x, GROUND_Y}; vel = {0, 0}; facing = face;
  hp = shownHp = maxHp; energy = std::min(energy, 30.f);
  state = St::Idle; stateT = 0; invuln = 0; flash = 0; alphaMul = 1; comboCount = 0;
  burnT = poisonT = slowT = frozenT = markT = rageT = 0; armor = armorMax;
  pose_ = from_ = P::idle; grounded = true;
  trail_.clear(); ghosts_.clear(); chainsInit_ = false;
  computeJoints(pose_);
}

static inline V2 dDown(float a, int f) { float r = a * DEG; return {std::sin(r) * f, std::cos(r)}; }
static inline V2 dUp(float a, int f) { float r = a * DEG; return {std::sin(r) * f, -std::cos(r)}; }
// unit vector perpendicular to `up`, pointing to the side the fighter faces
static inline V2 forwardOf(V2 up, int facing) {
  V2 fw{-up.y, up.x};
  if ((fw.x >= 0) != (facing > 0)) fw = -fw;
  return fw;
}

float Fighter::weaponLen() const {
  switch (def->look.weapon) {
    case Weapon::Sword: return 72; case Weapon::Spear: return 104; case Weapon::Staff: return 96;
    case Weapon::Daggers: return 34; case Weapon::Fan: return 36; case Weapon::Axe: return 70;
    case Weapon::Claws: return 32; case Weapon::Orb: return 16; case Weapon::Glaive: return 106;
    case Weapon::Cane: return 70; case Weapon::Mace: return 60; default: return 0;
  }
}

void Fighter::computeJoints(const Pose& p) {
  const Build& b = def->build; const float s = b.s; const int f = facing;
  Joints J;
  float hipH = (b.thigh + b.shin) * s * .97f;
  J.hip = {pos.x, pos.y - hipH};
  J.torsoAng = p.torso + p.rot;
  J.chest = J.hip + dUp(J.torsoAng, f) * b.torso * s;
  J.headAng = p.torso + p.head + p.rot;
  J.neck = J.chest + dUp(J.headAng, f) * b.neck * s;
  J.head = J.neck + dUp(J.headAng, f) * b.headR * s;
  J.sh = J.chest - dUp(J.torsoAng, f) * 5.f * s;
  J.elF = J.sh + dDown(p.aFu - p.rot, f) * b.upArm * s;
  J.haF = J.elF + dDown(p.aFu + p.aFl - p.rot, f) * b.foreArm * s;
  J.elB = J.sh + dDown(p.aBu - p.rot, f) * b.upArm * s;
  J.haB = J.elB + dDown(p.aBu + p.aBl - p.rot, f) * b.foreArm * s;
  J.knF = J.hip + dDown(p.lFu - p.rot, f) * b.thigh * s;
  J.ftF = J.knF + dDown(p.lFu - p.lFl - p.rot, f) * b.shin * s;
  J.knB = J.hip + dDown(p.lBu - p.rot, f) * b.thigh * s;
  J.ftB = J.knB + dDown(p.lBu - p.lBl - p.rot, f) * b.shin * s;
  V2 w = dDown(p.aFu + p.aFl + p.weap - p.rot, f);
  V2 wb = dDown(p.aBu + p.aBl + p.weap * .6f - p.rot, f);
  float L = weaponLen() * s;
  J.wA = J.wB = J.haF; J.wA2 = J.wB2 = J.haB;
  switch (def->look.weapon) {
    case Weapon::Sword: J.wA = J.haF - w * 10.f * s; J.wB = J.haF + w * L; break;
    case Weapon::Spear: case Weapon::Staff: case Weapon::Glaive: J.wA = J.haF - w * 42.f * s; J.wB = J.haF + w * L; break;
    case Weapon::Axe: case Weapon::Mace: J.wA = J.haF - w * 10.f * s; J.wB = J.haF + w * L; break;
    case Weapon::Cane: J.wA = J.haF; J.wB = J.haF + V2{0, 1} * L; break;
    case Weapon::Daggers: case Weapon::Claws:
      J.wA = J.haF; J.wB = J.haF + w * L; J.wA2 = J.haB; J.wB2 = J.haB + wb * L; break;
    case Weapon::Fan: case Weapon::Orb: J.wA = J.haF; J.wB = J.haF + w * L; break;
    default: break;
  }
  if (grounded && state != St::Jump) {
    const float t = s * b.thick;
    bool lying = std::abs(p.rot) > 45.f;   // knocked down / KO poses
    // Lying bodies rest on the torso and head (not on outstretched arms); standing bodies rest on the feet.
    float lowest = lying ? std::max({J.hip.y + 12.f * t, J.chest.y + 14.f * t, J.head.y + b.headR * s, J.knF.y + 8.f * t, J.knB.y + 8.f * t})
                         : std::max({J.ftF.y, J.ftB.y, J.knF.y, J.knB.y, J.hip.y + 10 * s, J.head.y + b.headR * s,
                                     J.haF.y, J.haB.y, J.chest.y + 10 * s});
    float off = pos.y - (lying ? 0.f : 3.f * s) - lowest;
    bool free = lying || state == St::GetUp || hasOverride_;
    if (!free) off = std::min(off, 18.f);
    for (V2* v : {&J.hip, &J.chest, &J.neck, &J.head, &J.sh, &J.elF, &J.haF, &J.elB, &J.haB, &J.knF, &J.ftF, &J.knB,
                  &J.ftB, &J.wA, &J.wB, &J.wA2, &J.wB2})
      v->y += off;
    // nothing pokes through the floor
    for (V2* v : {&J.elF, &J.haF, &J.elB, &J.haB, &J.knF, &J.ftF, &J.knB, &J.ftB, &J.wA, &J.wB, &J.wA2, &J.wB2})
      v->y = std::min(v->y, pos.y - 2.f);
  }
  j = J;
}

Pose Fighter::currentPose() const {
  if (hasOverride_) {
    Pose p = override_; float br = std::sin(time * 2.2f);
    p.torso += br * 1.2f; p.aFu += br * 2.f; p.aBu -= br * 2.f; return p;
  }
  const float br = std::sin(time * 3.1f + index);
  switch (state) {
    case St::Idle: { Pose p = P::idle; p.torso += br * 2.f; p.aFu += br * 3.f; p.aBu -= br * 2.f; p.lFl += br * 2.f; p.lBl += br * 2.f; return p; }
    case St::Walk: {
      Pose p = P::idle; float s = std::sin(walkPhase_), c = std::cos(walkPhase_);
      p.lFu = 22 + 26 * s; p.lFl = 22 + 28 * std::max(0.f, c);
      p.lBu = -16 - 26 * s; p.lBl = 16 + 28 * std::max(0.f, -c);
      p.torso += 4; p.aBu = 10 - 14 * s; return p;
    }
    case St::Crouch: return P::crouch;
    case St::Jump: return vel.y < 0 ? P::jump : lerpPose(P::jump, P::fall, clampf(vel.y / 600.f, 0, 1));
    case St::Dash: case St::Teleport: return P::dash;
    case St::Victory: { Pose p = P::victory; p.aFu += br * 4; return p; }
    case St::Cast: { Pose p = P::cast; p.aFu += std::sin(time * 14) * 4; return p; }
    default: return pose_;
  }
}

void Fighter::startMove(MoveId m, Audio& audio) {
  curMove = m; state = St::Attack; stateT = 0; moveHit = false; moveConnected = false; queuedChain = false;
  from_ = pose_; trail_.clear();
  if (m == MoveId::Special) audio.play(Sfx::SpecialCharge, .8f, def->hero ? 1.f : .85f);
}

void Fighter::startCast(float duration) {
  state = St::Cast; stateT = 0; castDur = duration; vel.x = 0; from_ = pose_;
}

bool Fighter::canBlock(const Move& m, int attackerFacing) const {
  if (facing != -attackerFacing) return false;
  if (state != St::Block && state != St::Blockstun) return false;
  bool crouching = pose_.lFu > 60;
  if (m.low && !crouching) return false;
  if (m.overhead && crouching) return false;
  return true;
}

bool Fighter::receiveHit(const Move& m, float dmg, int attackerFacing, V2 at, Audio& audio, bool special) {
  if (markT > 0) dmg *= 1.6f;
  if (canBlock(m, attackerFacing)) {
    hp -= dmg * .12f;
    energy = std::min(100.f, energy + 4);
    state = St::Blockstun; stateT = 0;
    vel.x = attackerFacing * (m.heavy ? 260.f : 160.f);
    audio.play(Sfx::Block, m.heavy ? 1.f : .8f, rnd(.9f, 1.1f));
    return true;
  }
  // iron shield absorbs damage and prevents stagger until it breaks
  if (armor > 0 && state != St::KO) {
    float before = armor;
    armor -= dmg * (m.heavy ? 2.2f : 1.f) * 1.4f;
    hp -= dmg * .2f; flash = .08f;
    audio.play(Sfx::Block, 1.f, .7f);
    if (armor <= 0 && before > 0) { armor = 0; state = St::Hitstun; stateT = 0; stunTime = .8f; pose_ = P::hurt; audio.play(Sfx::Shatter, 1.f); }
    if (hp <= 0) hp = 1;
    return false;
  }
  hp -= dmg;
  energy = std::min(100.f, energy + 6);
  flash = .12f;
  if (state == St::Cast) castDur = 0;  // casting is interrupted
  if (hp <= 0) {
    hp = 0; state = St::KO; stateT = 0; from_ = pose_;
    vel = {attackerFacing * 420.f, -520.f}; grounded = false;
    return false;
  }
  if (m.knockdown || !grounded) {
    state = St::Knockdown; stateT = 0; from_ = pose_;
    vel = {attackerFacing * m.knock.x, std::min(-260.f, m.knock.y)}; grounded = false;
  } else {
    state = St::Hitstun; stateT = 0; from_ = pose_; pose_ = P::hurt; stunTime = m.hitstun;
    vel.x = attackerFacing * m.knock.x;
    if (m.knock.y < -200) { vel.y = m.knock.y; grounded = false; }
  }
  (void)at; (void)special;
  return false;
}

bool Fighter::hitTest(V2 p, float r) const {
  const float s = def->build.s * def->build.thick * 1.12f;
  struct C { V2 a, b; float r; };
  const C caps[] = {{j.hip, j.chest, 15 * s}, {j.neck, j.head, 14 * def->build.s}, {j.hip, j.knF, 10 * s},
                    {j.knF, j.ftF, 8 * s}, {j.hip, j.knB, 10 * s}, {j.knB, j.ftB, 8 * s}, {j.sh, j.elF, 8 * s}};
  for (auto& c : caps) if (distSeg(p, c.a, c.b) < c.r + r) return true;
  return false;
}

V2 Fighter::limbTip(Limb l) const {
  switch (l) {
    case Limb::HandF: return j.haF;
    case Limb::FootF: return j.ftF;
    case Limb::Weapon: return weaponLen() > 20 ? j.wB : j.haF;
    default: return j.chest + V2{facing * 22.f * def->build.s, 10.f};
  }
}

void Fighter::update(float dt, const Intent& in, Fighter& foe, Audio& audio, std::vector<HitEvent>& hits,
                     std::vector<ProjectileSpawn>& proj, float stageL, float stageR) {
  time += dt; stateT += dt;
  invuln = std::max(0.f, invuln - dt); flash = std::max(0.f, flash - dt);
  for (float* t : {&burnT, &poisonT, &slowT, &markT, &rageT, &parryWindow}) *t = std::max(0.f, *t - dt);
  shownHp += (hp - shownHp) * std::min(1.f, dt * 2.2f);
  if (std::abs(shownHp - hp) < .3f) shownHp = hp;
  const float rage = rageT > 0 ? 1.3f : 1.f;
  const float spd = def->speed * rage, aspd = def->attackSpeed * rage;
  const bool wasGrounded = grounded;

  if (hasOverride_) { pose_ = currentPose(); computeJoints(pose_); updateChains(dt); driveRig(dt); return; }

  // frozen solid: no control until the ice breaks
  if (frozenT > 0) {
    frozenT = std::max(0.f, frozenT - dt);
    vel.x *= .8f;
    if (!grounded) vel.y += 2700.f * dt;
    pos += vel * dt;
    if (pos.y >= GROUND_Y) { pos.y = GROUND_Y; grounded = true; vel.y = 0; }
    computeJoints(pose_); updateChains(dt); driveRig(0);
    return;
  }

  auto faceFoe = [&] { if (std::abs(foe.pos.x - pos.x) > 4) facing = foe.pos.x > pos.x ? 1 : -1; };
  const float sideBefore = foe.pos.x >= pos.x ? 1.f : -1.f;

  // ---------------------------------------------------------- input
  if (idleLike() && grounded) {
    faceFoe();
    if (in.attack != Intent::None) {
      MoveId m = MoveId::Jab;
      switch (in.attack) {
        case Intent::Light: m = in.crouch ? MoveId::Uppercut : MoveId::Jab; break;
        case Intent::Kick: m = in.crouch ? MoveId::Sweep : MoveId::Kick; break;
        case Intent::Heavy: m = MoveId::Heavy; break;
        case Intent::Special: m = MoveId::Special; break;
        case Intent::Charge: m = MoveId::Charge; break;
        default: break;
      }
      if (in.attack == Intent::Teleport) {
        state = St::Teleport; stateT = 0; teleportT_ = 0;
        teleportX_ = clampf(foe.pos.x - foe.facing * 150.f, stageL + 60, stageR - 60);
        audio.play(Sfx::Teleport, .9f);
      } else if (m == MoveId::Special && def->hero && energy >= 100 && rigInst) {
        energy -= 100;                       // full bar: ultimate
        startMove(MoveId::Ultimate, audio);
        audio.play(Sfx::SlowMo, 1.f, 1.2f);
      } else if (m != MoveId::Special || energy >= 50) {
        if (m == MoveId::Special) energy -= 50;
        startMove(m, audio);
        if (m == MoveId::Charge) audio.play(Sfx::Roar, 1.f, rnd(.9f, 1.05f));
      }
    } else if (in.dash && in.dashDir != 0) {
      state = St::Dash; stateT = 0; dashDir_ = in.dashDir; audio.play(Sfx::Dash, .7f, rnd(.95f, 1.1f));
    } else if (in.jump) {
      state = St::Jump; stateT = 0; vel.y = -1020.f; vel.x = in.moveX * 300.f * spd; grounded = false;
      audio.play(Sfx::Jump, .6f, rnd(.95f, 1.1f));
    } else if (in.block) {
      if (state != St::Block) { state = St::Block; stateT = 0; lastBlockPress = time; parryWindow = .16f; }
      pose_ = lerpPose(pose_, in.crouch ? P::cblock : P::block, std::min(1.f, dt * 22.f));
      vel.x *= .5f;
    } else if (in.crouch) {
      state = St::Crouch; vel.x *= .5f;
    } else if (std::abs(in.moveX) > .1f) {
      state = St::Walk;
      bool back = (in.moveX > 0 ? 1 : -1) != facing;
      float target = in.moveX * (back ? 210.f : 260.f) * spd;
      vel.x = lerp(vel.x, target, std::min(1.f, dt * 14.f * friction));
      walkPhase_ += dt * 9.f * (back ? -1.f : 1.f) * spd;
    } else {
      state = St::Idle; vel.x *= std::pow(.7f, friction * dt * 60.f);
    }
  } else if (state == St::Jump && in.attack != Intent::None && !wasGrounded) {
    if (in.attack == Intent::Light || in.attack == Intent::Heavy) startMove(MoveId::AirStrike, audio);
    else if (in.attack == Intent::Kick) startMove(MoveId::FlyKick, audio);
  }
  if (state == St::Attack && in.attack == Intent::Light && move(curMove).chain != MoveId::COUNT) queuedChain = true;

  // ---------------------------------------------------------- states
  Pose target = currentPose();
  switch (state) {
    case St::Attack: {
      const Move& m = move(curMove);
      float su = m.startup / aspd, ac = m.active / aspd, rc = m.recovery / aspd, t = stateT;
      bool airMove = curMove == MoveId::AirStrike || curMove == MoveId::FlyKick;
      if (t < su) {
        target = lerpPose(from_, m.windup, easeOut(t / su));
        if (grounded) vel.x *= .8f;
      } else if (t < su + ac) {
        if (t - dt < su) {
          bool big = def->build.s > 1.4f;
          audio.play(m.heavy ? Sfx::HeavyWhoosh : Sfx::LightWhoosh, .9f, rnd(.92f, 1.08f) * (big ? .85f : 1.f), facing * .2f);
          if (curMove == MoveId::Special) proj.push_back({j.haF + V2{facing * 30.f, 0}, float(facing), index});
        }
        target = lerpPose(m.windup, m.strike, easeOut((t - su) / (ac * .45f)));
        if (moveHit) vel.x *= .2f;   // impact: the blow stops on the body instead of sliding through
        else if (m.lunge > 0 && (grounded || curMove == MoveId::FlyKick)) vel.x = facing * m.lunge * (curMove == MoveId::Charge ? 1.f : 1 - (t - su) / ac);
        if (curMove == MoveId::FlyKick) vel.y = std::max(vel.y, 520.f);
      } else {
        float r = (t - su - ac) / rc;
        target = lerpPose(m.strike, airMove ? P::fall : P::idle, smooth(r));
        if (grounded) vel.x *= .82f;
        if (queuedChain && moveConnected && r > .05f && m.chain != MoveId::COUNT) { startMove(m.chain, audio); target = currentPose(); break; }
        if (r >= 1 || (airMove && grounded)) { state = grounded ? St::Idle : St::Jump; stateT = 0; }
      }
      break;
    }
    case St::Cast:
      vel.x *= .8f;
      target = lerpPose(from_, P::cast, smooth(stateT / .2f));
      if (stateT >= castDur) { state = St::Idle; stateT = 0; }
      break;
    case St::Hitstun:
      target = lerpPose(P::hurt, P::idle, smooth((stateT - .1f) / .3f));
      if (grounded) vel.x *= .86f;
      if (stateT > stunTime && grounded) { state = St::Idle; stateT = 0; }
      break;
    case St::Blockstun:
      target = pose_; vel.x *= .85f;
      if (stateT > .2f) { state = St::Block; stateT = 0; }
      break;
    case St::Knockdown:
      target = grounded ? P::down : lerpPose(P::hurt, P::down, smooth(stateT / .45f));
      if (grounded) vel.x *= .85f;
      if (grounded && stateT > .95f) { state = St::GetUp; stateT = 0; invuln = .6f; }
      break;
    case St::GetUp:
      target = stateT < .25f ? lerpPose(P::down, P::getup, smooth(stateT / .25f)) : lerpPose(P::getup, P::idle, smooth((stateT - .25f) / .25f));
      vel.x = 0;
      if (stateT > .5f) { state = St::Idle; stateT = 0; }
      break;
    case St::KO:
      target = grounded ? P::ko : lerpPose(P::hurt, P::ko, smooth(stateT / .6f));
      if (grounded) vel.x *= .9f;
      break;
    case St::Dash:
      vel.x = dashDir_ * 900.f * spd * (1.f - stateT / .22f * .5f);
      if (stateT > .22f) { state = St::Idle; stateT = 0; vel.x *= .3f; }
      break;
    case St::Teleport:
      teleportT_ += dt;
      alphaMul = teleportT_ < .3f ? 1 - teleportT_ / .3f : std::min(1.f, (teleportT_ - .45f) / .25f);
      if (teleportT_ >= .3f && teleportT_ - dt < .3f) { pos.x = teleportX_; facing = foe.pos.x > pos.x ? 1 : -1; }
      invuln = .1f; vel.x = 0;
      if (teleportT_ > .7f) { alphaMul = 1; state = St::Idle; stateT = 0; startMove(MoveId::Heavy, audio); }
      break;
    case St::Victory: vel.x *= .8f; break;
    default: break;
  }

  // ---------------------------------------------------------- physics
  if (!grounded) vel.y += 2700.f * dt;
  pos += vel * dt;
  if (pos.y >= GROUND_Y) {
    if (!grounded) {
      if (state == St::Knockdown || state == St::KO) {
        audio.play(Sfx::Fall, .9f, rnd(.9f, 1.05f));
        if (vel.y > 500) { vel.y = -vel.y * .25f; pos.y = GROUND_Y; } else { grounded = true; vel.y = 0; }
        if (state == St::Knockdown && grounded) stateT = std::max(stateT, .45f);
      } else {
        grounded = true; vel.y = 0;
        audio.play(Sfx::Land, .5f, rnd(.9f, 1.1f));
        if (state == St::Jump) { state = St::Idle; stateT = 0; }
        if (state == St::Hitstun) stateT = std::max(stateT, .2f);
      }
    }
    if (grounded) pos.y = GROUND_Y;
  }
  pos.x = clampf(pos.x, stageL + 30, stageR - 30);

  if (!isClone && !foe.isClone && foe.state != St::KO && state != St::KO && state != St::Teleport && foe.state != St::Teleport) {
    float minD = 26.f * (def->build.s * def->build.thick + foe.def->build.s * foe.def->build.thick) * .5f + 20;
    float dx = foe.pos.x - pos.x;
    if (std::abs(dx) < minD && std::abs(foe.pos.y - pos.y) < 120) {
      float push = (minD - std::abs(dx)) * .5f * (dx >= 0 ? 1 : -1);
      pos.x -= push; foe.pos.x += push;
      pos.x = clampf(pos.x, stageL + 30, stageR - 30); foe.pos.x = clampf(foe.pos.x, stageL + 30, stageR - 30);
    }
    // fighters on the ground never pass through each other
    float sideNow = foe.pos.x >= pos.x ? 1.f : -1.f;
    if (sideNow != sideBefore && grounded && foe.grounded && std::abs(foe.pos.y - pos.y) < 120) {
      pos.x = clampf(foe.pos.x - sideBefore * minD, stageL + 30, stageR - 30);
      vel.x = 0;
    }
  }

  // ---------------------------------------------------------- animation
  bool direct = state == St::Attack || state == St::Knockdown || state == St::KO || state == St::GetUp || state == St::Cast;
  if (direct) pose_ = target;
  else pose_ = lerpPose(pose_, target, std::min(1.f, dt * (state == St::Walk ? 14.f : 16.f)));
  computeJoints(pose_);
  updateChains(dt);
  driveRig(dt);

  // ---------------------------------------------------------- hits
  if (state == St::Attack && curMove != MoveId::Special) {
    const Move& m = move(curMove);
    float su = m.startup / aspd, ac = m.active / aspd;
    V2 tip = limbTip(m.limb);
    if (stateT >= su * .6f && stateT < su + ac + .06f && m.limb != Limb::Body) {
      V2 base = m.limb == Limb::Weapon ? lerp(j.haF, tip, .45f) : (m.limb == Limb::FootF ? j.knF : j.elF);
      trail_.push_front({base, tip}); if (trail_.size() > 10) trail_.pop_back();
    }
    // Continuous (swept) hit test: the weapon segment now and the path its tip travelled since the
    // last frame are both sampled, so fast swings cannot skip over the target between frames.
    V2 mid = m.limb == Limb::Weapon ? lerp(j.haF, tip, .45f) : (m.limb == Limb::FootF ? j.knF : j.elF);
    bool window = stateT >= su - .03f && stateT < su + ac + .04f;
    if (!window) havePrev_ = false;
    if (!moveHit && window && foe.invuln <= 0 && foe.state != St::KO) {
      bool hitIt = false; V2 at = tip;
      const float r = m.radius * def->build.s * .85f;
      V2 pTip = havePrev_ ? prevTip_ : tip, pMid = havePrev_ ? prevMid_ : mid;
      for (int k = 0; k <= 6 && !hitIt; k++) {
        float u = k / 6.f;
        V2 a = m.limb == Limb::Weapon || m.limb == Limb::Body ? lerp(j.haF, tip, .3f + .7f * u) : lerp(mid, tip, u);   // along the weapon/limb now
        V2 b = lerp(pTip, tip, u);                                                                                    // along the swept tip path
        V2 c = lerp(pMid, mid, u);
        for (V2 p : {a, b, c}) if (!hitIt && foe.hitTest(p, r)) { hitIt = true; at = p; }
      }
      if (hitIt) {
        moveHit = true; moveConnected = true;
        float dmg = m.damage * def->power * dmgMul * rage;
        // Keza's parry: a block pressed just before the hit lands deflects it completely
        bool parried = foe.def->heroPower == HeroPower::Mark && foe.state == St::Block && foe.parryWindow > 0 && foe.facing == -facing;
        if (parried) {
          state = St::Hitstun; stateT = 0; stunTime = .75f; pose_ = P::hurt; vel.x = -facing * 220.f;
          foe.energy = std::min(100.f, foe.energy + 15);
          audio.play(Sfx::Parry, 1.f);
          hits.push_back({at, 0, true, false, false, false, true, index});
        } else {
          bool blocked = foe.receiveHit(m, dmg, facing, at, audio);
          energy = std::min(100.f, energy + (blocked ? 3.f : 9.f));
          if (!blocked) {
            comboCount++; maxCombo = std::max(maxCombo, comboCount);
            bool metal = def->look.weapon == Weapon::Sword || def->look.weapon == Weapon::Glaive || def->look.weapon == Weapon::Daggers;
            audio.play(m.heavy || m.knockdown ? Sfx::HitHeavy : (metal ? Sfx::Slash : Sfx::HitLight), 1.f,
                       rnd(.9f, 1.1f) * (foe.def->build.s > 1.4f ? .85f : 1.f), facing * .25f);
          } else if (grounded) vel.x = -facing * 120.f;
          hits.push_back({at, dmg, blocked, m.heavy || m.knockdown, foe.hp <= 0, false, false, index});
        }
      }
    }
    prevTip_ = tip; prevMid_ = mid; havePrev_ = true;
  } else { if (!trail_.empty()) trail_.pop_back(); havePrev_ = false; }
  if (state == St::Attack && stateT > (move(curMove).startup + move(curMove).active) / aspd + .08f && !trail_.empty()) trail_.pop_back();

  bool wantGhost = state == St::Dash || state == St::Teleport ||
                   (state == St::Attack && (curMove == MoveId::Heavy || curMove == MoveId::FlyKick || curMove == MoveId::Charge));
  ghostTimer_ -= dt;
  if (wantGhost && ghostTimer_ <= 0) { ghosts_.push_front(j); ghostTimer_ = .035f; }
  if (!wantGhost && !ghosts_.empty() && ghostTimer_ <= 0) { ghosts_.pop_back(); ghostTimer_ = .03f; }
  while (ghosts_.size() > 5) ghosts_.pop_back();
}

// Verlet chains for capes and long hair.
void Fighter::updateChains(float dt) {
  const Look& L = def->look; const float s = def->build.s;
  bool hasCape = L.cape.a > 0, hasHair = L.hair == Hair::Long || L.hair == Hair::Locs;
  if (!hasCape && !hasHair) return;
  V2 capeAnchor = j.sh - V2{facing * 6.f * s, -2.f * s};
  V2 hairAnchor = j.head + V2{-facing * def->build.headR * s * .7f, -2.f * s};
  if (!chainsInit_) {
    for (size_t i = 0; i < cape_.size(); i++) cape_[i] = capePrev_[i] = capeAnchor + V2{-facing * 3.f * i, 12.f * i};
    for (size_t i = 0; i < hair_.size(); i++) hair_[i] = hairPrev_[i] = hairAnchor + V2{-facing * 2.f * i, 7.f * i};
    chainsInit_ = true;
  }
  dt = std::min(dt, 1.f / 30.f);
  auto sim = [&](auto& pts, auto& prev, V2 anchor, float seg, V2 force, float damp) {
    for (size_t i = 1; i < pts.size(); i++) {
      V2 cur = pts[i];
      pts[i] += (pts[i] - prev[i]) * damp + force * dt * dt;
      prev[i] = cur;
    }
    pts[0] = anchor;
    for (int it = 0; it < 4; it++)
      for (size_t i = 1; i < pts.size(); i++) {
        V2 d = pts[i] - pts[i - 1]; float l = len(d);
        if (l > 1e-4f) pts[i] = pts[i - 1] + d / l * seg;
      }
    for (auto& p : pts) p.y = std::min(p.y, GROUND_Y - 1.f);
  };
  float wind = std::sin(time * 1.7f) * 90.f;
  if (hasCape) sim(cape_, capePrev_, capeAnchor, 11.f * s * L.capeLen, V2{-facing * 120.f - vel.x * .6f + wind, 1400.f}, .94f);
  if (hasHair) sim(hair_, hairPrev_, hairAnchor, 7.f * s * L.hairLen, V2{-facing * 80.f - vel.x * .5f + wind, 1500.f}, .92f);
}

// ---------------------------------------------------------------- rig animation
// Chooses the animation clip for the current fight state, drives attacks by the move's exact
// timing, solves the rig, and publishes its joints for hit detection and effects.
void Fighter::driveRig(float dt) {
  if (!rigInst) return;
  bool changed = state != lastState_ || (state == St::Attack && curMove != lastMove_);
  if (!grounded) wasAirborne_ = true;
  if (grounded && wasAirborne_ && (state == St::Idle || state == St::Walk)) { landT_ = .32f; wasAirborne_ = false; changed = true; }
  if (grounded && state != St::Jump && state != St::Attack) wasAirborne_ = false;
  landT_ = std::max(0.f, landT_ - dt);
  std::string clip = "idle";
  float u = -1;   // >= 0: drive the clip by normalised time
  if (hasOverride_) clip = overrideClip_.empty() ? "stand" : overrideClip_;
  else switch (state) {
    case St::Idle: clip = landT_ > 0 ? "land" : "idle"; break;
    case St::Walk: clip = landT_ > 0 ? "land" : "walk"; break;
    case St::Crouch: clip = "crouch"; break;
    case St::Block: case St::Blockstun: clip = pose_.lFu > 60 ? "crouchblock" : "block"; break;
    case St::Jump: clip = "jump"; u = vel.y < 0 ? .15f + .4f * (1 - clampf(-vel.y / 1020.f, 0, 1)) : .55f + .45f * clampf(vel.y / 900.f, 0, 1); break;
    case St::Dash: case St::Teleport: clip = dashDir_ == facing ? "run" : "dodge"; break;
    case St::Hitstun: clip = "hit"; break;
    case St::Knockdown: clip = "knockback"; u = grounded ? .7f + .3f * clampf(stateT, 0, 1) : clampf(stateT / .6f, 0, .7f); break;
    case St::GetUp: clip = "getup"; u = clampf(stateT / .5f, 0, 1); break;
    case St::KO: clip = "defeat"; u = clampf(stateT / 1.2f, 0, 1); break;
    case St::Victory: clip = "victory"; break;
    case St::Cast: clip = "cast"; break;
    case St::Attack: {
      static const char* names[] = {"light", "light2", "heavy", "kick", "sweep", "rising", "heavy", "air", "flykick", "special", "run", "ultimate"};
      clip = names[size_t(curMove)];
      const Move& m = move(curMove);
      float aspd = def->attackSpeed * (rageT > 0 ? 1.3f : 1.f);
      float su = m.startup / aspd, ac = m.active / aspd, rc = m.recovery / aspd, t = stateT;
      if (curMove == MoveId::Ultimate) u = clampf(t / (su + ac + rc), 0, 1);
      else if (t < su) u = .35f * t / su;
      else if (t < su + ac) u = .35f + .27f * (t - su) / ac;
      else u = .62f + .38f * clampf((t - su - ac) / rc, 0, 1);
      break;
    }
    default: break;
  }
  if (changed || anim.current() != clip) anim.play(clip, state == St::Attack ? .06f : .12f, changed);
  if (u >= 0) anim.setTime(u);
  anim.update(dt);
  rig::RigPose rp = anim.pose(*rigInst->model());
  lastState_ = state; lastMove_ = curMove;
  bool lying = state == St::Knockdown || state == St::KO || state == St::GetUp || (hasOverride_ && overrideClip_ == "defeat");
  rigInst->update(dt, rp, pos, def->build.s / 1.32f, facing, grounded || lying);
  // publish rig joints for hit detection, trails and effects
  using rig::Bone;
  j.hip = rigInst->joint(rig::Spine);
  j.chest = rigInst->joint(rig::Neck);
  j.neck = rigInst->joint(rig::Head);
  j.head = lerp(rigInst->joint(rig::Head), rigInst->jointEnd(rig::Head), .5f);
  j.sh = rigInst->joint(rig::ArmF);
  j.elF = rigInst->joint(rig::ForeF); j.haF = rigInst->jointEnd(rig::HandF);
  j.elB = rigInst->joint(rig::ForeB); j.haB = rigInst->jointEnd(rig::HandB);
  j.knF = rigInst->joint(rig::ShinF); j.ftF = rigInst->jointEnd(rig::FootF);
  j.knB = rigInst->joint(rig::ShinB); j.ftB = rigInst->jointEnd(rig::FootB);
  j.wA = rigInst->weaponBase(); j.wB = rigInst->weaponTip();
}

// ---------------------------------------------------------------- rendering
void Fighter::drawShadow(sf::RenderTarget& rt) const {
  float h = clampf((GROUND_Y - pos.y) / 300.f, 0, 1);
  float w = 60.f * def->build.s * def->build.thick * (1 - h * .5f);
  sf::CircleShape sh(1.f, 30); sh.setScale({w, 9.f * (1 - h * .5f)}); sh.setOrigin({1, 1});
  sh.setPosition({(j.hip.x + pos.x) * .5f, GROUND_Y + 4}); sh.setFillColor(sf::Color(0, 0, 0, std::uint8_t(120 * alphaMul)));
  rt.draw(sh);
}

void Fighter::buildTorso(Mesh& m, const Joints& J) const {
  const Look& L = def->look; const Build& b = def->build;
  const float s = b.s, t = b.s * b.thick, f = float(facing);
  V2 up = norm(J.chest - J.hip), fw = forwardOf(up, facing);
  float cw = (L.female ? 13.5f : 15.f) * t, ww = (L.female ? 9.5f : 12.f) * t, hw = (L.female ? 13.5f : 12.5f) * t;
  V2 waist = lerp(J.hip, J.chest, .42f), chestP = lerp(J.hip, J.chest, .82f);
  std::vector<V2> torso = {J.hip + fw * hw, waist + fw * ww, chestP + fw * cw, J.chest + up * 4.f * s + fw * cw * .6f,
                           J.chest + up * 5.f * s - fw * cw * .7f, chestP - fw * cw * 1.02f, waist - fw * ww, J.hip - fw * hw};
  if (L.outfit == Outfit::Armor) {
    m.poly(torso, L.coat);
    std::vector<V2> plate = {waist + fw * ww * .95f, chestP + fw * cw * .98f, J.chest + up * 3.f * s + fw * cw * .5f,
                             J.chest + up * 3.f * s - fw * cw * .4f, chestP - fw * cw * .6f, waist - fw * ww * .5f};
    m.poly(plate, L.metal);
    m.line(chestP + fw * cw * .9f, waist + fw * ww * .9f, 2.f * s, shade(L.metal, 1.5f));
    m.line(lerp(waist, chestP, .5f) - fw * ww * .5f, lerp(waist, chestP, .5f) + fw * ww * .95f, 1.6f * s, L.trim);
    if (!L.female) m.line(J.chest + up * 2.f * s - fw * cw * .3f, J.chest + up * 2.f * s + fw * cw * .5f, 1.4f * s, L.trim);
  } else {
    m.poly(torso, L.coat);
    std::vector<V2> vest = {J.hip + fw * hw * .95f, J.hip + fw * hw * .15f, chestP + fw * cw * .15f, chestP + fw * cw * .97f};
    m.poly(vest, L.coat2);
    m.line(J.hip + fw * hw * .15f, chestP + fw * cw * .15f, 1.6f * s, L.trim);
    m.line(J.hip + fw * hw * .95f, chestP + fw * cw * .97f, 1.2f * s, shade(L.trim, .8f));
    if (L.outfit == Outfit::Leathers) {
      m.line(J.chest + fw * cw * .6f, waist - fw * ww * .8f, 3.f * s, shade(L.coat, .6f));
      m.circle(lerp(J.chest + fw * cw * .6f, waist - fw * ww * .8f, .5f), 2.6f * s, L.trim, 8);
    }
    if (L.outfit == Outfit::Coat)
      m.tri(J.chest + up * 3.f * s + fw * cw * .55f, chestP + fw * cw * .2f, chestP + fw * cw * .95f, shade(L.coat, 1.25f));
  }
  V2 beltA = lerp(J.hip, waist, .55f);
  m.quad(beltA - fw * hw * 1.02f - up * 2.5f * s, beltA + fw * hw * 1.02f - up * 2.5f * s, beltA + fw * hw * 1.02f + up * 2.5f * s,
         beltA - fw * hw * 1.02f + up * 2.5f * s, shade(L.boots, 1.2f));
  m.quad(beltA + fw * hw * .55f - up * 3.f * s, beltA + fw * hw * .9f - up * 3.f * s, beltA + fw * hw * .9f + up * 3.f * s,
         beltA + fw * hw * .55f + up * 3.f * s, L.trim);
  if (L.pauldrons) {
    for (int k = 0; k < 2; k++) {
      V2 c = J.sh + up * (2.f - k * 5.f) * s - fw * 2.f * s;
      m.ellipse(c, fw * 13.f * t, up * (8.f - k) * t, k ? shade(L.metal, .85f) : L.metal, 16);
    }
    m.line(J.sh + up * 2.f * s - fw * 13.f * t, J.sh + up * 2.f * s + fw * 11.f * t, 1.5f * s, L.trim);
  }
  if (L.fur) {
    for (int k = 0; k < 9; k++) {
      float a = -PI * .1f + k * PI * 1.2f / 8.f;
      V2 c = J.chest + up * 3.f * s + (fw * std::cos(a) + up * std::sin(a) * .5f) * 13.f * t - fw * 4.f * s;
      m.circle(c, (5.f + (k % 3)) * t, mix(sf::Color(90, 70, 50), sf::Color(140, 120, 100), (k % 3) / 2.f), 8);
    }
  }
  if (L.beads) {
    for (int k = 0; k < 7; k++) {
      float a = PI * .15f + k * PI * .7f / 6.f;
      V2 c = J.chest + fw * std::cos(a) * 9.f * t - up * (std::sin(a) * 10.f * t - 2.f * s);
      m.circle(c, 2.6f * s, k % 2 ? L.trim : sf::Color(120, 70, 30), 8);
    }
  }
  (void)f;
}

void Fighter::buildHead(Mesh& m, const Joints& J) const {
  const Look& L = def->look; const Build& b = def->build;
  const float s = b.s, R = b.headR * s;
  V2 up = dUp(J.headAng, facing), fw = forwardOf(up, facing);
  V2 c = J.head;
  m.limb(J.chest, J.neck + up * 2.f * s, 5.5f * s, 5.f * s, L.skin);
  bool hood = L.head == Head::Hood || L.head == Head::Mask || L.head == Head::Beak;
  if (hood) m.ellipse(c - fw * 2.f * s + up * 1.f * s, fw * R * 1.35f, up * R * 1.35f, shade(L.coat, .9f), 18);
  if (L.hair == Hair::Afro) {
    for (int k = 0; k < 8; k++) {
      float a = PI * (.05f + k * .14f);
      V2 p = c + up * std::sin(a) * R * .55f - fw * std::cos(a) * R * .5f + up * 2.f * s;
      m.circle(p, R * (.62f + .05f * (k % 3)), shade(L.hairCol, .9f + .08f * (k % 3)), 10);
    }
  }
  // skull + face
  m.ellipse(c, fw * R * .98f, up * R * 1.08f, L.skin, 22);
  V2 jaw = c + fw * R * .55f - up * R * .7f;
  m.tri(c + fw * R * .2f - up * R * .2f, jaw + fw * 1.f * s, c - fw * R * .3f - up * R * .85f, L.skin);
  m.tri(c + fw * R * .85f + up * R * .05f, c + fw * R * 1.18f - up * R * .2f, c + fw * R * .8f - up * R * .35f, shade(L.skin, 1.05f));
  m.ellipse(c - fw * R * .15f, fw * R * .16f, up * R * .25f, shade(L.skin, .8f), 8);
  bool faceHidden = L.head == Head::Mask || L.head == Head::Helmet || L.head == Head::Beak;
  V2 eye = c + fw * R * .52f + up * R * .12f;
  if (!faceHidden) {
    // cheekbone light and jaw shadow give the face some structure
    m.ellipse(c + fw * R * .55f - up * R * .25f, fw * R * .25f, up * R * .18f, shade(L.skin, 1.18f), 10, false);
    m.ellipse(c + fw * R * .1f - up * R * .7f, fw * R * .45f, up * R * .16f, shade(L.skin, .78f), 10, false);
    // eye: white, iris, pupil, highlight, upper lid
    m.ellipse(eye, fw * R * .24f, up * R * .13f, sf::Color(240, 234, 226), 10, false);
    m.circle(eye + fw * R * .08f, R * .1f, L.glow.a ? L.glow : sf::Color(70, 40, 22), 8, false);
    m.circle(eye + fw * R * .1f, R * .05f, sf::Color(10, 6, 4), 6, false);
    m.circle(eye + fw * R * .12f + up * R * .05f, R * .025f, sf::Color(255, 255, 255), 4, false);
    m.line(eye + up * R * .12f - fw * R * .24f, eye + up * R * .1f + fw * R * .24f, 1.3f * s, sf::Color(20, 12, 10));
    if (L.female) m.line(eye + up * R * .12f + fw * R * .22f, eye + up * R * .2f + fw * R * .32f, .9f * s, sf::Color(20, 12, 10));  // lashes
    // brow (villains frown)
    m.line(eye + up * R * .3f - fw * R * .26f, eye + up * R * (def->hero ? .3f : .2f) + fw * R * .28f, (L.female ? 1.3f : 2.f) * s, shade(L.hairCol, .7f));
    // nose bridge + nostril
    m.line(c + fw * R * .78f + up * R * .15f, c + fw * R * 1.1f - up * R * .2f, 1.4f * s, shade(L.skin, .7f));
    m.circle(c + fw * R * .92f - up * R * .27f, R * .05f, shade(L.skin, .5f), 5, false);
    // lips
    sf::Color lip = L.female ? mix(shade(L.skin, .8f), sf::Color(160, 50, 60), .55f) : shade(L.skin, .62f);
    m.ellipse(c + fw * R * .78f - up * R * .5f, fw * R * .16f, up * R * .06f, lip, 8, false);
    m.line(c + fw * R * .64f - up * R * .52f, c + fw * R * .92f - up * R * .5f, .9f * s, shade(L.skin, .4f));
  }
  if (L.earrings) m.circle(c - fw * R * .15f - up * R * .4f, 2.2f * s, L.trim, 8);
  // hair cap: a crescent following the skull from the brow, over the top, to the nape
  auto cap = [&](float thick, float from, float to, sf::Color col) {
    const int N = 10;
    std::vector<V2> outer, inner;
    for (int i = 0; i <= N; i++) {
      float a = (from + (to - from) * i / float(N)) * DEG;
      outer.push_back(c + fw * std::cos(a) * R * (1.f + thick) + up * std::sin(a) * R * (1.1f + thick));
      inner.push_back(c + fw * std::cos(a) * R * .8f + up * std::sin(a) * R * .9f);
    }
    for (int i = 0; i < N; i++) m.quad(outer[i], outer[i + 1], inner[i + 1], inner[i], col);
  };
  switch (L.hair) {
    case Hair::Short: cap(.12f, 40, 200, L.hairCol); break;
    case Hair::Afro: cap(.18f, 30, 210, shade(L.hairCol, 1.1f)); break;
    case Hair::Slick: cap(.08f, 50, 210, L.hairCol); break;
    case Hair::Wild:
      cap(.15f, 35, 215, L.hairCol);
      for (int k = 0; k < 6; k++) {
        float a = (60 + k * 28) * DEG;
        V2 dir = fw * std::cos(a) + up * std::sin(a);
        V2 base = c + fw * std::cos(a) * R * 1.05f + up * std::sin(a) * R * 1.1f;
        m.tri(base - fw * 3.f * s, base + fw * 3.f * s, base + dir * R * .55f - fw * 4.f * s, L.hairCol);
      }
      break;
    case Hair::Long: case Hair::Locs: cap(.1f, 45, 230, L.hairCol); break;
    case Hair::Bald: m.ellipse(c + up * R * .55f - fw * R * .1f, fw * R * .35f, up * R * .15f, shade(L.skin, 1.35f), 8, false); break;
    default: break;
  }
  if (L.beard) {
    float lb = L.longBeard ? 2.2f : 1.05f;
    m.poly({c + fw * R * .05f - up * R * .1f, c + fw * R * .75f - up * R * .62f, c + fw * R * .5f - up * R * lb,
            c - fw * R * .2f - up * R * (lb * .75f)}, L.longBeard ? L.hairCol : shade(L.hairCol, 1.1f));
  }
  switch (L.head) {
    case Head::Hood: case Head::Mask: case Head::Beak: {
      std::vector<V2> hd;
      for (int i = 0; i <= 12; i++) { float a = (35 + i * 18.f) * DEG; hd.push_back(c - fw * 1.f * s + fw * std::cos(a) * R * 1.32f + up * std::sin(a) * R * 1.4f); }
      hd.push_back(J.neck - fw * R * .9f);
      m.poly(hd, L.coat);
      if (L.head == Head::Hood) m.ellipse(c + fw * R * .45f, fw * R * .55f, up * R * .8f, sf::Color(10, 8, 10, 190), 12, false);
      if (L.head == Head::Mask) {
        m.poly({c + fw * R * .1f + up * R * .9f, c + fw * R * 1.05f + up * R * .5f, c + fw * R * 1.0f - up * R * .7f, c + fw * R * .3f - up * R * 1.05f}, L.metal);
        m.line(c + fw * R * .4f + up * R * .15f, c + fw * R * 1.0f + up * R * .12f, 2.2f * s, sf::Color(10, 8, 8));
        m.line(c + fw * R * .6f + up * R * .9f, c + fw * R * .6f - up * R * .9f, 1.2f * s, L.trim);
      }
      if (L.head == Head::Beak) {
        const int N = 8;
        std::vector<V2> top, bot;
        for (int i = 0; i <= N; i++) {
          float tt = i / float(N);
          top.push_back(c + fw * (R * .7f + tt * R * 2.3f) - up * (R * .1f + tt * tt * R * 1.1f) + up * (1 - tt) * R * .35f);
          bot.push_back(c + fw * (R * .7f + tt * R * 2.2f) - up * (R * .4f + tt * tt * R * 1.15f) - up * (1 - tt) * R * .3f);
        }
        for (int i = 0; i < N; i++) m.quad(top[i], top[i + 1], bot[i + 1], bot[i], L.metal);
        m.circle(c + fw * R * .55f + up * R * .2f, R * .22f, sf::Color(30, 30, 34), 10);
        m.circle(c + fw * R * .6f + up * R * .25f, R * .08f, sf::Color(200, 210, 220), 6, false);
      }
      break;
    }
    case Head::Crown: case Head::Tiara: case Head::Circlet: {
      V2 band = c + up * R * (L.head == Head::Circlet ? .45f : .75f);
      float bw = L.head == Head::Crown ? 2.6f : 1.6f;
      m.quad(band - fw * R * 1.f - up * bw * s, band + fw * R * .95f - up * bw * s, band + fw * R * .95f + up * bw * s, band - fw * R * 1.f + up * bw * s, L.trim);
      int spikes = L.head == Head::Crown ? 5 : (L.head == Head::Tiara ? 3 : 0);
      for (int k = 0; k < spikes; k++) {
        float x = -.8f + 1.6f * k / std::max(1, spikes - 1);
        float h = (L.head == Head::Crown ? 9.f : 6.f) * s * (k == spikes / 2 ? 1.4f : 1.f);
        V2 bs = band + fw * x * R + up * bw * s;
        m.tri(bs - fw * 3.f * s, bs + fw * 3.f * s, bs + up * h, L.trim);
      }
      m.circle(band + fw * R * .2f, 2.2f * s, L.glow.a ? L.glow : sf::Color(200, 30, 40), 8);
      break;
    }
    case Head::Horns:
      for (int k = -1; k <= 1; k += 2) {
        V2 base = c + up * R * .7f + fw * float(k) * R * .3f;
        m.limb(base, base + up * R * 1.3f - fw * R * .8f, 4.f * s, 1.f, sf::Color(40, 30, 30));
      }
      break;
    case Head::Helmet: {
      m.ellipse(c, fw * R * 1.08f, up * R * 1.16f, L.metal, 20);
      for (int k = 0; k < 7; k++) {
        float a = (25 + k * 22.f) * DEG;
        V2 dir = norm(fw * std::cos(a) + up * std::sin(a)), side{-dir.y, dir.x};
        V2 base = c + fw * std::cos(a) * R * 1.f + up * std::sin(a) * R * 1.05f;
        m.tri(base - side * 3.5f * s, base + side * 3.5f * s, base + dir * R * (k == 3 ? 1.3f : .85f), L.trim);
      }
      m.line(c + fw * R * .3f + up * R * .1f, c + fw * R * 1.05f + up * R * .1f, 2.4f * s, sf::Color(8, 6, 4));
      break;
    }
    default: break;
  }
}

void Fighter::buildWeapon(Mesh& m, const Joints& J, bool back) const {
  const Look& L = def->look; const float s = def->build.s;
  V2 a = back ? J.wA2 : J.wA, b = back ? J.wB2 : J.wB, h = back ? J.haB : J.haF;
  V2 d = len(b - h) > 1 ? norm(b - h) : norm(b - a + V2{0.001f, 0});
  V2 n{-d.y, d.x};
  sf::Color steel = L.weapon == Weapon::Claws ? L.metal : sf::Color(200, 205, 215), wood(90, 60, 38);
  switch (L.weapon) {
    case Weapon::Sword:
      m.limb(a, h, 2.2f * s, 2.2f * s, sf::Color(50, 30, 20));
      m.circle(a, 3.f * s, L.trim, 8);
      m.line(h + d * 3.f * s - n * 8.f * s, h + d * 3.f * s + n * 8.f * s, 3.f * s, L.trim);
      m.quadC(h + d * 4.f * s + n * 3.5f * s, b, b, h + d * 4.f * s - n * 3.5f * s, shade(steel, 1.25f), sf::Color::White, shade(steel, .8f), shade(steel, .7f));
      m.line(h + d * 6.f * s, lerp(h, b, .8f), .8f * s, shade(steel, .6f));
      break;
    case Weapon::Spear: case Weapon::Staff: case Weapon::Glaive: case Weapon::Cane:
      m.limb(a, b, 2.6f * s, 2.3f * s, L.weapon == Weapon::Cane ? sf::Color(30, 26, 26) : wood);
      if (L.weapon == Weapon::Spear) {
        m.poly({b - d * 2.f * s + n * 5.f * s, b + d * 22.f * s, b - d * 2.f * s - n * 5.f * s, b - d * 6.f * s}, steel);
        m.line(b - d * 4.f * s - n * 3.f * s, b - d * 4.f * s + n * 3.f * s, 2.5f * s, L.trim);
      } else if (L.weapon == Weapon::Staff) {
        m.circle(b, 7.f * s, L.trim, 12);
        m.circle(b, 4.5f * s, L.glow.a ? L.glow : sf::Color(255, 220, 140), 10, false);
      } else if (L.weapon == Weapon::Glaive) {
        m.poly({b - d * 4.f * s, b + n * 11.f * s + d * 8.f * s, b + d * 40.f * s + n * 3.f * s, b - n * 3.f * s}, steel);
        m.line(b - d * 4.f * s - n * 4.f * s, b - d * 4.f * s + n * 6.f * s, 3.f * s, L.trim);
      } else m.circle(a, 3.5f * s, sf::Color(190, 190, 200), 8);
      break;
    case Weapon::Axe: case Weapon::Mace:
      m.limb(a, b, 2.8f * s, 2.8f * s, wood);
      if (L.weapon == Weapon::Axe) {
        std::vector<V2> head;
        for (int i = 0; i <= 8; i++) { float t = -.9f + 1.8f * i / 8.f; head.push_back(b - d * 6.f * s + (d * std::sin(t) * 18.f + n * (8.f + std::cos(t) * 14.f)) * s); }
        head.push_back(b - d * 6.f * s); head.push_back(b + d * 6.f * s);
        m.poly(head, steel);
      } else {
        m.circle(b, 9.f * s, L.metal, 14);
        for (int k = 0; k < 8; k++) {
          float t = k * PI / 4; V2 dir{std::cos(t), std::sin(t)}, side{-dir.y, dir.x};
          m.tri(b + side * 3.f * s, b - side * 3.f * s, b + dir * 15.f * s, shade(L.metal, 1.3f));
        }
      }
      break;
    case Weapon::Daggers:
      m.line(h - d * 4.f * s, h + d * 3.f * s, 3.f * s, sf::Color(40, 30, 30));
      m.quadC(h + d * 3.f * s + n * 2.5f * s, b, b, h + d * 3.f * s - n * 2.5f * s, shade(steel, 1.2f), sf::Color::White, shade(steel, .8f), shade(steel, .7f));
      break;
    case Weapon::Claws:
      for (int k = -1; k <= 1; k++)
        m.quadC(h + n * (k * 3.f + 1.2f) * s, b + n * float(k) * 5.f * s, b + n * float(k) * 5.f * s, h + n * (k * 3.f - 1.2f) * s,
                shade(steel, 1.2f), sf::Color(230, 250, 255), shade(steel, .9f), shade(steel, .7f));
      break;
    case Weapon::Fan:
      for (int k = 0; k < 9; k++) {
        float t0 = -1.1f + 2.2f * k / 9.f, t1 = -1.1f + 2.2f * (k + 1) / 9.f;
        auto Pt = [&](float t) { return h + (d * std::cos(t) + n * std::sin(t)) * 36.f * s; };
        m.tri(h, Pt(t0), Pt(t1), k % 2 ? sf::Color(240, 236, 244) : sf::Color(60, 30, 50));
      }
      m.line(h, h + d * 36.f * s, 1.f * s, L.trim);
      break;
    case Weapon::Orb:
      m.circle(b, 6.f * s, L.glow.a ? L.glow : sf::Color(200, 160, 255), 14, false);
      m.circle(b - V2{1.5f, 1.5f} * s, 2.f * s, sf::Color(255, 255, 255, 220), 8, false);
      break;
    default: break;
  }
}

void Fighter::buildMesh(Mesh& m, const Joints& J) const {
  const Look& L = def->look; const Build& b = def->build;
  const float s = b.s, t = b.s * b.thick;
  const bool armorArms = L.outfit == Outfit::Armor;
  if (L.cape.a > 0 && chainsInit_) {
    std::vector<V2> pts(cape_.begin(), cape_.end());
    m.ribbon(pts, 9.f * t, 17.f * t * L.capeLen, L.capeIn, L.cape);
  }
  if (chainsInit_ && (L.hair == Hair::Long || L.hair == Hair::Locs)) {
    std::vector<V2> pts(hair_.begin(), hair_.end());
    if (L.hair == Hair::Long) m.ribbon(pts, b.headR * s * .75f, 3.f * s, L.hairCol, shade(L.hairCol, .8f));
    else
      for (int k = -2; k <= 2; k++) {
        std::vector<V2> q = pts;
        for (size_t i = 0; i < q.size(); i++) q[i] += V2{-facing * k * 2.5f * s * (1 + i * .15f), k * 1.5f * s};
        m.ribbon(q, 2.4f * s, 1.6f * s, L.hairCol, shade(L.hairCol, .85f));
        if (L.beads) m.circle(q[q.size() / 2], 1.8f * s, L.trim, 6, false);
      }
  }
  auto leg = [&](V2 hip, V2 kn, V2 ft, float dk) {
    const float fm = L.female ? .92f : 1.f;
    m.limb3(hip, kn, 10.5f * t * fm, 11.2f * t * fm, 8.4f * t, shade(L.pants, dk));                 // thigh
    V2 mid = lerp(kn, ft, .45f);
    m.limb3(kn, mid, 8.4f * t, 8.9f * t, 7.6f * t, shade(L.pants, dk), .3f);                        // calf
    m.limb(mid, ft, 8.3f * t, 6.2f * t, shade(L.boots, dk));                                        // boot shaft
    m.line(mid + V2{-6.5f * t, 0}, mid + V2{6.5f * t, 0}, 1.6f * s, shade(L.trim, dk * .8f));
    m.line(lerp(hip, kn, .55f) + V2{-2.f * t, -3.f * s}, lerp(hip, kn, .7f) + V2{3.f * t, 2.f * s}, 1.f * s, shade(L.pants, dk * .7f));  // cloth crease
    V2 toe = ft + V2{facing * 12.f * s, 1.f};
    m.poly({ft + V2{-facing * 6.f * s, -6.f * s}, ft + V2{facing * 5.f * s, -7.f * s}, toe + V2{0, -2.5f * s}, toe + V2{facing * 1.5f * s, 1.f * s},
            ft + V2{-facing * 6.f * s, 3.f * s}}, shade(L.boots, dk));
    m.line(ft + V2{-facing * 6.f * s, 2.5f * s}, toe + V2{0, 1.f * s}, 1.4f * s, shade(L.boots, dk * .5f));  // sole
  };
  auto arm = [&](V2 sh, V2 el, V2 ha, float dk) {
    sf::Color sleeve = armorArms ? L.metal : L.coat;
    const float fm = L.female ? .88f : 1.f;
    m.limb3(sh, el, 8.4f * t * fm, 8.9f * t * fm, 6.6f * t, shade(sleeve, dk), .35f);              // upper arm
    m.limb3(el, ha, 6.6f * t, 7.0f * t * fm, 5.2f * t, shade(sleeve, dk), .3f);                     // forearm
    V2 dd = norm(ha - el), nn{-dd.y, dd.x};
    V2 cuff = lerp(el, ha, .82f);
    m.line(cuff - nn * 6.5f * t, cuff + nn * 6.5f * t, 2.2f * s, shade(L.trim, dk));
    // hand: palm + fingers + thumb, aligned with the forearm
    float hr = 5.f * t * fm;
    m.ellipse(ha + dd * hr * .5f, dd * hr * 1.15f, nn * hr * .85f, shade(L.skin, dk), 12);
    m.circle(ha + dd * hr * .2f + nn * hr * .75f * float(facing), hr * .42f, shade(L.skin, dk * .95f), 8);
    m.line(ha + dd * hr * 1.2f - nn * hr * .5f, ha + dd * hr * 1.2f + nn * hr * .5f, .9f * s, shade(L.skin, dk * .6f));  // knuckles
  };
  bool longSkirt = L.outfit == Outfit::Robe || L.outfit == Outfit::Dress;
  leg(J.hip, J.knB, J.ftB, .72f);
  if (L.weapon == Weapon::Daggers || L.weapon == Weapon::Claws) buildWeapon(m, J, true);
  arm(J.sh, J.elB, J.haB, .7f);
  if (L.outfit == Outfit::Coat || L.outfit == Outfit::Fur) {
    V2 hemF = lerp(J.knF, J.ftF, .2f), hemB = lerp(J.knB, J.ftB, .3f);
    m.poly({J.hip + V2{-facing * 12.f * t, -6.f * s}, J.hip + V2{facing * 10.f * t, -6.f * s}, hemF + V2{facing * 6.f * s, 0},
            hemB - V2{facing * 10.f * s, 0}}, shade(L.coat, .85f));
  }
  leg(J.hip, J.knF, J.ftF, 1.f);
  if (longSkirt) {
    V2 hemF = lerp(J.knF, J.ftF, .85f) + V2{facing * 10.f * s, 0}, hemB = lerp(J.knB, J.ftB, .85f) - V2{facing * 12.f * s, 0};
    float flare = L.outfit == Outfit::Dress ? 8.f : 4.f;
    V2 hemMid = lerp(hemF, hemB, .5f) + V2{0, 4.f * s};
    m.polyGrad({J.hip + V2{-facing * 13.f * t, -8.f * s}, J.hip + V2{facing * 13.f * t, -8.f * s}, hemF + V2{facing * flare * s, 0},
                hemMid, hemB - V2{facing * flare * s, 0}},
               L.coat2, shade(L.coat, .8f), J.hip.y, std::max(hemF.y, hemB.y));
    m.line(hemF + V2{facing * flare * s, 0}, hemMid, 1.6f * s, L.trim);
  }
  buildTorso(m, J);
  buildHead(m, J);
  buildWeapon(m, J, false);
  arm(J.sh, J.elF, J.haF, 1.f);
  if (L.pauldrons) m.ellipse(J.sh - V2{0, 2.f * s}, V2{11.f * t, 0}, V2{0, 7.f * t}, L.metal, 14);
}

void Fighter::draw(sf::RenderTarget& rt, const sf::Texture& glow, float t, sf::Color tint) const {
  const float s = def->build.s;
  sf::Color rim = def->rim;
  auto ts = glow.getSize();
  auto glowAt = [&](V2 p, V2 sc, sf::Color c) {
    sf::Sprite g(glow); g.setOrigin({ts.x / 2.f, ts.y / 2.f}); g.setScale(sc * (128.f / ts.x)); g.setPosition(p);
    g.setColor(c); rt.draw(g, sf::BlendAdd);
  };
  float rageGlow = rageT > 0 ? .5f : 0.f;
  glowAt(j.chest + V2{0, 10}, V2{3.f, 4.f} * s * (1 + rageGlow * .4f),
         alpha(rageGlow > 0 ? sf::Color(255, 40, 30) : rim, (.08f + rageGlow * .3f + .03f * std::sin(t * 3)) * alphaMul));
  float gi = 0;
  for (const Joints& g : ghosts_) {
    if (rigInst) break;
    gi += 1;
    Mesh gm; gm.tint = tint; buildMesh(gm, g);
    gm.drawFlat(rt, alpha(slowT > 0 ? sf::Color(90, 140, 230) : rim, .22f / (gi * gi) * alphaMul), {0, 0});
  }
  if (trail_.size() >= 2) {
    sf::VertexArray va(sf::PrimitiveType::TriangleStrip);
    for (size_t i = 0; i < trail_.size(); i++) {
      float a = (1 - float(i) / trail_.size());
      va.append(sf::Vertex{trail_[i].first, alpha(rim, 0)});
      va.append(sf::Vertex{trail_[i].second, alpha(mix(sf::Color::White, rim, .5f), a * .6f)});
    }
    rt.draw(va, sf::BlendAdd);
  }
  if (rigInst) {
    sf::Color overlay = sf::Color::Transparent;
    if (frozenT > 0) overlay = sf::Color(140, 210, 255, 130);
    else if (burnT > 0) overlay = sf::Color(255, 110, 30, std::uint8_t(50 + 30 * std::sin(t * 20)));
    else if (poisonT > 0) overlay = sf::Color(70, 200, 90, 60);
    else if (slowT > 0) overlay = sf::Color(70, 120, 230, 45);
    if (isClone) overlay = sf::Color(50, 30, 90, 190);
    rigInst->draw(rt, tint, rim, flash > 0 ? flash / .12f * .55f : 0.f, alphaMul, overlay);
  } else {
  Mesh m; m.tint = tint;
  buildMesh(m, j);
  if (alphaMul < 1) for (auto& v : m.v) v.color.a = std::uint8_t(v.color.a * alphaMul);
  // ink outline (a slightly fatter copy) with a coloured rim light on the side away from the key light
  Mesh o; o.inflate = 1.7f * def->build.s; o.details = false;
  buildMesh(o, j);
  o.drawFlat(rt, alpha(isClone ? sf::Color(170, 120, 255) : rim, (isClone ? .5f : .85f) * alphaMul), V2{-m.light.x, -m.light.y} * 2.f);
  o.drawFlat(rt, sf::Color(8, 6, 8, std::uint8_t(235 * alphaMul)), {0, 0});
  if (isClone) { m.drawFlat(rt, sf::Color(14, 8, 24, std::uint8_t(220 * alphaMul)), {0, 0}); m.drawFlat(rt, sf::Color(120, 80, 200, std::uint8_t(40 * alphaMul)), {0, 0}, sf::BlendAdd); }
  else m.draw(rt);
  if (flash > 0) m.drawFlat(rt, alpha(sf::Color(255, 245, 235), flash / .12f * .6f), {0, 0}, sf::BlendAdd);
  if (poisonT > 0) m.drawFlat(rt, sf::Color(60, 200, 80, 60), {0, 0}, sf::BlendAdd);
  if (burnT > 0) m.drawFlat(rt, sf::Color(255, 110, 30, std::uint8_t(50 + 30 * std::sin(t * 20))), {0, 0}, sf::BlendAdd);
  if (frozenT > 0) m.drawFlat(rt, sf::Color(120, 200, 255, 120), {0, 0}, sf::BlendAdd);
  else if (slowT > 0) m.drawFlat(rt, sf::Color(60, 110, 200, 35), {0, 0});
  }
  const Look& L = def->look;
  if (L.glow.a > 0 && state != St::KO && !rigInst) {
    V2 up = dUp(j.headAng, facing), fw = forwardOf(up, facing);
    V2 eye = j.head + fw * def->build.headR * s * .6f + up * def->build.headR * s * .12f;
    glowAt(eye, V2{.25f, .14f} * s, alpha(L.glow, alphaMul));
    if (L.weapon == Weapon::Orb || L.weapon == Weapon::Staff) glowAt(j.wB, V2{.9f, .9f} * s, alpha(L.glow, (.6f + .2f * std::sin(t * 5)) * alphaMul));
  }
  if (armor > 0) {
    float a = clampf(armor / std::max(1.f, armorMax), 0, 1);
    sf::CircleShape bub(60.f * s, 40); bub.setOrigin({60.f * s, 60.f * s}); bub.setPosition(lerp(j.hip, j.chest, .4f));
    bub.setScale({.9f, 1.25f}); bub.setFillColor(alpha(sf::Color(255, 210, 120), .06f + .06f * a));
    bub.setOutlineThickness(2.f); bub.setOutlineColor(alpha(sf::Color(255, 220, 150), clampf(.35f * a + .1f * std::sin(t * 6), 0, 1)));
    rt.draw(bub, sf::BlendAdd);
  }
  if (markT > 0) {
    V2 c = lerp(j.hip, j.chest, .6f);
    for (int k = 0; k < 3; k++) {
      float r = 18.f - k * 5.f;
      sf::CircleShape ring(r, 6); ring.setOrigin({r, r}); ring.setPosition(c);
      ring.setRotation(sf::degrees(t * (90.f + k * 60.f) * (k % 2 ? -1.f : 1.f)));
      ring.setFillColor(sf::Color::Transparent); ring.setOutlineThickness(2.f);
      ring.setOutlineColor(alpha(sf::Color(255, 215, 110), .8f * std::min(1.f, markT)));
      rt.draw(ring, sf::BlendAdd);
    }
    glowAt(c, {.7f, .7f}, alpha(sf::Color(255, 200, 90), .5f));
  }
}

}  // namespace ig
