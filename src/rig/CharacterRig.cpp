// IGIHU character engine - rig, animation, secondary motion and material rendering.
#include "CharacterRig.hpp"
#include "../Mesh.hpp"
#include <algorithm>

namespace ig::rig {

// ================================================================== poses
static constexpr int kPoseFloats = sizeof(RigPose) / sizeof(float);
static_assert(sizeof(RigPose) == kPoseFloats * sizeof(float), "RigPose must contain floats only");
static const float* F(const RigPose& p) { return reinterpret_cast<const float*>(&p); }
static float* F(RigPose& p) { return reinterpret_cast<float*>(&p); }

RigPose mixPose(const RigPose& a, const RigPose& b, float t) {
  RigPose r;
  for (int i = 0; i < kPoseFloats; i++) F(r)[i] = lerp(F(a)[i], F(b)[i], t);
  return r;
}

static RigPose catmullPose(const RigPose& p0, const RigPose& p1, const RigPose& p2, const RigPose& p3, float t) {
  RigPose r; float t2 = t * t, t3 = t2 * t;
  for (int i = 0; i < kPoseFloats; i++) {
    float a = F(p0)[i], b = F(p1)[i], c = F(p2)[i], d = F(p3)[i];
    F(r)[i] = .5f * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t2 + (3 * b - a - 3 * c + d) * t3);
  }
  return r;
}

static float ease(int e, float t) {
  t = clampf(t, 0, 1);
  switch (e) {
    case 0: return t;
    case 2: return 1 - (1 - t) * (1 - t) * (1 - t);      // ease-out (snappy strikes)
    case 3: return t * t * t;                             // ease-in (wind-ups)
    default: return t * t * (3 - 2 * t);                  // smooth
  }
}

RigPose Clip::sample(float u) const {
  if (keys.empty()) return {};
  if (keys.size() == 1) return keys[0].p;
  if (loop) u = u - std::floor(u); else u = clampf(u, 0, 1);
  size_t n = keys.size(), i = 0;
  while (i + 1 < n && keys[i + 1].t <= u) i++;
  if (i + 1 >= n) {
    if (!loop) return keys.back().p;
    // wrap segment from the last key back to the first
    float span = 1 - keys.back().t + keys[0].t;
    float local = span > 0 ? (u - keys.back().t) / span : 0;
    return catmullPose(keys[n - 2].p, keys[n - 1].p, keys[0].p, keys[1].p, local);
  }
  const Key& a = keys[i]; const Key& b = keys[i + 1];
  float local = (u - a.t) / std::max(1e-4f, b.t - a.t);
  if (loop) {
    const RigPose& p0 = keys[(i + n - 1) % n].p; const RigPose& p3 = keys[(i + 2) % n].p;
    return catmullPose(p0, a.p, b.p, p3, local);
  }
  return mixPose(a.p, b.p, ease(b.ease, local));
}

// ================================================================== model authoring
Shape& CharacterModel::add(int bone, int layer, Mat mat, sf::Color c0, std::vector<V2> pts, float outline) {
  Shape s; s.bone = bone; s.layer = layer; s.mat = mat; s.c0 = s.c1 = c0; s.pts = std::move(pts); s.outline = outline;
  shapes.push_back(std::move(s));
  return shapes.back();
}
Shape& CharacterModel::addSmooth(int bone, int layer, Mat mat, sf::Color c0, const std::vector<V2>& ctrl, float outline, int sub) {
  return add(bone, layer, mat, c0, smoothClosed(ctrl, sub), outline);
}
Shape& CharacterModel::addStroke(int bone, int layer, Mat mat, sf::Color c, const std::vector<V2>& line, float w0, float w1, float outline) {
  Shape& s = add(bone, layer, mat, c, strokePolygon(smoothOpen(line, 5), w0, w1), outline);
  s.shade = .4f;
  return s;
}
Shape& CharacterModel::addEllipse(int bone, int layer, Mat mat, sf::Color c, V2 centre, float rx, float ry, float rot, float outline) {
  return add(bone, layer, mat, c, ellipse(centre, rx, ry, std::max(10, int((rx + ry) * 1.5f)), rot), outline);
}

