// IGIHU - procedural audio synthesis and playback.
#include "Audio.hpp"
#include "Common.hpp"
#include <chrono>
#include <fstream>
#include <functional>
#include <cstdio>
#include <cstdlib>
#include <filesystem>

namespace ig {
namespace {

constexpr int SR = 44100;

// ------------------------------------------------------------------ DSP blocks
struct Stereo {
  std::vector<float> L, R;
  explicit Stereo(float seconds) : L(size_t(seconds * SR), 0.f), R(size_t(seconds * SR), 0.f) {}
  size_t n() const { return L.size(); }
  float lastPan = 0.f, gl = std::cos(PI / 4), gr = std::sin(PI / 4);
  void add(size_t i, float v, float pan = 0.f) {  // equal-power panning, pan in [-1,1]
    if (i >= L.size()) return;
    if (pan != lastPan) { float a = (pan + 1.f) * PI / 4.f; gl = std::cos(a); gr = std::sin(a); lastPan = pan; }
    L[i] += v * gl; R[i] += v * gr;
  }
};

struct Noise {
  uint32_t s = 22222;
  float operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (s & 0xFFFFFF) / float(0x7FFFFF) - 1.f; }
};

// Chamberlin state-variable filter (lowpass/bandpass/highpass outputs).
struct SVF {
  float low = 0, band = 0, high = 0;
  void run(float x, float cutoff, float q) {
    float f = 2.f * std::sin(PI * clampf(cutoff, 20.f, SR / 6.5f) / SR);
    low += f * band; high = x - low - q * band; band += f * high;
  }
  void runF(float x, float f, float q) { low += f * band; high = x - low - q * band; band += f * high; }
  static float coef(float cutoff) { return 2.f * std::sin(PI * clampf(cutoff, 20.f, SR / 6.5f) / SR); }
};

struct OnePole {
  float z = 0;
  float lp(float x, float cutoff) { float a = std::exp(-2.f * PI * cutoff / SR); z = x * (1 - a) + z * a; return z; }
};

inline float polyblep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
  if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
  return 0.f;
}
inline float midiHz(float m) { return 440.f * std::pow(2.f, (m - 69.f) / 12.f); }

// Freeverb (Jezar's classic design): 8 parallel combs + 4 series allpasses per channel.
struct Comb {
  std::vector<float> b; size_t i = 0; float store = 0;
  float run(float x, float fb, float damp) {
    float y = b[i]; store = y * (1 - damp) + store * damp; b[i] = x + store * fb;
    if (++i >= b.size()) i = 0; return y;
  }
};
struct Allpass {
  std::vector<float> b; size_t i = 0;
  float run(float x) { float o = b[i]; float y = -x + o; b[i] = x + o * .5f; if (++i >= b.size()) i = 0; return y; }
};
void reverb(Stereo& s, float room, float damp, float wet, float dry = 1.f) {
  const int cl[8] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
  const int al[4] = {556, 441, 341, 225};
  Comb cL[8], cR[8]; Allpass aL[4], aR[4];
  for (int k = 0; k < 8; k++) { cL[k].b.assign(cl[k], 0); cR[k].b.assign(cl[k] + 23, 0); }
  for (int k = 0; k < 4; k++) { aL[k].b.assign(al[k], 0); aR[k].b.assign(al[k] + 23, 0); }
  float fb = room * .28f + .7f;
  for (size_t i = 0; i < s.n(); i++) {
    float in = (s.L[i] + s.R[i]) * .015f, oL = 0, oR = 0;
    for (int k = 0; k < 8; k++) { oL += cL[k].run(in, fb, damp); oR += cR[k].run(in, fb, damp); }
    for (int k = 0; k < 4; k++) { oL = aL[k].run(oL); oR = aR[k].run(oR); }
    s.L[i] = s.L[i] * dry + oL * wet * 3.f;
    s.R[i] = s.R[i] * dry + oR * wet * 3.f;
  }
}

// Wrap the tail of a rendered loop back onto its start so the loop is seamless.
void foldLoop(Stereo& s, size_t loopLen) {
  for (size_t i = loopLen; i < s.n(); i++) { s.L[i - loopLen] += s.L[i]; s.R[i - loopLen] += s.R[i]; }
  s.L.resize(loopLen); s.R.resize(loopLen);
}

// Normalise, gentle tape-style saturation, convert to interleaved 16-bit.
std::vector<std::int16_t> master(Stereo& s, float peakTarget = .92f, float drive = 1.4f) {
  float peak = 1e-6f;
  for (size_t i = 0; i < s.n(); i++) peak = std::max({peak, std::abs(s.L[i]), std::abs(s.R[i])});
  float g = 1.f / peak, norm = std::tanh(drive);
  std::vector<std::int16_t> out(s.n() * 2);
  for (size_t i = 0; i < s.n(); i++) {
    float l = std::tanh(s.L[i] * g * drive) / norm * peakTarget;
    float r = std::tanh(s.R[i] * g * drive) / norm * peakTarget;
    out[2 * i] = std::int16_t(l * 32767); out[2 * i + 1] = std::int16_t(r * 32767);
  }
  return out;
}

// ------------------------------------------------------------------ instruments
// Warm detuned supersaw pad (strings section).
void pad(Stereo& s, float t0, float dur, const std::vector<int>& notes, float amp, float cutoff,
         float attack = 1.f, float release = 1.6f) {
  const float det[5] = {0.f, -.11f, .11f, -.21f, .19f};
  const float pans[5] = {0.f, -.6f, .6f, -.9f, .9f};
  size_t a = size_t(t0 * SR), total = size_t((dur + release) * SR);
  for (size_t v = 0; v < notes.size(); v++) {
    for (int d = 0; d < 5; d++) {
      float f = midiHz(notes[v] + det[d]), ph = std::fmod(v * .37f + d * .19f, 1.f), dt = f / SR;
      SVF flt; float fc = 0, relK = std::exp(-3.f / release / SR), rel = 1.f;
      for (size_t i = 0; i < total; i++) {
        float t = float(i) / SR;
        if ((i & 31) == 0) fc = SVF::coef(cutoff * (0.8f + 0.25f * std::sin(t * 0.7f + v)));
        float env = t < attack ? smooth(t / attack) : (t < dur ? 1.f : (rel *= relK));
        float x = 2.f * ph - 1.f - polyblep(ph, dt);
        ph += dt; if (ph >= 1.f) ph -= 1.f;
        flt.runF(x, fc, 1.1f);
        s.add(a + i, flt.low * env * amp * .07f, pans[d] * .7f);
      }
    }
  }
}

// Short bowed/staccato string note (ostinato).
void stacc(Stereo& s, float t0, int note, float amp, float len = .16f, float pan = 0, float cutoff = 2200) {
  const float det[3] = {0.f, -.08f, .08f};
  size_t a = size_t(t0 * SR), total = size_t((len + .25f) * SR);
  for (int d = 0; d < 3; d++) {
    float f = midiHz(note + det[d]), ph = d * .3f, dt = f / SR; SVF flt; float fcS = 0;
    float ev = 1; const float kA = std::exp(-4.f / SR), kR = std::exp(-25.f / SR);
    for (size_t i = 0; i < total; i++) {
      float t = float(i) / SR;
      ev *= t < len ? kA : kR;
      float env = std::min(1.f, t / .006f) * ev;
      float x = 2.f * ph - 1.f - polyblep(ph, dt); ph += dt; if (ph >= 1) ph -= 1;
      if ((i & 15) == 0) fcS = SVF::coef(cutoff * (0.5f + env));
      flt.runF(x, fcS, .9f);
      s.add(a + i, flt.low * env * amp * .12f, pan + (d - 1) * .3f);
    }
  }
}

// Karplus-Strong plucked string - our "inanga" (Rwandan trough zither) voice.
void pluck(Stereo& s, float t0, int note, float amp, float pan = 0, float decay = .9965f, float bright = .5f) {
  float f = midiHz(note);
  size_t p = size_t(SR / f); std::vector<float> buf(p);
  Noise nz; nz.s = 1234 + note * 77; OnePole lp;
  for (auto& b : buf) b = lp.lp(nz(), 1500.f + bright * 6000.f);
  size_t a = size_t(t0 * SR), total = size_t(3.5f * SR), k = 0;
  float prev = 0, bc = 1, bs = 0, env = .25f;
  const float w = 2 * PI * f / SR, cw = std::cos(w), sw = std::sin(w), dk = std::exp(-3.f / SR);
  for (size_t i = 0; i < total; i++) {
    float y = buf[k]; float avg = (y + prev) * .5f * decay; prev = y; buf[k] = avg;
    if (++k >= p) k = 0;
    float nc = bc * cw - bs * sw; bs = bc * sw + bs * cw; bc = nc; env *= dk;
    s.add(a + i, (y + bs * env) * amp * .5f, pan);
  }
}

