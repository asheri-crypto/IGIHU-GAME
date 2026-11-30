// IGIHU - game flow: menus, world map, story, fights, rhythm game, HUD and the render pipeline.
#pragma once
#include "Audio.hpp"
#include "Data.hpp"
#include "Fighter.hpp"
#include "Stage.hpp"
#include <deque>
#include <functional>
#include <map>
#include <optional>

namespace ig {

// ---------------------------------------------------------------- combat objects
enum class ProjKind { HeroBlade, HeroSpear, Fire, Ice, Poison, Void, Arcane, Shadow, Blood, Gust };
struct Projectile {
  ProjKind kind; V2 pos, vel; int owner; float dmg, life = 2.4f, size = 1; bool alive = true; sf::Color col;
};
enum class ZoneKind { Eruption, IceSpike, PoisonCloud, PoisonPool, Rock, Lava };
struct Zone {
  ZoneKind kind; float x, w; float t = 0, warn = 1, active = .35f, life = 1.5f; int owner = 1; bool hitDone = false; float vx = 0;
};
struct Clone { Fighter f; float life = 1.6f; bool attacked = false; };
struct PendingCast { Power power = Power::None; float fireAt = 0; bool active = false; };

// Enemy brain: produces the same Intent a keyboard would, plus decisions to cast powers.
struct AIBrain {
  float think = 0, holdBlock = 0, moveDir = 0; bool blockLow = false;
  Power wantPower = Power::None;
  std::map<Power, float> cooldown;
  Intent decide(float dt, Fighter& me, const Fighter& foe, int difficulty, float threat);
};

struct Light { V2 pos; float radius, intensity; sf::Color col; };

struct Note { float time; int lane; int state = 0; };  // state: 0 pending, 1 hit, 2 missed

class Game {
 public:
  Game();
  void run();

 private:
  enum class Mode { Loading, Intro, Studio, Title, Menu, Map, HeroSelect, Story, Fight, Result, Rhythm, RhythmResult, Codex, Settings, HowTo, Credits };
  enum class Phase { Intro, Fighting, KO, RoundOver, MatchOver };

  // ---------------------------------------------------------------- core (Game.cpp)
  void applyVideo();
  void resizeTarget();
  void handleEvents();
  void update(float dt);
  void render();
  void setMode(Mode m);
  V2 mouseLogical() const;
  float text(const std::string& s, const sf::Font& f, float size, V2 pos, sf::Color c, float align = 0.f,
             float outline = 0.f, sf::Color oc = sf::Color::Black, float spacing = 1.f);
  float textWrapped(const std::string& s, const sf::Font& f, float size, V2 pos, float width, sf::Color c, float lineH, float align = 0.f);
  void dimAll(sf::Color c);   // full-screen dim that also dims text already queued
  void imigongo(float y, float h, sf::Color c, float a, float x0 = 0, float x1 = W);
  void panel(sf::FloatRect r, float a = .8f, sf::Color border = sf::Color(210, 170, 100));
  void portraitAt(const std::string& id, sf::FloatRect r, float a = 1.f, bool locked = false, sf::Color frame = sf::Color(210, 170, 100));
  void drawMenuList(const std::vector<std::string>& items, const std::vector<std::string>& glosses, int sel, V2 pos, float gap);
  int menuInput(int& sel, int count, const std::vector<sf::FloatRect>& rects);
  bool pressed(sf::Keyboard::Key k) const;
  bool confirm() const;
  bool back() const;
  void drawBack(const Stage& st, float camX, float zoom, float camY);
  const sf::Texture* portrait(const std::string& id);
  void loadPortraits();
  std::map<std::string, sf::Texture> busts_;   // portraits rendered from the C++ characters
  void locationSounds(float dt, StageId st, bool inFight);
  float oneShotT_ = 4;

  // ---------------------------------------------------------------- screens (Screens.cpp)
  void updateMenu(float dt); void drawMenu();
  void updateMap(float dt); void drawMap();
  void updateHeroSelect(float dt); void drawHeroSelect();
  void updateCodex(float dt); void drawCodex();
  void updateSettings(float dt); void drawSettings();
  void drawHowTo(); void drawCredits(); void drawLoading(); void drawTitle(); void drawIntro();
  void drawIntore(float t);
  void updateStudio(float dt); void drawStudio();
  Fighter studioF_, studioDummy_;
  int studioClip_ = 0; float studioT_ = 0; bool studioClose_ = false; bool studioAuto_ = true;
  V2 mapPoint(float lon, float lat) const;
  V2 levelNode(int level) const;
  int actOf(int level) const;

  // ---------------------------------------------------------------- story (StoryMode.cpp)
  void startStory(std::vector<Line> lines, std::function<void()> done);
  void setupSlide();
  void updateStory(float dt); void drawStory();
  void drawScene(const Line& line, float t);
  const FighterDef* speakerDef(const std::string& who) const;
  void beginLevel(int level);
  void afterVictory();

  // ---------------------------------------------------------------- fight (Fight.cpp)
  void startFight();
  void startRound();
  void updateFight(float dt);
  void drawFight();
  void drawHUD();
  Intent playerIntent();
  void onHit(const HitEvent& h);
  void castPower(Fighter& caster, Fighter& target, Power p);
  void firePower(Fighter& caster, Fighter& target, Power p);
  void spawnProjectile(ProjKind k, V2 pos, V2 vel, int owner, float dmg);
  void updateHazards(float dt);
  void updateProjectiles(float dt);
  void updateZones(float dt);
  void applyStatusDamage(Fighter& f, float dt);
  void collectLights();
  void drawProjectiles(sf::RenderTarget& rt);
  void drawZones(sf::RenderTarget& rt, bool front);
  void drawResult();
  void heroPower();
  sf::Color projColor(ProjKind k) const;