void CharacterModel::finalize() {
  for (auto& s : shapes) {
    s.tris = triangulate(s.pts);
    if (s.outline > 0) s.outlinePts = offsetPolygon(s.pts, s.outline);
    V2 c{0, 0}; for (auto& p : s.pts) c += p; c /= float(std::max<size_t>(1, s.pts.size()));
    float r = 1; for (auto& p : s.pts) r = std::max(r, len(p - c));
    s.centre = c; s.radius = r;
  }
  std::stable_sort(shapes.begin(), shapes.end(), [](const Shape& a, const Shape& b) { return a.layer < b.layer; });
}

// ================================================================== animator
void Animator::play(const std::string& clip, float fade, bool restart) {
  if (clip == cur_ && !restart) return;
  prev_ = cur_; prevT_ = t_;
  cur_ = clip; t_ = 0; fade_ = 0; fadeLen_ = std::max(.001f, fade); manual_ = false; u_ = 0;
}
void Animator::update(float dt) { t_ += dt; fade_ += dt; }

RigPose Animator::pose(const CharacterModel& m) const {
  auto clipPose = [&](const std::string& name, float t, bool manual, float u) {
    auto it = m.clips.find(name);
    if (it == m.clips.end()) { it = m.clips.find("idle"); if (it == m.clips.end()) return RigPose{}; }
    const Clip& c = it->second;
    return c.sample(manual ? u : t / std::max(.01f, c.duration));
  };
  RigPose cur = clipPose(cur_, t_, manual_, u_);
  if (fade_ >= fadeLen_ || prev_.empty()) return cur;
  RigPose prev = clipPose(prev_, prevT_ + fade_, false, 0);
  return mixPose(prev, cur, ease(1, fade_ / fadeLen_));
}

// ================================================================== instance: kinematics
CharacterInstance::CharacterInstance(const CharacterModel* m) : m_(m) {
  cloth_.resize(m->cloths.size());
}

static V2 rotate(V2 v, float deg) { float r = deg * DEG, c = std::cos(r), s = std::sin(r); return {v.x * c - v.y * s, v.x * s + v.y * c}; }
static V2 dirOf(float deg) { float r = deg * DEG; return {std::cos(r), std::sin(r)}; }

V2 CharacterInstance::posed(int b, V2 p) const {
  const BoneDef& d = m_->bones[b];
  return org_[b] + rotate(p - d.origin, ang_[b] - d.restAngle);
}

void CharacterInstance::solveFK(const RigPose& p) {
  // relative angle of every bone (degrees, screen-space angle convention: 0 = forward, 90 = down)
  float rel[BONE_COUNT] = {};
  rel[Root] = p.rot;
  rel[Spine] = -90 + p.spine; rel[Chest] = p.chest; rel[Neck] = p.neck; rel[Head] = p.head;
  rel[ArmF] = 180 - p.shF; rel[ForeF] = -p.elF; rel[HandF] = -p.wrF;
  rel[ArmB] = 180 - p.shB; rel[ForeB] = -p.elB; rel[HandB] = -p.wrB;
  rel[ThighF] = 90 - p.hipF; rel[ShinF] = p.knF; rel[FootF] = -90 + p.anF;
  rel[ThighB] = 90 - p.hipB; rel[ShinB] = p.knB; rel[FootB] = -90 + p.anB;
  rel[Weapon] = p.weap; rel[Tabard] = 90 + tabardAng_ - p.rot * .5f;
  for (int b = 0; b < BONE_COUNT; b++) {
    const BoneDef& d = m_->bones[b];
    if (d.parent < 0) { org_[b] = d.origin + V2{p.dx, p.dy}; ang_[b] = rel[b]; continue; }
    org_[b] = posed(d.parent, d.origin);
    ang_[b] = (b == Tabard ? 0.f : ang_[d.parent]) + rel[b];
  }
}