// Big membrane drum (ingoma / taiko-like) with pitch drop and skin slap.
void drum(Stereo& s, float t0, float pitch, float amp, float decay = .55f, float slap = .5f, float pan = 0) {
  size_t a = size_t(t0 * SR), total = size_t((decay * 2.3f + .1f) * SR);
  float ph = 0; Noise nz; nz.s = uint32_t(pitch * 1000 + t0 * 50); SVF flt; const float fcD = SVF::coef(900.f + pitch * 4);
  float pe = 1; const float kp = std::exp(-38.f / SR);
  float e1 = 1, e2 = 1; const float k1 = std::exp(-1.f / (decay * SR)), k2 = std::exp(-1.f / (decay * .35f * SR));
  for (size_t i = 0; i < total; i++) {
    float t = float(i) / SR;
    pe *= kp;
    float f = pitch * (1.f + 1.6f * pe);
    ph += f / SR; if (ph > 1000.f) ph -= 1000.f;
    e1 *= k1; e2 *= k2;
    float body = std::sin(2 * PI * ph) * e1;
    float body2 = std::sin(2 * PI * ph * 1.59f) * e2 * .3f;
    float skin = 0;
    if (t < .12f) { flt.runF(nz(), fcD, .8f); skin = flt.band * std::exp(-t * 55.f) * slap * 1.5f; }
    s.add(a + i, std::tanh((body + body2) * 1.6f) * amp + skin * amp, pan);
  }
}

// Bright brass-like stab (filter-envelope saws).
void brass(Stereo& s, float t0, const std::vector<int>& notes, float amp, float len = .45f) {
  size_t a = size_t(t0 * SR), total = size_t((len + .6f) * SR);
  for (size_t v = 0; v < notes.size(); v++)
    for (int d = 0; d < 3; d++) {
      float f = midiHz(notes[v] + (d - 1) * .07f), ph = d * .21f, dt = f / SR; SVF flt; float fcB = 0;
      for (size_t i = 0; i < total; i++) {
        float t = float(i) / SR;
        float env = std::min(1.f, t / .03f) * (t < len ? 1.f - .3f * t / len : .7f * std::exp(-(t - len) * 6.f));
        float x = 2.f * ph - 1.f - polyblep(ph, dt); ph += dt; if (ph >= 1) ph -= 1;
        if ((i & 15) == 0) fcB = SVF::coef(400.f + 3200.f * std::exp(-t * 5.f) * env);
        flt.runF(x, fcB, .6f);
        s.add(a + i, flt.low * env * amp * .1f, (v % 2 ? .35f : -.35f) + (d - 1) * .2f);
      }
    }
}

// Formant-filtered choir "aah" with vibrato.
void choir(Stereo& s, float t0, float dur, const std::vector<int>& notes, float amp) {
  const float formants[3] = {750.f, 1150.f, 2800.f}, fg[3] = {1.f, .6f, .25f};
  size_t a = size_t(t0 * SR), total = size_t((dur + 1.5f) * SR);
  for (size_t v = 0; v < notes.size(); v++)
    for (int d = 0; d < 3; d++) {
      float f0 = midiHz(notes[v] + (d - 1) * .12f), ph = d * .33f; SVF fs[3];
      float fc[3] = {SVF::coef(formants[0]), SVF::coef(formants[1]), SVF::coef(formants[2])};
      for (size_t i = 0; i < total; i++) {
        float t = float(i) / SR;
        float env = t < .9f ? smooth(t / .9f) : (t < dur ? 1.f : std::exp(-(t - dur) * 2.5f));
        float f = f0 * (1.f + .006f * std::sin(2 * PI * (5.f + d * .3f) * t));
        float dt = f / SR; float x = 2.f * ph - 1.f - polyblep(ph, dt); ph += dt; if (ph >= 1) ph -= 1;
        float y = 0;
        for (int k = 0; k < 3; k++) { fs[k].runF(x, fc[k], .18f); y += fs[k].band * fg[k]; }
        s.add(a + i, y * env * amp * .05f, (d - 1) * .6f);
      }
    }
}

void subBass(Stereo& s, float t0, float dur, int note, float amp) {
  size_t a = size_t(t0 * SR), total = size_t((dur + .3f) * SR); float f = midiHz(note);
  for (size_t i = 0; i < total; i++) {
    float t = float(i) / SR;
    float env = std::min(1.f, t / .05f) * (t < dur ? 1.f : std::exp(-(t - dur) * 12.f));
    s.add(a + i, (std::sin(2 * PI * f * t) + .25f * std::sin(4 * PI * f * t)) * env * amp);
  }
}

void cymbal(Stereo& s, float t0, float amp, float len = 2.5f, bool swell = false) {
  size_t a = size_t(t0 * SR), total = size_t(len * SR); Noise nz; nz.s = uint32_t(t0 * 999 + 7);
  float hp1 = 0, hp2 = 0;
  for (size_t i = 0; i < total; i++) {
    float t = float(i) / SR;
    float x = nz(); float h = x - hp1; hp1 = x; float h2 = h - hp2 * .5f; hp2 = h;  // crude highpass
    float env = swell ? std::pow(t / len, 3.f) : std::exp(-t * 2.2f);
    s.add(a + i, h2 * env * amp * .25f, std::sin(t * 3.f) * .5f);
  }
}

void gongTone(Stereo& s, float t0, float f0, float amp, float len = 4.f) {
  const float ratios[7] = {1.f, 1.48f, 2.03f, 2.76f, 3.51f, 4.27f, 5.4f};
  const float gains[7] = {1.f, .7f, .6f, .45f, .3f, .25f, .15f};
  size_t a = size_t(t0 * SR), total = size_t(len * SR);
  for (int k = 0; k < 7; k++)
    for (size_t i = 0; i < total; i++) {
      float t = float(i) / SR;
      float env = std::min(1.f, t / .01f) * std::exp(-t * (0.8f + k * .35f));
      float wob = 1.f + .002f * std::sin(t * 4.f + k);
      s.add(a + i, std::sin(2 * PI * f0 * ratios[k] * wob * t) * env * amp * gains[k] * .3f, (k % 2 ? .3f : -.3f));
    }
}

// ------------------------------------------------------------------ music
struct Chord { std::vector<int> pad; int bass; };

Stereo musicMenu() {
  const float bpm = 66, beat = 60.f / bpm, bar = beat * 4; const int bars = 16;
  Stereo s(bar * bars + 6.f);
  std::vector<Chord> prog = {
    {{50, 57, 62, 65}, 38}, {{46, 53, 62, 65}, 34}, {{45, 53, 60, 65}, 33}, {{48, 55, 60, 64}, 36},
    {{50, 57, 62, 65}, 38}, {{46, 53, 62, 65}, 34}, {{43, 50, 58, 62}, 31}, {{45, 52, 61, 64}, 33}};
  for (int b = 0; b < bars; b++) {
    const Chord& c = prog[b % 8]; float t = b * bar;
    pad(s, t, bar, c.pad, .9f, 1300.f, 1.4f, 2.f);
    subBass(s, t, bar * .95f, c.bass, .22f);
    if (b % 4 == 0) drum(s, t, 52.f, .55f, .9f, .25f);
    if (b % 2 == 1) drum(s, t + beat * 2.5f, 60.f, .25f, .6f, .2f, .3f);
  }
  // inanga melody, enters on the second pass
  struct N { float beat; int note; };
  std::vector<std::vector<N>> mel = {
    {{0, 69}, {1.5f, 74}, {2.5f, 72}, {3, 69}}, {{0, 65}, {1, 67}, {1.5f, 69}, {3, 65}},
    {{0, 72}, {1, 69}, {2, 67}, {2.5f, 65}}, {{0, 64}, {1, 67}, {2, 64}, {3, 62}},
    {{0, 74}, {1, 77}, {2, 76}, {2.5f, 74}, {3, 69}}, {{0, 74}, {1, 72}, {1.5f, 70}, {2, 69}},
    {{0, 67}, {1, 70}, {2, 74}}, {{0, 73}, {1, 76}, {2, 69}}};
  for (int b = 0; b < bars; b++) {
    float t = b * bar;
    // gentle arpeggio throughout
    const Chord& c = prog[b % 8];
    for (int k = 0; k < 8; k++) pluck(s, t + k * beat * .5f, c.pad[k % 4] + 12, .16f, (k % 2 ? .5f : -.5f), .995f, .2f);
    if (b >= 8) for (auto& n : mel[b % 8]) pluck(s, t + n.beat * beat, n.note, .55f, -.15f, .9975f, .55f);
  }
  reverb(s, .92f, .4f, .45f, .8f);
  foldLoop(s, size_t(bar * bars * SR));
  return s;
}

Stereo musicStory() {
  const float bpm = 58, beat = 60.f / bpm, bar = beat * 4; const int bars = 8;
  Stereo s(bar * bars + 6.f);
  std::vector<Chord> prog = {{{45, 52, 57, 60, 64}, 33}, {{41, 53, 57, 60, 65}, 29},
                             {{48, 55, 60, 64}, 36},     {{43, 55, 59, 62}, 31},
                             {{45, 52, 57, 60, 64}, 33}, {{41, 53, 57, 60, 65}, 29},
                             {{43, 50, 55, 59, 62}, 31}, {{40, 52, 56, 59, 64}, 28}};
  for (int b = 0; b < bars; b++) {
    float t = b * bar; const Chord& c = prog[b];
    pad(s, t, bar, c.pad, .8f, 900.f, 1.8f, 2.4f);
    subBass(s, t, bar, c.bass, .15f);
    for (int k = 0; k < 4; k++) pluck(s, t + k * beat + (k == 3 ? beat * .5f : 0), c.pad[(k + 1) % c.pad.size()] + 12, .3f, k % 2 ? .4f : -.4f, .997f, .3f);
    if (b % 2 == 0) drum(s, t, 48.f, .3f, 1.f, .1f);
  }
  choir(s, bar * 4, bar * 4, {69, 72, 76}, .6f);
  reverb(s, .95f, .5f, .5f, .75f);
  foldLoop(s, size_t(bar * bars * SR));
  return s;
}

