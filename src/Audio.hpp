// IGIHU - procedural audio engine.
// Every sound effect and music track is synthesised in C++ (oscillators, Karplus-Strong strings,
// drums, formant choir, Freeverb reverb). Rendering runs on a small thread pool, and the result
// is cached to disk so later launches are instant.
#pragma once
#include <SFML/Audio.hpp>
#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace ig {

enum class Sfx {
  LightWhoosh, HeavyWhoosh, HitLight, HitHeavy, Block, Jump, Land, KO, SpecialCharge,
  SpecialBlast, UiMove, UiSelect, Gong, Type, Dash, Fall, Teleport, Wind, Victory, Defeat,
  Shatter, Roar, Parry, Slash, Fire, Ice, Poison, Void, Arcane, Heal, SlowMo, Eruption, Rock,
  DrumBig, DrumMid, DrumHigh, Rain, Gust, Mark,
  AmbForest, AmbLake, AmbVolcano, AmbCity, AmbSavanna, Owl, Bark, Moo, Bird, Splash, Frog, COUNT
};
enum class Track {
  Menu, Story, Battle1, Battle2, Battle3, Battle4, Battle5, Final,
  Rhythm1, Rhythm2, Rhythm3, Rhythm4, Rhythm5, COUNT, None
};
inline Track battleTrack(int act) { return Track(int(Track::Battle1) + act); }
inline Track rhythmTrack(int act) { return Track(int(Track::Rhythm1) + act); }
constexpr int kRhythmBars = 22;
inline float rhythmBpm(int act) { return 92.f + act * 7.f; }

class Audio {
 public:
  ~Audio();
  void startGeneration();
  float progress() const { return progress_.load(); }
  bool finalize();
  bool isReady() const { return ready_; }

  void setVolumes(int master, int music, int sfx);
  void play(Sfx s, float vol = 1.f, float pitch = 1.f, float pan = 0.f);
  void playMusic(Track t, float fadeSeconds = 1.5f, bool loop = true);
  Track currentTrack() const { return current_; }
  float musicPosition() const;   // seconds into the current track (for the rhythm game)
  void setAmbience(bool wind, bool rain);
  void setLocation(int stage);   // signature ambience loop per location (-1 = none)
  int externalSamples() const { return externalCount_; }
  bool playVoice(const std::string& id);
  void stopVoice();
  void update(float dt);

 private:
  struct Raw { std::vector<std::int16_t> samples; };
  void generateAll();

  std::thread worker_;
  std::atomic<float> progress_{0.f};
  std::atomic<bool> generated_{false};
  bool ready_ = false;

  std::vector<Raw> rawSfx_, rawMusic_;
  std::vector<sf::SoundBuffer> sfx_, music_;
  std::vector<std::unique_ptr<sf::Sound>> voices_;

  struct MusicSlot { std::unique_ptr<sf::Sound> snd; float fade = 0, target = 0, speed = 1; };
  MusicSlot slots_[2];
  int active_ = 0;
  Track current_ = Track::None;
  std::unique_ptr<sf::Sound> wind_, rain_, location_;
  int locationId_ = -2;
  std::vector<std::vector<sf::SoundBuffer>> external_;   // recorded samples dropped into assets/sfx
  int externalCount_ = 0;
  void loadExternal();
  sf::Music voice_;
  bool voicePlaying_ = false;
  float duck_ = 1.f;

  float master_ = .9f, musicVol_ = .75f, sfxVol_ = .85f;
};

}  // namespace ig