// Two-bone inverse kinematics: place the ankle on a target, knee bending forward.
static void twoBoneIK(V2 o, float a, float b, V2 target, float& thighAbs, float& shinAbs) {
  V2 dv = target - o;
  float d = clampf(len(dv), 1e-3f, a + b - .01f);
  float base = std::atan2(dv.y, dv.x) / DEG;
  float cosA = clampf((a * a + d * d - b * b) / (2 * a * d), -1, 1);
  thighAbs = base - std::acos(cosA) / DEG;   // knee forward
  V2 knee = o + dirOf(thighAbs) * a;
  V2 kv = target - knee;
  shinAbs = std::atan2(kv.y, kv.x) / DEG;
}

void CharacterInstance::solveFootIK(const RigPose& p) {
  if (p.plant <= .01f) return;
  struct L { Bone thigh, shin, foot; float x; } legs[2] = {{ThighF, ShinF, FootF, p.footF}, {ThighB, ShinB, FootB, p.footB}};
  for (auto& l : legs) {
    const BoneDef& th = m_->bones[l.thigh]; const BoneDef& sh = m_->bones[l.shin];
    V2 target{l.x + p.dx * .3f, 110.f};
    float tA, sA;
    twoBoneIK(org_[l.thigh], th.length, sh.length, target, tA, sA);
    ang_[l.thigh] = lerp(ang_[l.thigh], tA, p.plant);
    org_[l.shin] = posed(l.thigh, m_->bones[l.shin].origin);
    ang_[l.shin] = lerp(ang_[l.shin], sA, p.plant);
    org_[l.foot] = posed(l.shin, m_->bones[l.foot].origin);
    ang_[l.foot] = lerp(ang_[l.foot], 0.f, p.plant);   // sole flat on the ground
  }
}

void CharacterInstance::update(float dt, const RigPose& p, V2 feet, float scale, int facing, bool grounded) {
  time_ += dt;
  pose_ = p; scale_ = scale; facing_ = facing;
  // tabard: damped spring that lags behind the hips
  float vx = dt > 0 ? (feet.x - prevFeet_.x) / dt * float(facing) / std::max(.1f, scale) : 0.f;
  tabardVel_ += (-tabardAng_ * 60.f - tabardVel_ * 8.f + clampf(vx, -900, 900) * .05f) * dt;
  tabardAng_ = clampf(tabardAng_ + tabardVel_ * dt, -35, 35);
  solveFK(p);
  solveFootIK(p);
  // children of the IK'd legs and the weapon follow
  for (int b : {int(Weapon)}) { org_[b] = posed(m_->bones[b].parent, m_->bones[b].origin); ang_[b] = ang_[m_->bones[b].parent] + p.weap; }
  // keep the character on the ground: lowest sole (or body, when lying) touches y = 120
  bool lying = std::abs(p.rot) > 45.f;
  float lowest = -1e9f;
  if (lying) {
    for (int b : {int(Spine), int(Chest), int(Head), int(ThighF), int(ThighB)}) {
      lowest = std::max(lowest, org_[b].y + 11.f);
      lowest = std::max(lowest, (org_[b] + dirOf(ang_[b]) * m_->bones[b].length).y + 11.f);
    }
  } else {
    for (int b : {int(FootF), int(FootB)}) {
      lowest = std::max(lowest, posed(b, m_->bones[b].origin + V2{-5, 10}).y);
      lowest = std::max(lowest, posed(b, m_->bones[b].origin + V2{20, 10}).y);
    }
  }
  offset_ = {0, grounded ? 120.f - lowest : 0.f};
  if (!grounded) offset_.y = std::min(0.f, 120.f - lowest);
  feet_ = feet;
  // hair spring driven by head acceleration
  V2 head = world(org_[Head]);
  if (first_) prevHead_ = head;
  V2 hv = dt > 0 ? (head - prevHead_) / dt : V2{0, 0};
  prevHead_ = head;
  hairVel_ += (-hairOff_ * 120.f - hairVel_ * 10.f - hv * .9f) * dt;
  hairOff_ += hairVel_ * dt;
  hairOff_.x = clampf(hairOff_.x, -8, 8); hairOff_.y = clampf(hairOff_.y, -8, 8);
  stepCloth(dt);
  prevFeet_ = feet;
  first_ = false;
}