// Low "Reese" bass: two detuned saws through a slowly moving lowpass.
void reese(Stereo& s, float t0, float dur, int note, float amp, float cut0, float cut1) {
  size_t a = size_t(t0 * SR), total = size_t((dur + .1f) * SR);
  float f = midiHz(note), p1 = 0, p2 = .5f, dt1 = f * 1.006f / SR, dt2 = f * .994f / SR; SVF flt; float fc = 0;
  for (size_t i = 0; i < total; i++) {
    float t = float(i) / SR, u = t / dur;
    float env = std::min(1.f, t / .02f) * (t < dur ? 1.f : std::exp(-(t - dur) * 40.f));
    float x = (2 * p1 - 1 - polyblep(p1, dt1)) + (2 * p2 - 1 - polyblep(p2, dt2));
    p1 += dt1; if (p1 >= 1) p1 -= 1; p2 += dt2; if (p2 >= 1) p2 -= 1;
    if ((i & 31) == 0) fc = SVF::coef(lerp(cut0, cut1, std::sin(u * PI)));
    flt.runF(x, fc, .7f);
    s.add(a + i, std::tanh(flt.low * 1.4f) * env * amp * .35f, std::sin(t * 1.3f) * .25f);
  }
}
// Cinematic "braam": huge low brass cluster with a filter swell.
void braam(Stereo& s, float t0, float dur, int root, float amp) {
  for (int n : {root - 12, root, root + 7, root + 12})
    for (int d = 0; d < 3; d++) {
      size_t a = size_t(t0 * SR), total = size_t((dur + .8f) * SR);
      float f = midiHz(n + (d - 1) * .09f), ph = d * .3f, dt = f / SR; SVF flt; float fc = 0;
      for (size_t i = 0; i < total; i++) {
        float t = float(i) / SR, u = clampf(t / dur, 0, 1);
        float env = smooth(t / .25f) * (t < dur ? 1.f : std::exp(-(t - dur) * 5.f));
        float x = 2 * ph - 1 - polyblep(ph, dt); ph += dt; if (ph >= 1) ph -= 1;
        if ((i & 31) == 0) fc = SVF::coef(250.f + 2200.f * std::sin(u * PI) * (1 - u * .4f));
        flt.runF(x, fc, .5f);
        s.add(a + i, std::tanh(flt.low * 2.2f) * env * amp * .07f, (d - 1) * .5f);
      }
    }
}
// 808-style sub drop / pulse.
void sub808(Stereo& s, float t0, float len, int note, float amp) {
  size_t a = size_t(t0 * SR), total = size_t(len * SR); float f = midiHz(note), ph = 0;
  for (size_t i = 0; i < total; i++) {
    float t = float(i) / SR;
    ph += f * (1.f + .9f * std::exp(-t * 30.f)) / SR;
    float env = std::min(1.f, t / .004f) * std::exp(-t / (len * .45f));
    s.add(a + i, std::tanh(std::sin(2 * PI * ph) * 1.8f) * env * amp);
  }
}
void tick(Stereo& s, float t0, float amp, float pan) {
  size_t a = size_t(t0 * SR); Noise nz; nz.s = uint32_t(t0 * 1000) + 3; float hp = 0;
  for (size_t i = 0; i < size_t(.03f * SR); i++) { float t = float(i) / SR; float x = nz(); float h = x - hp; hp = x; s.add(a + i, (h * .6f + std::sin(2 * PI * 3800 * t) * .4f) * std::exp(-t * 260) * amp, pan); }
}
void riser(Stereo& s, float t0, float len, float amp) {
  size_t a = size_t(t0 * SR), total = size_t(len * SR); Noise nz; nz.s = 77; SVF f; float ph = 0;
  for (size_t i = 0; i < total; i++) {
    float u = float(i) / total; f.run(nz(), 300 + 6000 * u * u, .4f); ph += (200 + 900 * u * u) / SR;
    s.add(a + i, (f.band * .8f + std::sin(2 * PI * ph) * .15f) * u * u * amp, std::sin(u * 20) * .5f);
  }
}

// Dark, suspenseful battle music: sub-bass pulses, Reese bass, braams, ticking clock,
// ingoma/taiko hits, low string ostinato, dark choir and risers. Each act has its own key, tempo and groove.
Stereo musicBattle(bool boss, float bpm, int tr, int variant) {
  const float beat = 60.f / bpm, bar = beat * 4, sx = beat / 4; const int bars = 16;
  Stereo s(bar * bars + 6.f);
  const int root = 38 + tr;   // D2 based
  const int progs[3][8] = {{0, 0, -4, -2, 0, 0, 1, -1}, {0, 3, -2, -4, 0, 1, -2, -1}, {0, -4, 0, 1, 0, -4, -2, -1}};
  const int* prog = boss ? progs[2] : progs[variant % 3];
  const char* kicks[3] = {"X.....X...X.....", "X..X......X..X..", "X.....X.X...X..."};
  const char* kick = boss ? "X..X..X.X..X..X." : kicks[variant % 3];
  for (int b = 0; b < bars; b++) {
    float t = b * bar; int r = root + prog[b % 8];
    bool intro = b < 2, drop = b >= 4;
    reese(s, t, bar, r, intro ? .6f : 1.f, 120.f, boss ? 900.f : 650.f);
    if (b % 2 == 0 && !intro) braam(s, t, bar * 1.6f, r + 12, boss ? 1.2f : 1.f);
    for (int k = 0; k < 16; k++) {
      float tk = t + k * sx;
      if (kick[k] == 'X' && !intro) { sub808(s, tk, .7f, r, .9f); drum(s, tk, 48.f, .7f, .5f, .4f); }
      if (k % 2 == 0) tick(s, tk, (k % 4 == 0 ? .28f : .16f) * (drop ? 1.f : .6f), k % 4 == 0 ? .5f : -.5f);
      if (drop && (k == 4 || k == 12)) drum(s, tk, 95.f, .55f, .3f, .9f, .2f);
      if (drop && b >= 8 && variant % 2 == 1 && (k == 7 || k == 15)) drum(s, tk, 180.f, .25f, .12f, 1.f, -.4f);
      if (drop) { const int pat[16] = {0, 0, 12, 0, 0, 7, 0, 12, 0, 0, 12, 0, 3, 0, 7, 0}; if (k % 2 == 0 || boss) stacc(s, tk, r + 12 + pat[k], .55f, sx * .8f, k % 4 == 0 ? -.3f : .3f, 1400); }
    }
    choir(s, t, bar, {r + 24, r + 27 + (b % 2), r + 31}, boss ? .5f : .32f);
    if (b % 4 == 3) riser(s, t + bar * .5f, bar * .5f, .5f);
    if (b % 8 == 0) cymbal(s, t, .6f);
    if (b >= 8 && b % 2 == 1)   // lonely high piano-like notes for suspense
      for (int k = 0; k < 3; k++) pluck(s, t + k * beat * 1.33f, r + 36 + (k == 1 ? 3 : k == 2 ? 7 : 0), .22f, (k - 1) * .5f, .998f, .2f);
  }
  reverb(s, .85f, .45f, .3f, .9f);
  foldLoop(s, size_t(bar * bars * SR));
  return s;
}

// Backing track for the Ingoma rhythm game: the player plays the drums on top.
Stereo musicRhythm(int act) {
  const float bpm = rhythmBpm(act), beat = 60.f / bpm, bar = beat * 4; const int bars = kRhythmBars;
  Stereo s(bar * bars + 5.f);
  int tr = (act * 5) % 12 - 3;
  std::vector<Chord> prog = {{{50, 57, 62, 66}, 38}, {{47, 54, 59, 62}, 35}, {{43, 50, 55, 59}, 31}, {{45, 52, 57, 61}, 33}};
  for (auto& c : prog) { for (auto& n : c.pad) n += tr; c.bass += tr; }
  Noise nz; nz.s = 4242;
  for (int b = 0; b < bars; b++) {
    float t = b * bar; const Chord& c = prog[b % 4];
    pad(s, t, bar, c.pad, .55f, 1800.f, .2f, .6f);
    for (int k = 0; k < 4; k++) stacc(s, t + k * beat, c.bass + 12, .55f, beat * .4f, 0, 900);
    for (int k = 0; k < 8; k++) {  // shaker (umunyege) on every eighth note
      size_t a = size_t((t + k * beat * .5f) * SR);
      for (size_t i = 0; i < size_t(.06f * SR); i++) {
        float tt = float(i) / SR; float x = nz(); s.add(a + i, x * std::exp(-tt * 70.f) * (k % 2 ? .05f : .09f), k % 2 ? .4f : -.4f);
      }
    }
    if (b >= 4) for (int k = 0; k < 8; k++) pluck(s, t + k * beat * .5f, c.pad[(k * 3) % 4] + 12, .2f, (k % 2 ? .5f : -.5f), .995f, .5f);
    if (b == 0) drum(s, t, 50.f, .6f, .8f, .4f);  // count-in
  }
  reverb(s, .85f, .4f, .3f, .9f);
  return s;
}

