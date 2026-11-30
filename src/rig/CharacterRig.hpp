// IGIHU character engine - articulated 2D characters built from vector geometry.
//
//  CharacterModel   : the "asset" of one character, written in C++ (bones, shapes, materials,
//                     cloth, weapon and animation clips). One per character, built once.
//  CharacterInstance: one character on screen - forward kinematics, IK, secondary motion
//                     (cloth, hair, tabard) and rendering through the material shader.
//  Animator         : plays keyframed clips with easing curves and cross-fades between them.
#pragma once
#include "../Common.hpp"
#include "Geometry.hpp"
#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace ig::rig {

// ---------------------------------------------------------------- skeleton
enum Bone { Root, Spine, Chest, Neck, Head, ArmF, ForeF, HandF, ArmB, ForeB, HandB,
            ThighF, ShinF, FootF, ThighB, ShinB, FootB, Weapon, Tabard, BONE_COUNT };

// Materials understood by the character shader.
enum Mat { Skin = 0, Cloth = 1, Leather = 2, Steel = 3, Gold = 4, Hair = 5, Glow = 6, Gem = 7, Flat = 8, Silk = 9 };

// A pose: every value is a joint angle in degrees (forward-positive) or a body offset.
struct RigPose {
  float rot = 0, dx = 0, dy = 0;                 // whole body tilt, hip offset
  float spine = 0, chest = 0, neck = 0, head = 0;
  float shF = 0, elF = 0, wrF = 0, shB = 0, elB = 0, wrB = 0;
  float hipF = 0, knF = 0, anF = 0, hipB = 0, knB = 0, anB = 0;
  float weap = 0;
  float plant = 0, footF = 14, footB = -12;      // IK foot planting: weight and foot x targets
  float mouth = 0, brow = 0, blink = 0;          // face: 0..1
};
RigPose mixPose(const RigPose& a, const RigPose& b, float t);

struct BoneDef { int parent = -1; V2 origin; float restAngle = 0; float length = 0; };

// Visibility tags let one model carry facial expressions.
enum Tag { Always = 0, MouthClosed, MouthOpen, EyesOpen, EyesClosed, BrowCalm, BrowAngry };

struct Shape {
  int bone = Root, layer = 0, tag = Always;
  Mat mat = Cloth;
  sf::Color c0, c1;            // gradient colours
  V2 gA{0, 0}, gB{0, 0};       // gradient axis (design space); gA == gB -> flat colour
  float shade = 1;             // 0 = flat panel, 1 = fully rounded
  float bounce = 0;            // secondary motion (hair curls)
  float outline = 0;           // ink outline width (design units), 0 = none
  std::vector<V2> pts;         // outline in design space (rest pose)
  std::vector<int> tris;
  std::vector<V2> outlinePts;
  V2 centre; float radius = 1;
};

struct ClothDef {
  int bone = Chest, layer = 0;
  std::vector<V2> anchors;     // top edge, design space
  int rows = 8; float rowLen = 14;
  std::vector<float> lengths;  // per column length multiplier (tattered hem)
  sf::Color outer, inner, trim;
  float spread = 1.4f;         // how much the cloth fans out towards the hem
};

struct Clip {
  struct Key { float t; RigPose p; int ease = 1; };   // ease: 0 linear, 1 smooth, 2 ease-out, 3 ease-in
  float duration = 1; bool loop = false;
  std::vector<Key> keys;
  RigPose sample(float u) const;
};

struct CharacterModel {
  std::string id;
  std::array<BoneDef, BONE_COUNT> bones;
  std::vector<Shape> shapes;
  std::vector<ClothDef> cloths;
  std::map<std::string, Clip> clips;
  V2 weaponTip, weaponBase;    // on the Weapon bone, design space
  sf::Color rim{160, 200, 255};
  void finalize();             // triangulate, outlines, sort by layer
  // authoring helpers
  Shape& add(int bone, int layer, Mat mat, sf::Color c0, std::vector<V2> pts, float outline = .9f);
  Shape& addSmooth(int bone, int layer, Mat mat, sf::Color c0, const std::vector<V2>& ctrl, float outline = .9f, int sub = 6);
  Shape& addStroke(int bone, int layer, Mat mat, sf::Color c, const std::vector<V2>& line, float w0, float w1, float outline = 0);
  Shape& addEllipse(int bone, int layer, Mat mat, sf::Color c, V2 centre, float rx, float ry, float rot = 0, float outline = .6f);
};

const CharacterModel* modelFor(const std::string& id);   // nullptr if the character has no rig yet

// ---------------------------------------------------------------- runtime
class Animator {
 public:
  void play(const std::string& clip, float fade = .12f, bool restart = false);
  void setTime(float u) { u_ = u; manual_ = true; }   // drive a clip by normalised time (attacks)
  void update(float dt);
  RigPose pose(const CharacterModel& m) const;
  const std::string& current() const { return cur_; }
 private:
  std::string cur_ = "idle", prev_;
  float t_ = 0, prevT_ = 0, fade_ = 0, fadeLen_ = .12f, u_ = 0;
  bool manual_ = false;
};

class CharacterInstance {
 public:
  explicit CharacterInstance(const CharacterModel* m);
  // Solve the skeleton for a pose and place the character: feet at `feet`, `scale` design->world.
  void update(float dt, const RigPose& p, V2 feet, float scale, int facing, bool grounded);
  void draw(sf::RenderTarget& rt, sf::Color tint, sf::Color rim, float flash, float alpha, sf::Color overlay = sf::Color::Transparent) const;
  V2 world(V2 design) const;          // design point (already posed) -> world
  V2 joint(Bone b) const;             // bone origin in world
  V2 jointEnd(Bone b) const;          // bone end in world
  V2 weaponTip() const;
  V2 weaponBase() const;
  float scale() const { return scale_; }
  const CharacterModel* model() const { return m_; }
  static sf::Shader* shader();

 private:
  V2 posed(int bone, V2 p) const;     // design rest point -> posed design point
  void solveFK(const RigPose& p);
  void solveFootIK(const RigPose& p);
  void stepCloth(float dt);
  const CharacterModel* m_;
  std::array<V2, BONE_COUNT> org_{};      // posed bone origins (design space)
  std::array<float, BONE_COUNT> ang_{};   // posed absolute angles (degrees)
  RigPose pose_;
  V2 feet_{0, 0}, offset_{0, 0}, prevFeet_{0, 0};
  float scale_ = 1; int facing_ = 1;
  // secondary motion
  V2 hairOff_{0, 0}, hairVel_{0, 0}, prevHead_{0, 0};
  float tabardAng_ = 0, tabardVel_ = 0;
  struct Cloth { std::vector<V2> p, prev; int cols = 0, rows = 0; };
  std::vector<Cloth> cloth_;
  bool first_ = true;
  float time_ = 0;
};

}  // namespace ig::rig