V2 CharacterInstance::world(V2 d) const {
  return feet_ + V2{(d.x + offset_.x) * scale_ * float(facing_), (d.y + offset_.y - 120.f) * scale_};
}
V2 CharacterInstance::joint(Bone b) const { return world(org_[b]); }
V2 CharacterInstance::jointEnd(Bone b) const { return world(org_[b] + dirOf(ang_[b]) * m_->bones[b].length); }
V2 CharacterInstance::weaponTip() const { return world(posed(Weapon, m_->weaponTip)); }
V2 CharacterInstance::weaponBase() const { return world(posed(Weapon, m_->weaponBase)); }

// ================================================================== cloth (Verlet grid)
void CharacterInstance::stepCloth(float dt) {
  dt = std::min(dt, 1.f / 30.f);
  for (size_t c = 0; c < m_->cloths.size(); c++) {
    const ClothDef& d = m_->cloths[c];
    Cloth& cl = cloth_[c];
    int cols = int(d.anchors.size()), rows = d.rows + 1;
    std::vector<V2> top(cols);
    for (int i = 0; i < cols; i++) top[i] = world(posed(d.bone, d.anchors[i]));
    if (cl.p.empty()) {
      cl.cols = cols; cl.rows = rows; cl.p.resize(size_t(cols * rows)); cl.prev = cl.p;
      for (int r = 0; r < rows; r++)
        for (int i = 0; i < cols; i++) {
          V2 q = top[i] + V2{-float(facing_) * r * 3.f * scale_, r * d.rowLen * scale_};
          cl.p[size_t(r * cols + i)] = cl.prev[size_t(r * cols + i)] = q;
        }
    }
    V2 grav{0, 1600.f * scale_};
    float wind = (std::sin(time_ * 1.7f) * 160.f + std::sin(time_ * 4.1f) * 60.f) * scale_;
    for (int r = 1; r < rows; r++)
      for (int i = 0; i < cols; i++) {
        V2& p = cl.p[size_t(r * cols + i)]; V2& q = cl.prev[size_t(r * cols + i)];
        V2 cur = p;
        p += (p - q) * .965f + (grav + V2{-float(facing_) * (90.f * scale_) + wind * (float(r) / rows), 0}) * dt * dt;
        q = cur;
      }
    for (int i = 0; i < cols; i++) cl.p[size_t(i)] = top[i];
    float groundY = feet_.y - 1.f;
    for (int it = 0; it < 5; it++) {
      for (int r = 1; r < rows; r++)
        for (int i = 0; i < cols; i++) {
          float L = d.rowLen * scale_ * (d.lengths.empty() ? 1.f : d.lengths[size_t(i)]);
          V2& a = cl.p[size_t((r - 1) * cols + i)]; V2& b = cl.p[size_t(r * cols + i)];
          V2 dv = b - a; float l = len(dv);
          if (l > 1e-4f) { V2 corr = dv * ((l - L) / l); if (r == 1) b -= corr; else { a += corr * .5f; b -= corr * .5f; } }
        }
      for (int r = 1; r < rows; r++)
        for (int i = 0; i + 1 < cols; i++) {
          float base = len(top[size_t(i + 1)] - top[size_t(i)]) * (1.f + (d.spread - 1) * float(r) / rows);
          V2& a = cl.p[size_t(r * cols + i)]; V2& b = cl.p[size_t(r * cols + i + 1)];
          V2 dv = b - a; float l = len(dv);
          if (l > base && l > 1e-4f) { V2 corr = dv * ((l - base) / l) * .5f; a += corr; b -= corr; }
        }
      // the cape stays behind the back and above the ground
      float backX = world(org_[Chest]).x;
      for (int r = 1; r < rows; r++)
        for (int i = 0; i < cols; i++) {
          V2& p = cl.p[size_t(r * cols + i)];
          float lim = backX + float(facing_) * 4.f * scale_;
          if (facing_ > 0 ? p.x > lim : p.x < lim) p.x = lerp(p.x, lim, .5f);
          p.y = std::min(p.y, groundY);
        }
    }
  }
}