// ------------------------------------------------------------------ sound effects
// Air whoosh: two band-passed noise layers sweeping past the listener (Doppler-like envelope).
Stereo whoosh(float len, float f0, float f1, float amp, uint32_t seed) {
  Stereo s(len + .15f); Noise nz; nz.s = seed; SVF a, b; OnePole lp;
  for (size_t i = 0; i < size_t(len * SR); i++) {
    float t = float(i) / (len * SR);
    float sweep = std::sin(t * PI);
    float x = lp.lp(nz(), 9000.f);
    a.run(x, f0 + (f1 - f0) * sweep, .35f);
    b.run(x, (f0 + (f1 - f0) * sweep) * 2.3f, .6f);
    float env = std::pow(sweep, 2.2f) * (t < .6f ? 1.f : 1.f - (t - .6f) * 1.2f);
    s.add(i, (a.band * .9f + b.band * .35f) * env * amp * 1.3f, (t - .5f) * 1.2f);
  }
  return s;
}

// Realistic body hit: transient click + "smack" + low body thud + flesh/cloth layer (+ bone crunch for heavy).
Stereo hit(bool heavy, uint32_t seed = 7) {
  Stereo s(heavy ? 1.3f : .7f); Noise nz; nz.s = seed; SVF smack, flesh, crunch; float ph = 0;
  const float bodyHi = heavy ? 120.f : 150.f, bodyLo = heavy ? 38.f : 55.f;
  for (size_t i = 0; i < size_t((heavy ? .6f : .32f) * SR); i++) {
    float t = float(i) / SR, n = nz();
    float click = n * std::exp(-t * 900.f) * .9f;
    smack.run(n, heavy ? 1500.f : 2100.f, .55f);
    float sm = smack.band * std::exp(-t * (heavy ? 32.f : 45.f)) * 1.6f;
    ph += (bodyLo + (bodyHi - bodyLo) * std::exp(-t * 28.f)) / SR;
    float body = std::sin(2 * PI * ph) * std::exp(-t * (heavy ? 9.f : 17.f)) * (heavy ? 1.5f : 1.1f);
    flesh.run(n, 420.f, .8f);
    float fl = flesh.low * std::exp(-t * 22.f) * 1.4f;
    float cr = 0;
    if (heavy) { crunch.run(n, 3200.f, .3f); cr = crunch.band * std::exp(-t * 18.f) * (nz() > .55f ? 1.4f : .2f); }
    s.add(i, std::tanh((click + sm + body + fl + cr) * (heavy ? 1.9f : 1.5f)) * .85f, n * .05f);
  }
  reverb(s, heavy ? .55f : .3f, .65f, heavy ? .16f : .08f);
  return s;
}

// Steel-on-steel clash: sharp transient and inharmonic ringing partials with beating.
Stereo clang(uint32_t seed, float base) {
  Stereo s(1.6f); Noise nz; nz.s = seed;
  const float ratios[6] = {1.f, 2.76f, 5.40f, 8.93f, 3.19f, 13.3f};
  const float decays[6] = {1.1f, .7f, .45f, .3f, .6f, .15f};
  for (int k = 0; k < 6; k++)
    for (size_t i = 0; i < s.n(); i++) {
      float t = float(i) / SR;
      float f = base * ratios[k] * (1.f + .0015f * std::sin(t * 9.f + k));
      s.add(i, std::sin(2 * PI * f * t) * std::exp(-t / decays[k] * 2.f) * (.5f / (1 + k * .5f)), (k % 2 ? .35f : -.35f));
    }
  SVF hp;
  for (size_t i = 0; i < size_t(.03f * SR); i++) { float t = float(i) / SR; hp.run(nz(), 5000, .4f); s.add(i, hp.high * std::exp(-t * 200) * 1.2f); }
  reverb(s, .7f, .3f, .3f);
  return s;
}

Stereo blockSfx() { return clang(5, 610.f); }

// Blade cutting: fast high swish + short ring + flesh thud.
Stereo slashSfx(uint32_t seed) {
  Stereo s = whoosh(.16f, 2500, 7000, .8f, seed);
  Stereo h = hit(false, seed + 3);
  for (size_t i = 0; i < h.n(); i++) { size_t j = i + size_t(.06f * SR); if (j < s.n()) { s.L[j] += h.L[i] * .9f; s.R[j] += h.R[i] * .9f; } else { s.L.push_back(h.L[i] * .9f); s.R.push_back(h.R[i] * .9f); } }
  for (size_t i = 0; i < size_t(.4f * SR) && i < s.n(); i++) { float t = float(i) / SR; s.add(i, std::sin(2 * PI * 3400 * t) * std::exp(-t * 14) * .08f); }
  return s;
}

Stereo thump(float len, float f0, float amp) {
  Stereo s(len); Noise nz; SVF flt; float ph = 0;
  for (size_t i = 0; i < s.n(); i++) {
    float t = float(i) / SR; ph += (f0 + f0 * 1.5f * std::exp(-t * 40)) / SR;
    flt.run(nz(), 600.f, .7f);
    s.add(i, (std::sin(2 * PI * ph) * std::exp(-t * 12.f) + flt.low * std::exp(-t * 20.f) * 1.5f) * amp);
  }
  return s;
}

Stereo koSfx() {
  Stereo s(5.f);
  drum(s, 0, 42.f, 1.f, 1.2f, .6f);
  gongTone(s, .02f, 98.f, .9f, 4.5f);
  cymbal(s, 0, .5f, 3.f);
  reverb(s, .9f, .4f, .4f);
  return s;
}

Stereo gongSfx() {
  Stereo s(3.f);
  drum(s, 0, 55.f, .9f, .6f, .6f);
  drum(s, .14f, 70.f, .7f, .4f, .6f);
  gongTone(s, .14f, 165.f, .6f, 2.6f);
  reverb(s, .8f, .4f, .35f);
  return s;
}

Stereo chargeSfx() {
  Stereo s(1.f); Noise nz; float ph = 0; SVF flt;
  for (size_t i = 0; i < s.n(); i++) {
    float t = float(i) / s.n(); float f = 120.f + 600.f * t * t; ph += f / SR;
    float x = 2.f * std::fmod(ph, 1.f) - 1.f;
    flt.run(x + nz() * .3f * t, 400.f + 4000.f * t, .4f);
    s.add(i, flt.low * smooth(t * 3) * (1 - smooth((t - .85f) * 6.6f)) * .6f, std::sin(t * 30) * .4f);
  }
  reverb(s, .6f, .3f, .3f);
  return s;
}

// Thunder ("inkuba") blast.
Stereo blastSfx() {
  Stereo s(3.f); Noise nz; nz.s = 31337; SVF flt, crack; float ph = 0, rumble = 0;
  for (size_t i = 0; i < size_t(2.5f * SR); i++) {
    float t = float(i) / SR;
    ph += (30.f + 90.f * std::exp(-t * 6)) / SR;
    flt.run(nz(), 200.f + 3000.f * std::exp(-t * 4.f), .5f);
    if (nz() > .995f - .01f * std::exp(-t * 3)) rumble = 1.f; rumble *= .9985f;
    crack.run(nz() * rumble, 1800.f, .3f);
    float y = flt.low * std::exp(-t * 1.6f) * 1.2f + std::sin(2 * PI * ph) * std::exp(-t * 3.f) * .9f + crack.band * std::exp(-t * 2.f) * .6f;
    s.add(i, y, nz() * .3f);
  }
  reverb(s, .9f, .35f, .35f);
  return s;
}

