// IGIHU - loading the data model from JSON.
#include "Data.hpp"
#include "Json.hpp"
#include <unordered_map>

namespace ig {
namespace {

sf::Color color(const Json& j, sf::Color def) {
  std::string s = j.str();
  if (s.size() < 7 || s[0] != '#') return def;
  auto hex = [&](size_t p) { return std::uint8_t(std::stoi(s.substr(p, 2), nullptr, 16)); };
  return sf::Color(hex(1), hex(3), hex(5), s.size() >= 9 ? hex(7) : 255);
}

template <class E>
E lookup(const std::unordered_map<std::string, E>& m, const std::string& s, E def) {
  auto it = m.find(s); return it == m.end() ? def : it->second;
}

const std::unordered_map<std::string, Hair> kHair = {
  {"none", Hair::None}, {"short", Hair::Short}, {"afro", Hair::Afro}, {"long", Hair::Long},
  {"locs", Hair::Locs}, {"bald", Hair::Bald}, {"slick", Hair::Slick}, {"wild", Hair::Wild}};
const std::unordered_map<std::string, Head> kHead = {
  {"none", Head::None}, {"hood", Head::Hood}, {"crown", Head::Crown}, {"tiara", Head::Tiara}, {"mask", Head::Mask},
  {"beak", Head::Beak}, {"horns", Head::Horns}, {"helmet", Head::Helmet}, {"circlet", Head::Circlet}};
const std::unordered_map<std::string, Outfit> kOutfit = {
  {"coat", Outfit::Coat}, {"robe", Outfit::Robe}, {"armor", Outfit::Armor}, {"dress", Outfit::Dress},
  {"fur", Outfit::Fur}, {"tunic", Outfit::Tunic}, {"leathers", Outfit::Leathers}};
const std::unordered_map<std::string, Weapon> kWeapon = {
  {"none", Weapon::None}, {"sword", Weapon::Sword}, {"spear", Weapon::Spear}, {"staff", Weapon::Staff},
  {"daggers", Weapon::Daggers}, {"fan", Weapon::Fan}, {"axe", Weapon::Axe}, {"claws", Weapon::Claws},
  {"orb", Weapon::Orb}, {"glaive", Weapon::Glaive}, {"cane", Weapon::Cane}, {"mace", Weapon::Mace}};
const std::unordered_map<std::string, Power> kPower = {
  {"fire_bolt", Power::FireBolt}, {"ice_shard", Power::IceShard}, {"poison_bolt", Power::PoisonBolt},
  {"void_orb", Power::VoidOrb}, {"arcane_bolt", Power::ArcaneBolt}, {"shadow_daggers", Power::ShadowDaggers},
  {"blood_drain", Power::BloodDrain}, {"fan_gust", Power::FanGust}, {"eruption", Power::Eruption},
  {"ice_spikes", Power::IceSpikes}, {"poison_cloud", Power::PoisonCloud}, {"teleport", Power::Teleport},
  {"armor", Power::Armor}, {"rage", Power::Rage}, {"heal", Power::Heal}, {"charge", Power::Charge},
  {"clone", Power::Clone}, {"darkness", Power::Darkness}, {"mirror", Power::Mirror}};
const std::unordered_map<std::string, Hazard> kHazard = {
  {"none", Hazard::None}, {"rain", Hazard::Rain}, {"snow", Hazard::Snow}, {"ash", Hazard::Ash},
  {"poison_pools", Hazard::PoisonPools}, {"falling_rocks", Hazard::FallingRocks}, {"lava", Hazard::Lava},
  {"ice_floor", Hazard::IceFloor}, {"darkness", Hazard::Darkness}, {"wind", Hazard::Wind}};
const std::unordered_map<std::string, StageId> kStage = {
  {"kigali", StageId::Kigali}, {"nyungwe", StageId::Nyungwe}, {"kivu", StageId::Kivu},
  {"nyanza", StageId::Nyanza}, {"kalisimbi", StageId::Kalisimbi}};

std::vector<Line> lines(const Json& arr) {
  std::vector<Line> out;
  for (const Json& l : arr.items())
    out.push_back({l["who"].str(), l["text"].str(), l["voice"].str(), l["scene"].str("face"), l["caption"].str()});
  return out;
}

FighterDef fighter(const Json& j, bool hero) {
  FighterDef d;
  d.hero = hero;
  d.id = j["id"].str(); d.name = j["name"].str(); d.kin = j["kin"].str(); d.title = j["title"].str();
  d.portrait = j["portrait"].str(d.id); d.tip = j["tip"].str();
  d.maxHp = j["hp"].f(100); d.speed = j["speed"].f(1); d.power = j["power"].f(1); d.attackSpeed = j["attackSpeed"].f(1);
  d.aggression = j["aggression"].f(.5f); d.blockSkill = j["block"].f(.4f); d.react = j["react"].f(.27f);
  d.powerRate = j["powerRate"].f(.3f);
  d.rim = color(j["rim"], d.rim);
  for (const Json& p : j["powers"].items()) d.powers.push_back(lookup(kPower, p.str(), Power::None));
  std::string hp = j["heroPower"].str();
  d.heroPower = hp == "insight" ? HeroPower::Insight : hp == "mark" ? HeroPower::Mark : HeroPower::None;
  const Json& L = j["look"];
  Look& k = d.look;
  k.skin = color(L["skin"], k.skin); k.hairCol = color(L["hairColor"], k.hairCol);
  k.coat = color(L["coat"], k.coat); k.coat2 = color(L["coat2"], k.coat2); k.trim = color(L["trim"], k.trim);
  k.pants = color(L["pants"], k.pants); k.boots = color(L["boots"], k.boots);
  k.cape = color(L["cape"], k.cape); k.capeIn = color(L["capeInner"], mix(k.cape, sf::Color::Black, .4f));
  k.glow = color(L["glow"], k.glow); k.metal = color(L["metal"], k.metal);
  k.hair = lookup(kHair, L["hair"].str("short"), Hair::Short);
  k.head = lookup(kHead, L["head"].str("none"), Head::None);
  k.outfit = lookup(kOutfit, L["outfit"].str("coat"), Outfit::Coat);
  k.weapon = lookup(kWeapon, L["weapon"].str("none"), Weapon::None);
  k.beard = L["beard"].b(); k.longBeard = L["longBeard"].b(); k.fur = L["fur"].b();
  k.pauldrons = L["pauldrons"].b(); k.female = L["female"].b(); k.beads = L["beads"].b(); k.earrings = L["earrings"].b();
  k.capeLen = L["capeLength"].f(1); k.hairLen = L["hairLength"].f(1);
  const Json& B = j["build"];
  d.build.s = B["scale"].f(1.3f); d.build.thick = B["thick"].f(1.f);
  d.build.torso = B["torso"].f(52); d.build.headR = B["head"].f(13);
  if (k.female) { d.build.thick *= .9f; }
  return d;
}

}  // namespace

bool GameData::load(const std::string& path, std::string& err) {
  try {
    Json root = Json::parseFile(path);
    tagline = root["tagline"].str();
    heroes.clear(); villains.clear(); levels.clear(); acts.clear();
    for (const Json& h : root["heroes"].items()) heroes.push_back(fighter(h, true));
    for (const Json& v : root["villains"].items()) villains.push_back(fighter(v, false));
    std::unordered_map<std::string, int> vIndex;
    for (size_t i = 0; i < villains.size(); i++) vIndex[villains[i].id] = int(i);
    prologue = lines(root["prologue"]);
    ending = lines(root["ending"]);
    for (const Json& a : root["acts"].items()) {
      ActDef act;
      act.name = a["name"].str(); act.kin = a["kin"].str(); act.region = a["region"].str();
      act.stage = lookup(kStage, a["stage"].str(), StageId::Kigali);
      act.intro = lines(a["intro"]);
      act.drumPiece = a["drumPiece"].str();
      for (const Json& l : a["levels"].items()) {
        LevelDef lv;
        auto it = vIndex.find(l["villain"].str());
        if (it == vIndex.end()) throw std::runtime_error("unknown villain " + l["villain"].str());
        lv.villain = it->second;
        lv.place = l["place"].str(act.name); lv.placeKin = l["placeKin"].str(act.kin);
        lv.weather = l["weather"].str();
        lv.hazard = lookup(kHazard, l["hazard"].str("none"), Hazard::None);
        lv.tint = color(l["tint"], sf::Color::White);
        lv.ambient = l["ambient"].f(1);
        lv.journey = lines(l["journey"]); lv.before = lines(l["before"]); lv.brief = lines(l["brief"]);
        lv.chapter = l["chapter"].str();
        lv.missionType = l["mission"]["type"].str("defeat"); lv.missionValue = l["mission"]["value"].i(0);
        lv.missionGoal = l["mission"]["goal"].str("Defeat the villain."); lv.after = lines(l["after"]);
        act.levels.push_back(int(levels.size()));
        levels.push_back(lv);
      }
      acts.push_back(act);
    }
    if (heroes.size() < 2 || villains.empty() || acts.empty()) throw std::runtime_error("game.json is incomplete");
    return true;
  } catch (const std::exception& e) {
    err = e.what();
    return false;
  }
}

const FighterDef* GameData::byId(const std::string& id) const {
  for (auto& h : heroes) if (h.id == id) return &h;
  for (auto& v : villains) if (v.id == id) return &v;
  return nullptr;
}

const char* powerName(Power p) {
  switch (p) {
    case Power::FireBolt: return "Fire Bolt"; case Power::IceShard: return "Ice Shard";
    case Power::PoisonBolt: return "Poison Bolt"; case Power::VoidOrb: return "Void Orb";
    case Power::ArcaneBolt: return "Arcane Bolt"; case Power::ShadowDaggers: return "Shadow Daggers";
    case Power::BloodDrain: return "Blood Drain"; case Power::FanGust: return "Fan Gust";
    case Power::Eruption: return "Eruption"; case Power::IceSpikes: return "Ice Spikes";
    case Power::PoisonCloud: return "Poison Cloud"; case Power::Teleport: return "Teleport";
    case Power::Armor: return "Iron Shield"; case Power::Rage: return "Rage";
    case Power::Heal: return "Healing Draught"; case Power::Charge: return "Charge";
    case Power::Clone: return "Shadow Clone"; case Power::Darkness: return "Darkness";
    case Power::Mirror: return "Mirror"; default: return "";
  }
}
const char* powerKin(Power p) {
  switch (p) {
    case Power::FireBolt: return "umuriro"; case Power::IceShard: return "urubura";
    case Power::PoisonBolt: case Power::PoisonCloud: return "uburozi"; case Power::VoidOrb: return "ubusa";
    case Power::ArcaneBolt: return "ubupfumu"; case Power::ShadowDaggers: case Power::Clone: return "igicucu";
    case Power::BloodDrain: return "amaraso"; case Power::FanGust: return "umuyaga";
    case Power::Eruption: return "ikirunga"; case Power::IceSpikes: return "urubura";
    case Power::Teleport: return "kubura"; case Power::Armor: return "ingabo";
    case Power::Rage: return "uburakari"; case Power::Heal: return "umuti";
    case Power::Charge: return "igitero"; case Power::Darkness: return "umwijima";
    case Power::Mirror: return "indorerwamo"; default: return "";
  }
}
const char* hazardName(Hazard h) {
  switch (h) {
    case Hazard::Rain: return "Rain (imvura)"; case Hazard::Snow: return "Snow"; case Hazard::Ash: return "Ash";
    case Hazard::PoisonPools: return "Poison pools"; case Hazard::FallingRocks: return "Falling rocks (amabuye)";
    case Hazard::Lava: return "Lava geysers"; case Hazard::IceFloor: return "Frozen ground";
    case Hazard::Darkness: return "Darkness (umwijima)"; case Hazard::Wind: return "Wind (umuyaga)";
    default: return "None";
  }
}

}  // namespace ig