// ================================================================== rendering
sf::Shader* CharacterInstance::shader() {
  static sf::Shader sh;
  static int state = 0;   // 0 untried, 1 ok, 2 failed
  if (state == 0) {
    static const char* vert = R"(
      varying vec2 wpos;
      void main() {
        gl_Position = gl_ModelViewProjectionMatrix * gl_Vertex;
        gl_TexCoord[0] = gl_MultiTexCoord0;
        gl_FrontColor = gl_Color;
        wpos = gl_Vertex.xy;
      })";
    static const char* frag = R"(
      uniform vec3 tint;
      uniform vec3 rim;
      uniform float flash;
      uniform vec4 overlay;
      varying vec2 wpos;
      float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
      float noise(vec2 p) {
        vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);
        return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
      }
      void main() {
        vec4 base = gl_Color;
        float s = clamp(gl_TexCoord[0].x, -1.0, 1.0);
        float m = floor(gl_TexCoord[0].y + 0.5);
        if (m > 90.0) { gl_FragColor = vec4(base.rgb * tint, base.a); return; }   // ink outline
        float d = smoothstep(-0.2, 0.12, s);                 // crisp cel terminator
        float sp = max(s, 0.0);
        vec3 c = base.rgb, col = c;
        if (m == 0.0) {            // skin: warm, saturated shadow tone + soft sheen
          col = mix(c * 0.64 + vec3(0.07, 0.014, 0.0), c * 1.04, d) + vec3(1.0, 0.86, 0.72) * smoothstep(0.6, 0.85, s) * 0.08;
        } else if (m == 1.0) {     // woven cloth
          float w = sin(wpos.x * 2.3 + wpos.y * 2.3) * sin(wpos.x * 2.3 - wpos.y * 2.3) * 0.035 + (noise(wpos * 0.35) - 0.5) * 0.06;
          col = mix(c * 0.6, c * 1.03, d) * (1.0 + w);
        } else if (m == 2.0) {     // leather grain
          float g = (noise(wpos * 0.9) - 0.5) * 0.14 + (noise(wpos * 0.22) - 0.5) * 0.08;
          col = mix(c * 0.58, c * 1.05, d) * (1.0 + g) + vec3(1.0, 0.9, 0.8) * smoothstep(0.7, 0.8, s) * 0.12;
        } else if (m == 3.0) {     // polished steel: banded reflections and a hard specular
          float band = smoothstep(-0.55, -0.35, s) * 0.42 + smoothstep(0.05, 0.22, s) * 0.42;
          col = c * (0.3 + band) + vec3(0.9, 0.95, 1.0) * (smoothstep(0.66, 0.74, s) * 0.75 + (0.5 + 0.5 * sin(wpos.y * 0.09)) * 0.05);
        } else if (m == 4.0) {     // gold: dark core, bright rim, glint
          col = mix(c * 0.5, c * 1.1, smoothstep(-0.35, 0.08, s)) + vec3(1.0, 0.94, 0.65) * smoothstep(0.6, 0.72, s) * 0.6;
        } else if (m == 5.0) {     // hair: two tones and a strand sheen
          float str = sin(wpos.x * 2.6 + noise(wpos * 0.6) * 7.0) * 0.5 + 0.5;
          col = mix(c * 0.7, c * 1.02, d) + vec3(0.55, 0.5, 0.62) * smoothstep(0.4, 0.6, s) * 0.3 * str;
        } else if (m == 6.0) {
          col = c * 1.35;
        } else if (m == 7.0) {     // gem
          col = mix(c * 0.5, c * 1.15, d) + vec3(1.0) * smoothstep(0.7, 0.8, s);
        } else if (m == 9.0) {     // silk cloak
          float fold = sin(wpos.x * 0.22 + wpos.y * 0.04) * 0.06;
          col = mix(c * 0.56, c * 1.05, d) * (1.0 + fold) + vec3(0.6, 0.72, 1.0) * smoothstep(0.62, 0.8, s) * 0.18;
        }
        col *= tint;
        col += rim * smoothstep(0.55, 1.0, -s) * 0.5;       // rim light on the far edge
        col = mix(col, overlay.rgb, overlay.a);
        col = mix(col, vec3(1.0), flash);
        gl_FragColor = vec4(col, base.a);
      })";
    state = (sf::Shader::isAvailable() && sh.loadFromMemory(vert, frag)) ? 1 : 2;
  }
  return state == 1 ? &sh : nullptr;
}