Stereo uiMove() {
  Stereo s(.12f);
  for (size_t i = 0; i < s.n(); i++) { float t = float(i) / SR; s.add(i, std::sin(2 * PI * 1760 * t) * std::exp(-t * 70) * .5f + std::sin(2 * PI * 880 * t) * std::exp(-t * 50) * .3f); }
  return s;
}
Stereo uiSelect() {
  Stereo s(1.8f);
  pluck(s, 0, 69, .8f, -.3f, .996f, .7f); pluck(s, .04f, 76, .7f, .3f, .996f, .7f); pluck(s, .08f, 81, .5f, 0, .996f, .7f);
  reverb(s, .8f, .4f, .35f);
  return s;
}
Stereo typeSfx() {
  Stereo s(.04f); Noise nz;
  for (size_t i = 0; i < s.n(); i++) { float t = float(i) / SR; s.add(i, nz() * std::exp(-t * 400) * .3f + std::sin(2 * PI * 2400 * t) * std::exp(-t * 200) * .15f); }
  return s;
}
Stereo teleportSfx() {
  Stereo s(1.2f); Noise nz; SVF flt; float ph = 0;
  for (size_t i = 0; i < s.n(); i++) {
    float t = float(i) / s.n(); ph += (300.f - 220.f * t) / SR;
    flt.run(nz(), 300 + 2500 * t * t, .3f);
    float env = t < .7f ? std::pow(t / .7f, 2.f) : std::exp(-(t - .7f) * 20);
    s.add(i, (flt.band + std::sin(2 * PI * ph) * .5f) * env, std::sin(t * 20) * .7f);
  }
  reverb(s, .85f, .3f, .4f);
  return s;
}
Stereo windLoop() {
  const float len = 16.f, tail = 2.f; Stereo s(len + tail); Noise a, b; b.s = 777; SVF fL, fR;
  for (size_t i = 0; i < s.n(); i++) {
    float t = float(i) / SR;
    float m = .5f + .3f * std::sin(t * 2 * PI / 8.f) + .2f * std::sin(t * 2 * PI / 3.2f);
    fL.run(a(), 250 + 500 * m, .6f); fR.run(b(), 260 + 480 * (1 - m * .5f), .6f);
    s.L[i] += fL.band * (.4f + .5f * m); s.R[i] += fR.band * (.4f + .5f * (1 - m * .3f));
  }
  // crossfade tail into head for a seamless loop
  size_t L = size_t(len * SR), T = size_t(tail * SR);
  for (size_t i = 0; i < T; i++) {
    float w = float(i) / T;
    s.L[i] = s.L[i] * w + s.L[L + i] * (1 - w); s.R[i] = s.R[i] * w + s.R[L + i] * (1 - w);
  }
  s.L.resize(L); s.R.resize(L);
  return s;
}
Stereo victorySting() {
  Stereo s(6.f);
  drum(s, 0, 50, 1, .8f, .5f); drum(s, .23f, 56, .7f, .5f, .5f); drum(s, .46f, 50, 1, 1.f, .5f);
  brass(s, .46f, {50, 57, 62, 66, 69}, 1.f, 1.8f);
  pad(s, .46f, 2.5f, {62, 66, 69, 74}, 1.f, 2200.f, .2f, 2.f);
  pluck(s, .46f, 74, .6f); pluck(s, .7f, 78, .6f); pluck(s, .94f, 81, .6f); pluck(s, 1.18f, 86, .6f);
  cymbal(s, .46f, .7f, 3.f);
  reverb(s, .9f, .4f, .4f);
  return s;
}
Stereo defeatSting() {
  Stereo s(6.f);
  pad(s, 0, 2.5f, {38, 45, 50, 53}, 1.f, 700.f, .4f, 2.5f);
  choir(s, .3f, 2.f, {62, 65}, .8f);
  gongTone(s, 0, 73.f, .8f, 5.f);
  reverb(s, .95f, .5f, .5f);
  return s;
}


inline float trnd(float lo, float hi) { thread_local std::mt19937 g{12345}; return std::uniform_real_distribution<float>(lo, hi)(g); }
// ------------------------------------------------------------------ magic & combat effects
Stereo partials(float len, std::initializer_list<float> freqs, float decay, float amp, float noiseAmt, uint32_t seed) {
  Stereo s(len); Noise nz; nz.s = seed; int k = 0;
  for (float f : freqs) {
    float d = decay * (1.f + .3f * (k % 3)), pan = (k % 2 ? .4f : -.4f); float ph = 0; k++;
    for (size_t i = 0; i < s.n(); i++) { float t = float(i) / SR; ph += f / SR; s.add(i, std::sin(2 * PI * ph) * std::exp(-t / d) * amp / k, pan); }
  }
  for (size_t i = 0; i < size_t(.05f * SR) && i < s.n(); i++) { float t = float(i) / SR; s.add(i, nz() * std::exp(-t * 120) * noiseAmt); }
  return s;
}
Stereo shatterSfx() {
  Stereo s = partials(1.4f, {2210, 3170, 4420, 5830, 7110, 2950}, .25f, .6f, .9f, 77);
  Noise nz; nz.s = 91;
  for (int g = 0; g < 14; g++) { size_t a = size_t(trnd(0, .5f) * SR); for (size_t i = 0; i < size_t(.03f * SR); i++) s.add(a + i, nz() * std::exp(-float(i) / SR * 150) * .4f, trnd(-.8f, .8f)); }
  reverb(s, .7f, .3f, .35f);
  return s;
}
Stereo roarSfx() {
  Stereo s(1.3f); Noise nz; SVF f1, f2; float ph = 0;
  for (size_t i = 0; i < s.n(); i++) {
    float t = float(i) / s.n(); float f = 70.f + 40.f * std::sin(t * PI) + 8.f * std::sin(t * 90.f);
    ph += f / SR; float x = 2.f * std::fmod(ph, 1.f) - 1.f + nz() * .5f;
    f1.run(x, 500, .3f); f2.run(x, 1100, .4f);
    s.add(i, std::tanh((f1.band + f2.band * .6f) * 2.f) * std::sin(t * PI) * .8f);
  }
  reverb(s, .6f, .5f, .2f);
  return s;
}
Stereo crackleSfx() {  // fire
  Stereo s(1.2f); Noise nz; SVF f; float pop = 0;
  for (size_t i = 0; i < s.n(); i++) {
    float t = float(i) / s.n();
    f.run(nz(), 600 + 2500 * t * (1 - t), .5f);
    if (nz() > .996f) pop = 1; pop *= .992f;
    s.add(i, (f.low * .8f + nz() * pop * .5f) * std::sin(t * PI), nz() * .2f);
  }
  reverb(s, .6f, .4f, .25f);
  return s;
}
Stereo iceSfx() {
  Stereo s = whoosh(.8f, 1500, 5000, .7f, 55);
  for (int k = 0; k < 7; k++) {
    float f = 1800.f * std::pow(1.5f, float(k % 4)) * (1 + k * .07f); size_t a = size_t(k * .05f * SR);
    for (size_t i = 0; i < size_t(.6f * SR); i++) { float t = float(i) / SR; s.add(a + i, std::sin(2 * PI * f * t) * std::exp(-t * 7.f) * .18f, k % 2 ? .5f : -.5f); }
  }
  reverb(s, .8f, .2f, .4f);
  return s;
}
Stereo poisonSfx() {
  Stereo s(1.f); Noise nz; SVF f;
  for (int b = 0; b < 12; b++) {
    float f0 = trnd(250, 700); size_t a = size_t(trnd(0, .7f) * SR); float ph = 0;
    for (size_t i = 0; i < size_t(.07f * SR); i++) { float t = float(i) / SR; ph += f0 * (1 + t * 12) / SR; s.add(a + i, std::sin(2 * PI * ph) * std::exp(-t * 40) * .3f, trnd(-.5f, .5f)); }
  }
  for (size_t i = 0; i < s.n(); i++) { float t = float(i) / s.n(); f.run(nz(), 5000, .5f); s.add(i, f.high * .08f * std::sin(t * PI)); }
  reverb(s, .5f, .4f, .2f);
  return s;
}
Stereo voidSfx() {
  Stereo s(1.4f); float ph = 0, ph2 = 0;
  for (size_t i = 0; i < s.n(); i++) {
    float t = float(i) / s.n(); ph += (90.f - 40.f * t) / SR; ph2 += (93.f - 41.f * t) / SR;
    float env = t < .7f ? std::pow(t / .7f, 2.f) : std::exp(-(t - .7f) * 12.f);
    s.L[i] += std::sin(2 * PI * ph) * env * .7f + std::sin(2 * PI * ph * 3.01f) * env * .2f;
    s.R[i] += std::sin(2 * PI * ph2) * env * .7f + std::sin(2 * PI * ph2 * 2.99f) * env * .2f;
  }
  reverb(s, .9f, .3f, .45f);
  return s;
}
Stereo chimeSfx(std::initializer_list<int> notes, float step, float len, float bright) {
  Stereo s(len); int k = 0;
  for (int n : notes) { pluck(s, k * step, n, .6f, (k % 2 ? .5f : -.5f), .9975f, bright); k++; }
  reverb(s, .9f, .3f, .45f);
  return s;
}
Stereo slowSfx() {
  Stereo s(1.6f); Noise nz; SVF f; float ph = 0;
  for (size_t i = 0; i < s.n(); i++) {
    float t = float(i) / s.n(); ph += (220.f * std::pow(.25f, t)) / SR;
    f.run(nz(), 3000 * (1 - t) + 200, .4f);
    s.add(i, (std::sin(2 * PI * ph) * .6f + f.band * .4f) * std::sin(t * PI), std::sin(t * 6) * .5f);
  }
  reverb(s, .9f, .3f, .5f);
  return s;
}
Stereo rockSfx() {
  Stereo s = thump(.7f, 40, 1.f); Noise nz; SVF f;
  for (size_t i = 0; i < size_t(.5f * SR); i++) { float t = float(i) / SR; f.run(nz(), 1200, .6f); s.add(i, f.band * std::exp(-t * 6) * .5f * (nz() > 0 ? 1 : .3f)); }
  reverb(s, .5f, .5f, .2f);
  return s;
}
Stereo ingoma(float pitch, float decay, float slap) {
  Stereo s(decay * 3 + .5f);
  drum(s, 0, pitch, 1.f, decay, slap);
  reverb(s, .6f, .4f, .22f);
  return s;
}
Stereo rainLoop() {
  const float len = 12.f, tail = 1.5f; Stereo s(len + tail); Noise a, b; b.s = 999; SVF fl, fr;
  for (size_t i = 0; i < s.n(); i++) {
    fl.run(a(), 3500, .7f); fr.run(b(), 3800, .7f);
    s.L[i] += fl.band * .35f; s.R[i] += fr.band * .35f;
  }
  for (int d = 0; d < 900; d++) {  // individual drops
    size_t at = size_t(trnd(0, len + tail - .05f) * SR); float f = trnd(2000, 6000); float pan = trnd(-1, 1);
    for (size_t i = 0; i < size_t(.02f * SR); i++) { float t = float(i) / SR; s.add(at + i, std::sin(2 * PI * f * t) * std::exp(-t * 300) * .12f, pan); }
  }
  size_t L = size_t(len * SR), T = size_t(tail * SR);
  for (size_t i = 0; i < T; i++) { float w = float(i) / T; s.L[i] = s.L[i] * w + s.L[L + i] * (1 - w); s.R[i] = s.R[i] * w + s.R[L + i] * (1 - w); }
  s.L.resize(L); s.R.resize(L);
  return s;
}


