// IGIHU - skeletal cut-out fighters: animation, combat and rendering.
#pragma once
#include "Audio.hpp"
#include "Data.hpp"
#include "Mesh.hpp"
#include "rig/CharacterRig.hpp"
#include <array>
#include <deque>
#include <string>
#include <vector>

namespace ig {

// ---------------------------------------------------------------- skeleton
// Angles in degrees. Limbs are measured from "hanging straight down",
// positive = rotated towards the side the fighter faces.
struct Pose {
  float rot = 0;
  float torso = 8, head = -4;
  float aFu = 40, aFl = 80;
  float aBu = 15, aBl = 95;
  float lFu = 22, lFl = 28;
  float lBu = -16, lBl = 14;
  float weap = 0;
};
Pose lerpPose(const Pose& a, const Pose& b, float t);
enum class PoseName { Idle, Stand, Look, Raise, Bow, Kneel, KO, Victory, Block, Crouch, Cast };
const Pose& namedPose(PoseName n);
Pose walkPose(float phase);   // one frame of the walk cycle (used by cutscenes)

struct Joints {
  V2 hip, chest, neck, head, sh, elF, haF, elB, haB, knF, ftF, knB, ftB, wA, wB, wA2, wB2;
  float headAng = 0, torsoAng = 0;
};

// ---------------------------------------------------------------- moves
enum class Limb { HandF, FootF, Weapon, Body };
enum class MoveId { Jab, Swing, Slam, Kick, Sweep, Uppercut, Heavy, AirStrike, FlyKick, Special, Charge, Ultimate, COUNT };

struct Move {
  const char* name;
  Pose windup, strike;
  float startup, active, recovery;
  float damage;
  V2 knock;
  float hitstun;
  Limb limb;
  float radius;
  bool low = false, overhead = false, knockdown = false;
  float lunge = 0;
  bool heavy = false;
  MoveId chain = MoveId::COUNT;
};
const Move& move(MoveId id);

struct Intent {
  float moveX = 0;
  bool jump = false, crouch = false, block = false, dash = false;
  int dashDir = 0;
  enum Btn { None, Light, Kick, Heavy, Special, Teleport, Charge } attack = None;
  bool power = false;   // hero power (U)
};

enum class St { Idle, Walk, Jump, Crouch, Block, Attack, Hitstun, Blockstun, Knockdown, GetUp, Dash, KO, Victory, Teleport, Cast };

struct HitEvent { V2 pos; float damage; bool blocked, heavy, ko, special, parried; int attacker; };
struct ProjectileSpawn { V2 pos; float dir; int owner; };

class Fighter {
 public:
  Fighter() = default;
  Fighter(const FighterDef* def, float x, int facing, int index);

  void update(float dt, const Intent& in, Fighter& foe, Audio& audio, std::vector<HitEvent>& hits,
              std::vector<ProjectileSpawn>& proj, float stageL, float stageR);
  void draw(sf::RenderTarget& rt, const sf::Texture& glow, float time, sf::Color tint) const;
  void drawShadow(sf::RenderTarget& rt) const;

  bool receiveHit(const Move& m, float dmg, int attackerFacing, V2 at, Audio& audio, bool special = false);
  bool canBlock(const Move& m, int attackerFacing) const;
  bool hitTest(V2 p, float r) const;
  V2 limbTip(Limb l) const;
  void startCast(float duration);
  void startMove(MoveId m, Audio& audio);

  void resetForRound(float x, int facing);
  void setVictory() { state = St::Victory; stateT = 0; }
  void setPoseOverride(const Pose* p, const char* rigClip = nullptr) {
    override_ = p ? *p : Pose{}; hasOverride_ = p != nullptr; overrideClip_ = rigClip ? rigClip : "";
  }
  bool hasRig() const { return rigInst != nullptr; }
  bool idleLike() const { return state == St::Idle || state == St::Walk || state == St::Crouch || state == St::Block; }

  // identity
  const FighterDef* def = nullptr;
  int facing = 1, index = 0;
  // physics + state
  V2 pos{0, GROUND_Y}, vel{0, 0};
  float hp = 100, shownHp = 100, maxHp = 100, energy = 0;
  St state = St::Idle;
  float stateT = 0, castDur = 0;
  MoveId curMove = MoveId::Jab;
  bool moveHit = false, moveConnected = false, queuedChain = false, grounded = true;
  float invuln = 0, flash = 0, alphaMul = 1, stunTime = .3f;
  int comboCount = 0, maxCombo = 0;
  float dmgMul = 1.f, friction = 1.f;
  // status effects
  float burnT = 0, poisonT = 0, slowT = 0, frozenT = 0, markT = 0, rageT = 0, armor = 0, armorMax = 0;
  float lastBlockPress = -10, parryWindow = 0;   // Keza's parry
  bool isClone = false;
  float time = 0;
  // articulated C++ character (rig) - characters without a rig yet use the cut-out mesh
  std::shared_ptr<rig::CharacterInstance> rigInst;
  rig::Animator anim;
  Joints j;

 private:
  Pose currentPose() const;
  void computeJoints(const Pose& p);
  void updateChains(float dt);
  void buildMesh(Mesh& m, const Joints& J) const;
  void buildHead(Mesh& m, const Joints& J) const;
  void buildWeapon(Mesh& m, const Joints& J, bool back) const;
  void buildTorso(Mesh& m, const Joints& J) const;
  float weaponLen() const;
  void driveRig(float dt);
  std::string overrideClip_;
  St lastState_ = St::Idle; MoveId lastMove_ = MoveId::Jab;
  float landT_ = 0; bool wasAirborne_ = false;
  V2 prevTip_{0, 0}, prevMid_{0, 0}; bool havePrev_ = false;

  Pose pose_, from_;
  float walkPhase_ = 0;
  bool hasOverride_ = false; Pose override_;
  int dashDir_ = 0;
  float teleportT_ = 0, teleportX_ = 0;
  std::array<V2, 9> cape_{}, capePrev_{};
  std::array<V2, 8> hair_{}, hairPrev_{};
  bool chainsInit_ = false;
  std::deque<std::pair<V2, V2>> trail_;
  std::deque<Joints> ghosts_;
  float ghostTimer_ = 0;
};

}  // namespace ig