void CharacterInstance::draw(sf::RenderTarget& rt, sf::Color tint, sf::Color rim, float flash, float alpha, sf::Color overlay) const {
  std::vector<sf::Vertex> v;
  v.reserve(40000);
  const V2 L = norm(V2{-.55f, -.83f});
  const std::uint8_t A = std::uint8_t(clampf(alpha, 0, 1) * 255);
  auto shadeAt = [&](V2 w, V2 cw, float rw, float amount) {
    V2 q = (w - cw) / std::max(1.f, rw);
    float s = clampf(q.x * L.x + q.y * L.y, -1, 1) * 1.25f;
    return clampf(s * amount + (1 - amount) * .35f, -1, 1);
  };
  auto push = [&](V2 pos, sf::Color c, float s, float mat) {
    c.a = std::uint8_t(c.a * A / 255);
    v.push_back(sf::Vertex{pos, c, {s, mat}});
  };
  V2 hairShift = hairOff_ / std::max(.1f, scale_);
  auto tagVisible = [&](int tag) {
    switch (tag) {
      case MouthClosed: return pose_.mouth < .5f;
      case MouthOpen: return pose_.mouth >= .5f;
      case EyesOpen: return pose_.blink < .5f;
      case EyesClosed: return pose_.blink >= .5f;
      case BrowCalm: return pose_.brow < .5f;
      case BrowAngry: return pose_.brow >= .5f;
      default: return true;
    }
  };
  auto drawCloth = [&](size_t ci) {
    const ClothDef& d = m_->cloths[ci]; const Cloth& cl = cloth_[ci];
    if (cl.p.empty()) return;
    int cols = cl.cols, rows = cl.rows;
    V2 cw{0, 0}; for (auto& p : cl.p) cw += p; cw /= float(cl.p.size());
    float rw = len(cl.p.back() - cl.p.front()) * .6f + 1;
    // ink edge first (slightly larger), then the cloth
    for (int pass = 0; pass < 2; pass++)
      for (int r = 0; r + 1 < rows; r++)
        for (int i = 0; i + 1 < cols; i++) {
          V2 q[4] = {cl.p[size_t(r * cols + i)], cl.p[size_t(r * cols + i + 1)], cl.p[size_t((r + 1) * cols + i + 1)], cl.p[size_t((r + 1) * cols + i)]};
          if (pass == 0) { V2 c = (q[0] + q[1] + q[2] + q[3]) * .25f; for (auto& x : q) x += norm(x - c) * 1.2f * scale_; }
          float t0 = float(r) / (rows - 1), t1 = float(r + 1) / (rows - 1);
          float side0 = float(i) / (cols - 1), side1 = float(i + 1) / (cols - 1);
          auto col = [&](float t, float side) {
            sf::Color c = mix(d.outer, d.inner, clampf(side * 1.2f - .2f, 0, 1) * .6f);
            return mix(c, shade(c, .7f), t * .4f);
          };
          sf::Color ink(10, 10, 18);
          sf::Color c0 = pass == 0 ? ink : col(t0, side0), c1 = pass == 0 ? ink : col(t0, side1), c2 = pass == 0 ? ink : col(t1, side1), c3 = pass == 0 ? ink : col(t1, side0);
          float m = pass == 0 ? 99.f : float(Silk);
          float s0 = pass == 0 ? 0 : shadeAt(q[0], cw, rw, .7f) + std::sin(side0 * 9.f + t0 * 2.f) * .35f;
          float s1 = pass == 0 ? 0 : shadeAt(q[1], cw, rw, .7f) + std::sin(side1 * 9.f + t0 * 2.f) * .35f;
          float s2 = pass == 0 ? 0 : shadeAt(q[2], cw, rw, .7f) + std::sin(side1 * 9.f + t1 * 2.f) * .35f;
          float s3 = pass == 0 ? 0 : shadeAt(q[3], cw, rw, .7f) + std::sin(side0 * 9.f + t1 * 2.f) * .35f;
          push(q[0], c0, s0, m); push(q[1], c1, s1, m); push(q[2], c2, s2, m);
          push(q[0], c0, s0, m); push(q[2], c2, s2, m); push(q[3], c3, s3, m);
        }
    // gold trim along the hem
    for (int i = 0; i + 1 < cols; i++) {
      V2 a = cl.p[size_t((rows - 1) * cols + i)], b = cl.p[size_t((rows - 1) * cols + i + 1)];
      V2 n = norm(V2{-(b - a).y, (b - a).x}) * 1.4f * scale_;
      push(a + n, d.trim, .5f, float(Gold)); push(b + n, d.trim, .5f, float(Gold)); push(b - n, d.trim, .5f, float(Gold));
      push(a + n, d.trim, .5f, float(Gold)); push(b - n, d.trim, .5f, float(Gold)); push(a - n, d.trim, .5f, float(Gold));
    }
  };
  size_t ci = 0;
  for (const Shape& s : m_->shapes) {
    while (ci < m_->cloths.size() && m_->cloths[ci].layer <= s.layer) drawCloth(ci++);
    if (!tagVisible(s.tag)) continue;
    auto toWorld = [&](V2 p) { V2 q = posed(s.bone, p); if (s.bounce > 0) q += hairShift * s.bounce; return world(q); };
    V2 cw = toWorld(s.centre);
    float rw = s.radius * scale_;
    if (s.outline > 0 && s.outlinePts.size() == s.pts.size()) {
      sf::Color ink(12, 10, 16);
      for (size_t k = 0; k + 2 < s.tris.size() + 0; k += 3)
        for (int j = 0; j < 3; j++) push(toWorld(s.outlinePts[size_t(s.tris[k + j])]), ink, 0, 99.f);
    }
    bool grad = len(s.gB - s.gA) > .01f;
    V2 ga = s.gA, gd = s.gB - s.gA; float gl2 = gd.x * gd.x + gd.y * gd.y;
    for (size_t k = 0; k + 2 < s.tris.size() + 0; k += 3)
      for (int j = 0; j < 3; j++) {
        V2 dp = s.pts[size_t(s.tris[k + j])];
        V2 w = toWorld(dp);
        sf::Color c = s.c0;
        if (grad) { float t = clampf(((dp - ga).x * gd.x + (dp - ga).y * gd.y) / gl2, 0, 1); c = mix(s.c0, s.c1, t); }
        push(w, c, shadeAt(w, cw, rw, s.shade), float(s.mat));
      }
  }
  while (ci < m_->cloths.size()) drawCloth(ci++);
  sf::RenderStates rs;
  sf::Shader* sh = shader();
  if (sh) {
    sh->setUniform("tint", sf::Glsl::Vec3(tint.r / 255.f, tint.g / 255.f, tint.b / 255.f));
    sh->setUniform("rim", sf::Glsl::Vec3(rim.r / 255.f, rim.g / 255.f, rim.b / 255.f));
    sh->setUniform("flash", flash);
    sh->setUniform("overlay", sf::Glsl::Vec4(overlay.r / 255.f, overlay.g / 255.f, overlay.b / 255.f, overlay.a / 255.f));
    rs.shader = sh;
  }
  rt.draw(v.data(), v.size(), sf::PrimitiveType::Triangles, rs);
}

}  // namespace ig::rig