// ------------------------------------------------------------------ location ambiences
// Loops are rendered with a tail and cross-faded so they repeat seamlessly.
Stereo loopify(Stereo s, float len) {
  size_t L = size_t(len * SR), T = s.n() - L;
  for (size_t i = 0; i < T; i++) { float w = float(i) / T; s.L[i] = s.L[i] * w + s.L[L + i] * (1 - w); s.R[i] = s.R[i] * w + s.R[L + i] * (1 - w); }
  s.L.resize(L); s.R.resize(L);
  return s;
}
void cricket(Stereo& s, float t0, float f, float amp, float pan, int chirps) {
  for (int c = 0; c < chirps; c++) {
    size_t a = size_t((t0 + c * .055f) * SR);
    for (size_t i = 0; i < size_t(.035f * SR); i++) {
      float t = float(i) / SR; float env = std::sin(t / .035f * PI);
      s.add(a + i, std::sin(2 * PI * f * t) * (.6f + .4f * std::sin(2 * PI * 90 * t)) * env * amp, pan);
    }
  }
}
void frogCall(Stereo& s, float t0, float f, float amp, float pan) {
  SVF fm; Noise nz;
  for (int p = 0; p < 3; p++) {
    size_t a = size_t((t0 + p * .09f) * SR); float ph = 0;
    for (size_t i = 0; i < size_t(.07f * SR); i++) {
      float t = float(i) / SR; ph += f * (1 + .2f * t / .07f) / SR;
      float x = 2 * std::fmod(ph, 1.f) - 1 + nz() * .2f; fm.run(x, 700, .4f);
      s.add(a + i, fm.band * std::sin(t / .07f * PI) * amp, pan);
    }
  }
}
void hoot(Stereo& s, float t0, float amp) {
  float notes[3][2] = {{0, .35f}, {.5f, .25f}, {.85f, .5f}};
  for (auto& n : notes) {
    size_t a = size_t((t0 + n[0]) * SR);
    for (size_t i = 0; i < size_t(n[1] * SR); i++) {
      float t = float(i) / SR, u = t / n[1];
      float f = 390.f * (1 - .06f * u);
      s.add(a + i, (std::sin(2 * PI * f * t) + .2f * std::sin(4 * PI * f * t)) * std::sin(u * PI) * amp, -.6f);
    }
  }
}
void birdChirp(Stereo& s, float t0, float amp, float pan) {
  for (int c = 0; c < 4; c++) {
    size_t a = size_t((t0 + c * .13f) * SR); float ph = 0; float f0 = trnd(2600, 3600);
    for (size_t i = 0; i < size_t(.09f * SR); i++) {
      float t = float(i) / SR, u = t / .09f; ph += (f0 + 1600 * std::sin(u * PI) - 600 * u) / SR;
      s.add(a + i, std::sin(2 * PI * ph) * std::sin(u * PI) * amp, pan);
    }
  }
}
Stereo ambForest() {
  const float len = 24.f; Stereo s(len + 2.f); Noise nz; SVF lv;
  for (size_t i = 0; i < s.n(); i++) { float t = float(i) / SR; lv.run(nz(), 900, .7f); s.add(i, lv.band * (.04f + .03f * std::sin(t * .4f)), std::sin(t * .3f) * .6f); }
  for (int k = 0; k < 140; k++) cricket(s, trnd(0, len), trnd(4200, 5200), trnd(.02f, .05f), trnd(-1, 1), int(trnd(2, 5)));
  for (int k = 0; k < 18; k++) frogCall(s, trnd(0, len), trnd(160, 260), trnd(.05f, .1f), trnd(-1, 1));
  hoot(s, 6.f, .08f); hoot(s, 17.f, .06f);
  reverb(s, .8f, .5f, .3f, .9f);
  return loopify(std::move(s), len);
}
Stereo ambLake() {
  const float len = 20.f; Stereo s(len + 2.f); Noise a, b; b.s = 31; SVF wl, wr, br;
  for (size_t i = 0; i < s.n(); i++) {
    float t = float(i) / SR;
    float swell = .5f + .5f * std::sin(t * 2 * PI / 3.7f) * std::sin(t * 2 * PI / 9.1f + 1);
    wl.run(a(), 500 + 400 * swell, .6f); wr.run(b(), 560 + 380 * (1 - swell), .6f);
    br.run(a(), 2500, .7f);
    s.L[i] += wl.band * .18f * swell + br.band * .025f; s.R[i] += wr.band * .18f * (1 - swell * .5f) + br.band * .025f;
  }
  Noise sp; sp.s = 9;
  for (int k = 0; k < 28; k++) {   // small lapping splashes
    size_t at = size_t(trnd(0, len) * SR); SVF f; float pan = trnd(-.8f, .8f), fc = trnd(900, 1800);
    for (size_t i = 0; i < size_t(.12f * SR); i++) { float t = float(i) / SR; f.run(sp(), fc, .5f); s.add(at + i, f.band * std::exp(-t * 30) * .12f, pan); }
  }
  birdChirp(s, 5.f, .03f, .7f); birdChirp(s, 14.f, .025f, -.6f);
  reverb(s, .7f, .5f, .2f, .9f);
  return loopify(std::move(s), len);
}
Stereo ambVolcano() {
  const float len = 20.f; Stereo s(len + 2.f); Noise nz; SVF r1, r2; float pop = 0;
  for (size_t i = 0; i < s.n(); i++) {
    float t = float(i) / SR;
    float m = .6f + .4f * std::sin(t * 2 * PI / 6.3f) * std::sin(t * 2 * PI / 2.1f);
    r1.run(nz(), 55, .5f); r2.run(nz(), 140, .6f);
    if (nz() > .9993f) pop = 1; pop *= .993f;
    float crackle = nz() * pop * .25f;
    s.L[i] += (r1.low * 1.6f + r2.band * .4f) * m + crackle; s.R[i] += (r1.low * 1.6f + r2.band * .35f) * m + crackle * .7f;
  }
  reverb(s, .9f, .6f, .3f, .9f);
  return loopify(std::move(s), len);
}
Stereo ambCity() {
  const float len = 20.f; Stereo s(len + 2.f); Noise nz; SVF hum;
  for (size_t i = 0; i < s.n(); i++) { float t = float(i) / SR; hum.run(nz(), 160, .8f); s.add(i, hum.band * .12f + std::sin(2 * PI * 100 * t) * .006f); }
  for (int k = 0; k < 70; k++) cricket(s, trnd(0, len), trnd(4400, 5000), trnd(.015f, .03f), trnd(-1, 1), int(trnd(2, 4)));
  reverb(s, .8f, .5f, .25f, .9f);
  return loopify(std::move(s), len);
}
Stereo ambSavanna() {
  const float len = 20.f; Stereo s(len + 2.f); Noise nz; SVF w;
  for (size_t i = 0; i < s.n(); i++) { float t = float(i) / SR; float m = .5f + .5f * std::sin(t * 2 * PI / 7.f); w.run(nz(), 400 + 500 * m, .6f); s.add(i, w.band * .14f * (.4f + .6f * m), std::sin(t * .5f) * .5f); }
  for (int k = 0; k < 9; k++) birdChirp(s, trnd(0, len), trnd(.02f, .04f), trnd(-1, 1));
  for (int k = 0; k < 40; k++) cricket(s, trnd(0, len), trnd(5000, 6000), .01f, trnd(-1, 1), 3);
  reverb(s, .7f, .5f, .2f, .9f);
  return loopify(std::move(s), len);
}
Stereo barkSfx() {
  Stereo s(1.2f); Noise nz; SVF f1, f2;
  for (int b = 0; b < 2; b++) {
    size_t a = size_t(b * .32f * SR); float ph = 0;
    for (size_t i = 0; i < size_t(.16f * SR); i++) {
      float t = float(i) / SR, u = t / .16f; ph += (420 - 180 * u) / SR;
      float x = (2 * std::fmod(ph, 1.f) - 1) * .7f + nz() * .4f; f1.run(x, 800, .3f); f2.run(x, 1700, .4f);
      s.add(a + i, (f1.band + f2.band * .5f) * std::pow(std::sin(u * PI), .5f) * .6f, .6f);
    }
  }
  reverb(s, .9f, .5f, .5f, .6f);
  return s;
}
Stereo mooSfx() {
  Stereo s(2.6f); SVF f1, f2; float ph = 0;
  for (size_t i = 0; i < size_t(1.8f * SR); i++) {
    float t = float(i) / SR, u = t / 1.8f; ph += (150 - 35 * u + 6 * std::sin(t * 30)) / SR;
    float x = 2 * std::fmod(ph, 1.f) - 1; f1.run(x, 500 + 300 * std::sin(u * PI), .3f); f2.run(x, 1100, .5f);
    s.add(i, (f1.band + f2.band * .3f) * std::sin(u * PI) * .5f, -.5f);
  }
  reverb(s, .9f, .5f, .5f, .6f);
  return s;
}
Stereo owlSfx() { Stereo s(2.f); hoot(s, 0, .5f); reverb(s, .9f, .5f, .5f, .7f); return s; }
Stereo birdSfx() { Stereo s(1.2f); birdChirp(s, 0, .4f, .3f); reverb(s, .7f, .4f, .3f); return s; }
Stereo frogSfx() { Stereo s(.8f); frogCall(s, 0, 200, .6f, -.3f); reverb(s, .6f, .5f, .3f); return s; }
Stereo splashSfx() {
  Stereo s(1.f); Noise nz; SVF f;
  for (size_t i = 0; i < size_t(.5f * SR); i++) { float t = float(i) / SR; f.run(nz(), 1400 - 900 * t, .4f); s.add(i, f.band * std::exp(-t * 9) * .8f, .4f); }
  reverb(s, .7f, .4f, .3f);
  return s;
}

}  // namespace

