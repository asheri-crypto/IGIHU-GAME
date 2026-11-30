// IGIHU - game data model, loaded from assets/data/game.json.
#pragma once
#include "Common.hpp"
#include <string>
#include <vector>

namespace ig {

enum class StageId { Kigali, Nyungwe, Kivu, Nyanza, Kalisimbi };

// ---------------------------------------------------------------- appearance
enum class Hair { None, Short, Afro, Long, Locs, Bald, Slick, Wild };
enum class Head { None, Hood, Crown, Tiara, Mask, Beak, Horns, Helmet, Circlet };
enum class Outfit { Coat, Robe, Armor, Dress, Fur, Tunic, Leathers };
enum class Weapon { None, Sword, Spear, Staff, Daggers, Fan, Axe, Claws, Orb, Glaive, Cane, Mace };

struct Look {
  sf::Color skin{120, 80, 55}, hairCol{20, 16, 14}, coat{30, 30, 40}, coat2{60, 20, 30}, trim{200, 160, 80};
  sf::Color pants{30, 28, 34}, boots{24, 20, 18}, cape{0, 0, 0, 0}, capeIn{0, 0, 0, 0}, glow{0, 0, 0, 0}, metal{70, 70, 80};
  Hair hair = Hair::Short; bool beard = false, longBeard = false;
  Head head = Head::None; Outfit outfit = Outfit::Coat; Weapon weapon = Weapon::None;
  bool fur = false, pauldrons = false, female = false, beads = false, earrings = false;
  float capeLen = 1.f, hairLen = 1.f;
};

struct Build {
  float s = 1.3f;  // overall scale
  float torso = 52, neck = 12, headR = 13, upArm = 33, foreArm = 31, thigh = 41, shin = 41;
  float thick = 1.f;
};

// ---------------------------------------------------------------- powers
enum class Power {
  None, FireBolt, IceShard, PoisonBolt, VoidOrb, ArcaneBolt, ShadowDaggers, BloodDrain, FanGust,
  Eruption, IceSpikes, PoisonCloud, Teleport, Armor, Rage, Heal, Charge, Clone, Darkness, Mirror, COUNT
};
enum class Hazard { None, Rain, Snow, Ash, PoisonPools, FallingRocks, Lava, IceFloor, Darkness, Wind };
enum class HeroPower { None, Insight, Mark };

struct FighterDef {
  std::string id, name, kin, title, portrait, tip;
  Look look; Build build;
  float maxHp = 100, speed = 1, power = 1, attackSpeed = 1;
  float aggression = .5f, blockSkill = .4f, react = .27f, powerRate = .3f;
  std::vector<Power> powers;
  HeroPower heroPower = HeroPower::None;
  sf::Color rim{255, 180, 100};
  bool hero = false;
};

struct Line {
  std::string speaker;   // "" narrator, "HERO" = chosen hero, "VILLAIN" = level villain, or a character id
  std::string text, voice, scene, caption;
};

struct LevelDef {
  int villain = 0;
  std::string place, placeKin, weather;
  Hazard hazard = Hazard::None;
  sf::Color tint{255, 255, 255};
  float ambient = 1.f;
  std::vector<Line> brief, journey, before, after;
  std::string chapter;
  std::string missionType = "defeat", missionGoal;   // defeat, interrupt, block, health, time, projectile, breakShield, noProjectile, combo
  int missionValue = 0;
};

struct ActDef {
  std::string name, kin, region;
  StageId stage = StageId::Kigali;
  std::vector<Line> intro;
  std::vector<int> levels;  // indices into GameData::levels
  std::string drumPiece;
};

struct GameData {
  std::vector<FighterDef> heroes, villains;
  std::vector<LevelDef> levels;
  std::vector<ActDef> acts;
  std::vector<Line> prologue, ending;
  std::string tagline;
  bool load(const std::string& path, std::string& err);
  const FighterDef* byId(const std::string& id) const;
};

const char* powerName(Power p);
const char* powerKin(Power p);
const char* hazardName(Hazard h);

}  // namespace ig