  // ---------------------------------------------------------------- rhythm (Rhythm.cpp)
  void startRhythm(int act, bool reward);
  void updateRhythm(float dt);
  void drawRhythm();
  void drawRhythmResult();

  // ---------------------------------------------------------------- data
  sf::RenderWindow window_;
  std::optional<sf::RenderTexture> rt_;
  sf::Vector2u rtSize_{1280, 720};
  bool rtAA_ = false;
  V2 rtOffset_{0, 0};
  float pixelScale_ = 1;
  sf::Shader post_;
  bool shaderOk_ = false;
  Gfx gfx_;
  Audio audio_;
  Settings settings_;
  GameData data_;
  std::map<std::string, sf::Texture> portraits_;
  const std::string settingsPath_ = "igihu_settings.cfg";

  Mode mode_ = Mode::Loading;
  float modeT_ = 0, time_ = 0;
  bool quit_ = false;
  float fade_ = 1;

  // input
  std::vector<sf::Keyboard::Key> pressed_;
  bool click_ = false, mouseMoved_ = false;
  std::deque<std::pair<int, float>> taps_;

  // menus
  int menuSel_ = 0, mapSel_ = 0, heroSel_ = 0, codexSel_ = 0, settingsSel_ = 0, pauseSel_ = 0, resultSel_ = 0;
  Stage menuStage_;
  Fighter menuHeroA_, menuHeroB_;
  Mode settingsReturn_ = Mode::Menu;
  FighterDef intoreDef_;
  std::vector<Fighter> intore_;

  // story
  std::vector<Line> lines_;
  size_t slideIdx_ = 0;
  float slideT_ = 0, typed_ = 0, slideFade_ = 0, typeTick_ = 0;
  std::function<void()> storyDone_;
  Stage storyStage_;
  Fighter sHero_, sPartner_, sVillain_;
  std::vector<Fighter> sShadows_;
  StageId storyStageId_ = StageId::Kigali;
  bool storyMixed_ = false;   // prologue/ending: stage follows each scene
  int stepCount_ = 0, storyShot_ = 0;
  float cutFlash_ = 0, lensX_ = 0;
  float oldFilm_ = 0;         // sepia old-film look for legends and the studio intro
  void drawRiver(sf::RenderTarget& rt, float x0, float x1, bool abyss, float camX);
  void drawBoat(sf::RenderTarget& rt, V2 at, float t);
  void drawCampfire(sf::RenderTarget& rt, V2 at, float t);
  std::string storyWeather_;

  // campaign
  int level_ = 0;          // 0..19
  int hero_ = 0;           // 0 Lysandros, 1 Keza
  bool retrySelect_ = false;

  // fight
  Stage stage_;
  Particles fx_;
  Fighter p1_, p2_;
  AIBrain ai_;
  std::vector<Projectile> proj_;
  std::vector<Zone> zones_;
  std::vector<Clone> clones_;
  std::vector<HitEvent> hits_;
  std::vector<ProjectileSpawn> spawns_;
  PendingCast cast_;
  Phase phase_ = Phase::Intro;
  float phaseT_ = 0, timer_ = 99, hitstop_ = 0, timeScale_ = 1, shake_ = 0, aberr_ = 0, flash_ = 0;
  float darkT_ = 0, insightT_ = 0, hazardT_ = 3, gustT_ = 0, gustDir_ = 1;
  int round_ = 1, wins1_ = 0, wins2_ = 0, losses_ = 0;
  bool paused_ = false, won_ = false, rageAnnounced_ = false, halfAnnounced_ = false;
  float camX_ = 1200, camY_ = 360, zoom_ = 1;
  float bannerT_ = 0; std::string banner_, bannerSub_;
  float comboShowT_ = 0; int comboShow_ = 0;
  float matchTime_ = 0; int bestCombo_ = 0;
  int blessing_ = 0;       // extra health after repeated losses on the same level
  int lastLevelTried_ = -1;
  std::string castLabel_; float castLabelT_ = 0;
  // mission tracking
  int mInterrupts_ = 0, mBlocks_ = 0, mShieldBreaks_ = 0, mProjHits_ = 0, mBestCombo_ = 0;
  bool mUsedProjectile_ = false, missionDone_ = false;
  bool missionPassed() const;
  std::string missionProgress() const;
  std::vector<Light> lights_;
  std::vector<sf::Text> textQueue_;   // text is drawn last, straight to the window, so it stays razor sharp
  float ambient_ = 1; sf::Color ambientCol_ = sf::Color::White;

  // rhythm
  int rhythmAct_ = 0; bool rhythmReward_ = false;
  std::vector<Note> notes_;
  float rhythmLen_ = 0;
  int rhythmCombo_ = 0, rhythmBest_ = 0, perfects_ = 0, goods_ = 0, misses_ = 0;
  float laneFlash_[3] = {0, 0, 0};
  float judgeT_ = 0; std::string judge_, judgeKin_; sf::Color judgeCol_;
  bool rhythmPassed_ = false;

  // developer auto-test
  std::string test_, shotDir_;
  int shotN_ = 0; float shotT_ = 0;
  AIBrain ai1_;
};

}  // namespace ig