// ================================================================== Audio class
Audio::~Audio() { if (worker_.joinable()) worker_.join(); }

void Audio::startGeneration() {
  worker_ = std::thread([this] {
    auto t0 = std::chrono::steady_clock::now();
    generateAll();
    if (std::getenv("IGIHU_TEST"))
      std::fprintf(stderr, "audio generated in %.2fs\n", std::chrono::duration<float>(std::chrono::steady_clock::now() - t0).count());
  });
}

void Audio::generateAll() {
  rawSfx_.resize(size_t(Sfx::COUNT));
  rawMusic_.resize(size_t(Track::COUNT));
  struct Job { std::string name; std::function<Stereo()> make; float peak, drive; std::vector<std::int16_t>* out; float weight; };
  std::vector<Job> jobs;
  auto sfx = [&](Sfx id, const char* name, std::function<Stereo()> f, float peak) { jobs.push_back({name, f, peak, 1.2f, &rawSfx_[size_t(id)].samples, 1}); };
  auto mus = [&](Track id, const char* name, std::function<Stereo()> f, float peak, float drive) { jobs.push_back({name, f, peak, drive, &rawMusic_[size_t(id)].samples, 8}); };

  // music first: the longest jobs start earliest on the pool
  mus(Track::Final, "final", [] { return musicBattle(true, 116, 0, 0); }, .86f, 1.7f);
  mus(Track::Menu, "menu", [] { return musicMenu(); }, .8f, 1.4f);
  mus(Track::Story, "story", [] { return musicStory(); }, .78f, 1.4f);
  const float bpms[5] = {96, 100, 102, 106, 110};
  const int keys[5] = {0, 2, -2, 3, -4};
  const char* bn[5] = {"battle1", "battle2", "battle3", "battle4", "battle5"};
  const char* rn[5] = {"rhythm1", "rhythm2", "rhythm3", "rhythm4", "rhythm5"};
  for (int a = 0; a < 5; a++) {
    mus(battleTrack(a), bn[a], [=] { return musicBattle(false, bpms[a], keys[a], a); }, .82f, 1.6f);
    mus(rhythmTrack(a), rn[a], [=] { return musicRhythm(a); }, .7f, 1.3f);
  }
  sfx(Sfx::LightWhoosh, "whoosh_l", [] { return whoosh(.24f, 700, 2600, 1.f, 11); }, .55f);
  sfx(Sfx::HeavyWhoosh, "whoosh_h", [] { return whoosh(.42f, 250, 1300, 1.f, 12); }, .75f);
  sfx(Sfx::HitLight, "hit_l", [] { return hit(false); }, .8f);
  sfx(Sfx::HitHeavy, "hit_h", [] { return hit(true); }, .95f);
  sfx(Sfx::Block, "block", [] { return blockSfx(); }, .7f);
  sfx(Sfx::Jump, "jump", [] { return whoosh(.2f, 400, 1800, 1.f, 13); }, .35f);
  sfx(Sfx::Land, "land", [] { return thump(.25f, 60, 1.f); }, .55f);
  sfx(Sfx::KO, "ko", [] { return koSfx(); }, .95f);
  sfx(Sfx::SpecialCharge, "charge", [] { return chargeSfx(); }, .7f);
  sfx(Sfx::SpecialBlast, "blast", [] { return blastSfx(); }, .95f);
  sfx(Sfx::UiMove, "ui_move", [] { return uiMove(); }, .4f);
  sfx(Sfx::UiSelect, "ui_select", [] { return uiSelect(); }, .6f);
  sfx(Sfx::Gong, "gong", [] { return gongSfx(); }, .9f);
  sfx(Sfx::Type, "type", [] { return typeSfx(); }, .25f);
  sfx(Sfx::Dash, "dash", [] { return whoosh(.28f, 500, 3000, 1.f, 14); }, .6f);
  sfx(Sfx::Fall, "fall", [] { return thump(.6f, 45, 1.f); }, .8f);
  sfx(Sfx::Teleport, "teleport", [] { return teleportSfx(); }, .75f);
  sfx(Sfx::Wind, "wind", [] { return windLoop(); }, .5f);
  sfx(Sfx::Victory, "victory", [] { return victorySting(); }, .9f);
  sfx(Sfx::Defeat, "defeat", [] { return defeatSting(); }, .85f);
  sfx(Sfx::Shatter, "shatter", [] { return shatterSfx(); }, .85f);
  sfx(Sfx::Roar, "roar", [] { return roarSfx(); }, .8f);
  sfx(Sfx::Parry, "parry", [] { return partials(1.2f, {1980, 3020, 4410, 2640}, .35f, .7f, .6f, 21); }, .8f);
  sfx(Sfx::Slash, "slash", [] { return slashSfx(31); }, .85f);
  sfx(Sfx::Fire, "fire", [] { return crackleSfx(); }, .8f);
  sfx(Sfx::Ice, "ice", [] { return iceSfx(); }, .75f);
  sfx(Sfx::Poison, "poison", [] { return poisonSfx(); }, .7f);
  sfx(Sfx::Void, "void", [] { return voidSfx(); }, .8f);
  sfx(Sfx::Arcane, "arcane", [] { return chimeSfx({81, 84, 88, 91, 96}, .05f, 1.8f, .9f); }, .7f);
  sfx(Sfx::Heal, "heal", [] { return chimeSfx({69, 73, 76, 81}, .12f, 2.2f, .5f); }, .65f);
  sfx(Sfx::SlowMo, "slowmo", [] { return slowSfx(); }, .8f);
  sfx(Sfx::Eruption, "eruption", [] { return blastSfx(); }, .95f);
  sfx(Sfx::Rock, "rock", [] { return rockSfx(); }, .85f);
  sfx(Sfx::DrumBig, "drum_big", [] { return ingoma(52, .55f, .5f); }, .95f);
  sfx(Sfx::DrumMid, "drum_mid", [] { return ingoma(105, .28f, .7f); }, .9f);
  sfx(Sfx::DrumHigh, "drum_high", [] { return ingoma(220, .12f, 1.f); }, .85f);
  sfx(Sfx::Rain, "rain", [] { return rainLoop(); }, .45f);
  sfx(Sfx::Gust, "gust", [] { return whoosh(1.4f, 200, 900, 1.f, 15); }, .7f);
  sfx(Sfx::AmbForest, "amb_forest", [] { return ambForest(); }, .55f);
  sfx(Sfx::AmbLake, "amb_lake", [] { return ambLake(); }, .55f);
  sfx(Sfx::AmbVolcano, "amb_volcano", [] { return ambVolcano(); }, .6f);
  sfx(Sfx::AmbCity, "amb_city", [] { return ambCity(); }, .45f);
  sfx(Sfx::AmbSavanna, "amb_savanna", [] { return ambSavanna(); }, .5f);
  sfx(Sfx::Owl, "owl", [] { return owlSfx(); }, .6f);
  sfx(Sfx::Bark, "bark", [] { return barkSfx(); }, .55f);
  sfx(Sfx::Moo, "moo", [] { return mooSfx(); }, .6f);
  sfx(Sfx::Bird, "bird", [] { return birdSfx(); }, .5f);
  sfx(Sfx::Splash, "splash", [] { return splashSfx(); }, .6f);
  sfx(Sfx::Frog, "frog", [] { return frogSfx(); }, .5f);
  sfx(Sfx::Mark, "mark", [] { return chimeSfx({88, 95, 100}, .04f, 1.4f, 1.f); }, .7f);

  // Disk cache: rendered audio is saved as raw 16-bit PCM and reloaded next time.
  const std::string dir = "cache/audio_v5/";
  std::error_code ec; std::filesystem::create_directories(dir, ec);
  float total = 0; for (auto& j : jobs) total += j.weight;
  std::atomic<float> done{0};
  std::atomic<size_t> next{0};
  auto worker = [&] {
    for (size_t i; (i = next++) < jobs.size();) {
      Job& jb = jobs[i];
      std::string path = dir + jb.name + ".pcm";
      bool loaded = false;
      if (std::ifstream in{path, std::ios::binary}) {
        uint64_t n = 0; in.read(reinterpret_cast<char*>(&n), sizeof n);
        if (n > 0 && n < 50'000'000) {
          jb.out->resize(n);
          loaded = bool(in.read(reinterpret_cast<char*>(jb.out->data()), std::streamsize(n * 2)));
        }
      }
      if (!loaded) {
        Stereo st = jb.make();
        *jb.out = master(st, jb.peak, jb.drive);
        std::ofstream out(path, std::ios::binary);
        uint64_t n = jb.out->size();
        out.write(reinterpret_cast<const char*>(&n), sizeof n);
        out.write(reinterpret_cast<const char*>(jb.out->data()), std::streamsize(n * 2));
      }
      float d = done.load(); while (!done.compare_exchange_weak(d, d + jb.weight)) {}
      progress_ = done.load() / total;
    }
  };
  unsigned nThreads = std::max(2u, std::min(16u, std::thread::hardware_concurrency()));
  std::vector<std::thread> pool;
  for (unsigned t = 0; t < nThreads; t++) pool.emplace_back(worker);
  for (auto& t : pool) t.join();
  progress_ = 1.f;
  generated_ = true;
}

bool Audio::finalize() {
  if (ready_) return true;
  if (!generated_) return false;
  if (worker_.joinable()) worker_.join();
  const std::vector<sf::SoundChannel> stereo = {sf::SoundChannel::FrontLeft, sf::SoundChannel::FrontRight};
  sfx_.resize(rawSfx_.size()); music_.resize(rawMusic_.size());
  for (size_t i = 0; i < rawSfx_.size(); i++)
    (void)sfx_[i].loadFromSamples(rawSfx_[i].samples.data(), rawSfx_[i].samples.size(), 2, SR, stereo);
  for (size_t i = 0; i < rawMusic_.size(); i++)
    (void)music_[i].loadFromSamples(rawMusic_[i].samples.data(), rawMusic_[i].samples.size(), 2, SR, stereo);
  rawSfx_.clear(); rawMusic_.clear();
  loadExternal();
  ready_ = true;
  return true;
}

// Recorded samples (e.g. Kenney's CC0 "Impact Sounds" unzipped into assets/sfx) replace the
// synthesised fight sounds. Several files for one sound become random variations.
void Audio::loadExternal() {
  external_.assign(size_t(Sfx::COUNT), {});
  externalCount_ = 0;
  const std::pair<const char*, Sfx> map[] = {
    {"impactpunch_heavy", Sfx::HitHeavy}, {"impactpunch_medium", Sfx::HitLight}, {"impactmetal_heavy", Sfx::Block},
    {"impactmetal_medium", Sfx::Slash}, {"impactplate_heavy", Sfx::Shatter}, {"impactsoft_heavy", Sfx::Fall},
    {"impactsoft_medium", Sfx::Land}, {"impactwood_heavy", Sfx::Rock},
    {"hit_heavy", Sfx::HitHeavy}, {"hit_light", Sfx::HitLight}, {"block", Sfx::Block}, {"slash", Sfx::Slash},
    {"whoosh_heavy", Sfx::HeavyWhoosh}, {"whoosh_light", Sfx::LightWhoosh}};
  std::error_code ec;
  if (!std::filesystem::exists("assets/sfx", ec)) return;
  for (auto it = std::filesystem::recursive_directory_iterator("assets/sfx", ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
    if (!it->is_regular_file()) continue;
    std::string ext = it->path().extension().string(), name = it->path().filename().string();
    for (auto& c : ext) c = char(std::tolower(c));
    for (auto& c : name) c = char(std::tolower(c));
    if (ext != ".ogg" && ext != ".wav" && ext != ".flac") continue;
    for (auto& [prefix, id] : map)
      if (name.rfind(prefix, 0) == 0) {
        sf::SoundBuffer b;
        if (b.loadFromFile(it->path())) { external_[size_t(id)].push_back(std::move(b)); externalCount_++; }
        break;
      }
  }
}

void Audio::setLocation(int stage) {
  if (!ready_ || stage == locationId_) return;
  locationId_ = stage;
  const Sfx loops[5] = {Sfx::AmbCity, Sfx::AmbForest, Sfx::AmbLake, Sfx::AmbSavanna, Sfx::AmbVolcano};
  if (stage < 0 || stage > 4) { location_.reset(); return; }
  location_ = std::make_unique<sf::Sound>(sfx_[size_t(loops[stage])]);
  location_->setLooping(true); location_->setVolume(0); location_->play();
}

void Audio::setVolumes(int master, int music, int sfx) {
  master_ = master / 100.f; musicVol_ = music / 100.f; sfxVol_ = sfx / 100.f;
}

void Audio::play(Sfx s, float vol, float pitch, float pan) {
  if (!ready_ || s == Sfx::COUNT) return;
  // reuse a finished voice, or create a new one (capped)
  std::erase_if(voices_, [](auto& v) { return v->getStatus() == sf::Sound::Status::Stopped; });
  if (voices_.size() > 28) voices_.erase(voices_.begin());
  static const std::vector<sf::SoundBuffer> kNone;
  const std::vector<sf::SoundBuffer>& ext = external_.empty() ? kNone : external_[size_t(s)];
  std::unique_ptr<sf::Sound> snd;
  if (!ext.empty()) {
    snd = std::make_unique<sf::Sound>(ext[size_t(rndi(0, int(ext.size()) - 1))]);
    vol *= 1.1f;
    // keep a quiet synthesised layer under recorded heavy hits for extra weight
    if (s == Sfx::HitHeavy) { auto layer = std::make_unique<sf::Sound>(sfx_[size_t(s)]); layer->setVolume(clampf(.35f * vol * master_ * sfxVol_ * 100.f, 0, 100)); layer->setPitch(pitch); layer->play(); voices_.push_back(std::move(layer)); }
  } else snd = std::make_unique<sf::Sound>(sfx_[size_t(s)]);
  snd->setVolume(clampf(vol * master_ * sfxVol_ * 100.f, 0, 100));
  snd->setPitch(pitch);
  snd->setPan(clampf(pan, -1, 1) * .6f);
  snd->play();
  voices_.push_back(std::move(snd));
}

void Audio::playMusic(Track t, float fade, bool loop) {
  if (!ready_ || t == current_) return;
  current_ = t;
  MusicSlot& old = slots_[active_];
  old.target = 0; old.speed = 1.f / std::max(.05f, fade);
  active_ = 1 - active_;
  MusicSlot& nw = slots_[active_];
  if (t == Track::None) { nw.snd.reset(); return; }
  nw.snd = std::make_unique<sf::Sound>(music_[size_t(t)]);
  nw.snd->setLooping(loop);
  nw.fade = 0; nw.target = 1; nw.speed = 1.f / std::max(.05f, fade);
  nw.snd->setVolume(0);
  nw.snd->play();
}

void Audio::setAmbience(bool wind, bool rain) {
  if (!ready_) return;
  auto loop = [&](std::unique_ptr<sf::Sound>& snd, Sfx id, bool on) {
    if (on && !snd) { snd = std::make_unique<sf::Sound>(sfx_[size_t(id)]); snd->setLooping(true); snd->setVolume(0); snd->play(); }
    else if (!on) snd.reset();
  };
  loop(wind_, Sfx::Wind, wind); loop(rain_, Sfx::Rain, rain);
}

float Audio::musicPosition() const {
  const MusicSlot& s = slots_[active_];
  return s.snd ? s.snd->getPlayingOffset().asSeconds() : 0.f;
}

bool Audio::playVoice(const std::string& id) {
  stopVoice();
  for (const char* ext : {".ogg", ".wav", ".flac", ".mp3"}) {
    std::string p = "assets/voice/" + id + ext;
    if (std::filesystem::exists(p) && voice_.openFromFile(p)) {
      voice_.setVolume(clampf(master_ * std::max(sfxVol_, .4f) * 100.f, 0, 100));
      voice_.play(); voicePlaying_ = true; return true;
    }
  }
  return false;
}
void Audio::stopVoice() { if (voicePlaying_) voice_.stop(); voicePlaying_ = false; }

void Audio::update(float dt) {
  if (!ready_) return;
  if (voicePlaying_ && voice_.getStatus() != sf::SoundSource::Status::Playing) voicePlaying_ = false;
  // duck the music while a voice line is speaking, like a film mix
  float duckTarget = voicePlaying_ ? .35f : 1.f;
  duck_ += (duckTarget - duck_) * std::min(1.f, dt * 4.f);
  for (auto& s : slots_) {
    if (!s.snd) continue;
    if (s.fade < s.target) s.fade = std::min(s.target, s.fade + dt * s.speed);
    else if (s.fade > s.target) s.fade = std::max(s.target, s.fade - dt * s.speed);
    s.snd->setVolume(clampf(s.fade * master_ * musicVol_ * duck_ * 100.f, 0, 100));
    if (s.fade <= 0 && s.target <= 0) s.snd.reset();
  }
  if (wind_) wind_->setVolume(clampf(master_ * sfxVol_ * 28.f, 0, 100));
  if (rain_) rain_->setVolume(clampf(master_ * sfxVol_ * 45.f, 0, 100));
  if (location_) location_->setVolume(clampf(location_->getVolume() + dt * 30.f, 0, clampf(master_ * sfxVol_ * 70.f, 0, 100)));
}

}  // namespace ig
