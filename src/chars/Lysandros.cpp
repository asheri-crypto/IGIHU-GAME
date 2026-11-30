// IGIHU - LYSANDROS, "The Thinker". Built entirely from C++ vector geometry.
// Reference: The Shattered Crown roster art (design blueprint only).
//
// Design space: the character faces right, the hip centre is (0,0), y grows downward and the
// ground is at y = +120. Every shape is attached to one bone of the shared humanoid rig.
#include "../rig/CharacterRig.hpp"

namespace ig::rig {

namespace {

// ---------------------------------------------------------------- palette
const sf::Color kSkin(112, 70, 47), kSkinLight(132, 86, 60), kSkinDark(82, 50, 34), kHair(22, 17, 16), kHairHi(74, 64, 70);
const sf::Color kNavy(32, 42, 88), kNavyDeep(18, 24, 54), kTrouser(28, 34, 70), kRoyal(42, 78, 200), kRoyalDeep(26, 48, 140), kLining(16, 24, 66);
const sf::Color kShirt(234, 232, 228), kShirtShade(196, 198, 210), kGold(220, 172, 78), kBronze(156, 106, 50);
const sf::Color kLeather(112, 66, 36), kGlove(62, 40, 28), kBoot(46, 32, 26), kSteelNavy(58, 70, 112), kBlade(200, 208, 222);
const sf::Color kGem(96, 170, 255), kInk(16, 10, 10), kWhiteEye(242, 238, 230), kIris(80, 44, 24), kCream(228, 224, 212);

sf::Color dark(sf::Color c, float k) { return sf::Color(std::uint8_t(c.r * k), std::uint8_t(c.g * k), std::uint8_t(c.b * k), c.a); }
std::vector<V2> shift(std::vector<V2> p, V2 d) { for (auto& q : p) q += d; return p; }

// Three-quarter view: the chest turns towards the viewer, so the near (sword) shoulder sits forward
// and the far shoulder shows behind the body.
constexpr float kArmF = 8.f, kArmB = -12.f, kLegF = 5.f, kLegB = -5.f;

void bones(CharacterModel& m) {
  auto& b = m.bones;
  b[Root]   = {-1, {0, 0}, 0, 0};
  b[Spine]  = {Root, {0, 0}, -90, 30};
  b[Chest]  = {Spine, {0, -30}, -90, 44};
  b[Neck]   = {Chest, {1, -74}, -90, 12};
  b[Head]   = {Neck, {1, -86}, -90, 30};
  b[ArmF]   = {Chest, {kArmF, -67}, 90, 46};
  b[ForeF]  = {ArmF, {kArmF, -21}, 90, 40};
  b[HandF]  = {ForeF, {kArmF, 19}, 90, 14};
  b[ArmB]   = {Chest, {kArmB, -67}, 90, 46};
  b[ForeB]  = {ArmB, {kArmB, -21}, 90, 40};
  b[HandB]  = {ForeB, {kArmB, 19}, 90, 14};
  b[ThighF] = {Root, {kLegF, 2}, 90, 56};
  b[ShinF]  = {ThighF, {kLegF, 58}, 90, 52};
  b[FootF]  = {ShinF, {kLegF, 110}, 0, 22};
  b[ThighB] = {Root, {kLegB, 2}, 90, 56};
  b[ShinB]  = {ThighB, {kLegB, 58}, 90, 52};
  b[FootB]  = {ShinB, {kLegB, 110}, 0, 22};
  b[Weapon] = {HandF, {kArmF, 30}, 90, 106};
  b[Tabard] = {Root, {4.5f, -28}, 90, 74};
}

// ---------------------------------------------------------------- head and face (three-quarter view)
void head(CharacterModel& m) {
  // neck, with the shadow under the jaw
  m.addSmooth(Neck, 61, Skin, kSkin, {{-4.6, -73}, {7.2, -73}, {8.6, -80}, {9.2, -87}, {-1.6, -89}, {-5.6, -84}}, .9f);
  m.addSmooth(Neck, 62, Skin, kSkinDark, {{2, -86.6}, {11, -85.4}, {9, -82.4}, {2.4, -83}}, 0).shade = .15f;
  // skull and face: an oval with a firm jaw, the face turned towards the viewer
  auto& face = m.addSmooth(Head, 63, Skin, kSkin,
      {{-11.5, -98}, {-12.6, -108}, {-8, -116.5}, {1, -120}, {10, -117}, {15, -110}, {16.6, -103}, {16.2, -97},
       {14.8, -92}, {12.6, -87.8}, {9.4, -84.6}, {5.4, -84.4}, {1, -86.5}, {-3, -90}, {-6, -93.5}, {-9.6, -94.8}}, 1.f, 6);
  face.c1 = kSkinLight; face.gA = {-10, -100}; face.gB = {16, -100};
  // ear with inner fold
  m.addEllipse(Head, 64, Skin, kSkin, {-4.2f, -99}, 2.9f, 4.4f, -8, .6f);
  m.addEllipse(Head, 65, Flat, sf::Color(70, 40, 28), {-3.9f, -99}, 1.4f, 2.6f, -8, 0);
  m.addStroke(Head, 65, Skin, kSkinLight, {{-5.6, -102}, {-6.6, -99}, {-5.6, -96}}, .6f, .4f);
  // sculpting: cheekbone light, hollow under it, jawline and chin
  m.addSmooth(Head, 64, Skin, sf::Color(144, 96, 68, 150), {{9, -99.6}, {14.6, -100.2}, {15.8, -97.4}, {11, -96.8}}, 0).shade = .15f;
  m.addSmooth(Head, 64, Skin, sf::Color(80, 48, 32, 125), {{2, -96}, {7, -95.2}, {9, -90.4}, {4.4, -88.2}, {.4, -91}}, 0).shade = .15f;
  m.addStroke(Head, 65, Skin, sf::Color(66, 38, 26, 210), {{-6, -93.6}, {-1, -88.8}, {5, -85.6}, {10.2, -85.4}}, 1.1f, .5f);
  m.addEllipse(Head, 65, Skin, sf::Color(146, 98, 70, 140), {10.f, -86.7f}, 1.7f, .9f, 0, 0).shade = .1f;
  // nose: a sculpted wedge with bridge light and nostril
  m.addSmooth(Head, 67, Skin, sf::Color(124, 80, 54), {{14.6, -104}, {16.3, -100.6}, {18.6, -97.2}, {17.8, -95.6}, {15.6, -95.4}, {14.2, -96.6}}, .45f, 4);
  m.addStroke(Head, 68, Skin, sf::Color(158, 112, 82, 170), {{14.9, -103}, {16.1, -100.6}, {17.2, -98.4}}, .8f, .4f);
  m.addEllipse(Head, 68, Flat, sf::Color(38, 20, 14), {15.7f, -96.3f}, 1.f, .55f, 12, 0);
  // near eye (larger): white, iris, pupil, two highlights, thick lash line and eyelid crease
  m.addSmooth(Head, 66, Flat, kWhiteEye, {{3.4, -102.8}, {5.4, -104.6}, {8.4, -104.8}, {10, -103.2}, {8.6, -101.4}, {5.4, -101.2}}, .35f, 5).tag = EyesOpen;
  m.addEllipse(Head, 67, Gem, kIris, {7.f, -102.9f}, 1.95f, 2.1f, 0, 0).tag = EyesOpen;
  m.addEllipse(Head, 68, Flat, sf::Color(14, 8, 6), {7.15f, -102.9f}, .9f, 1.f, 0, 0).tag = EyesOpen;
  m.addEllipse(Head, 69, Flat, sf::Color(255, 255, 255), {7.7f, -103.8f}, .55f, .55f, 0, 0).tag = EyesOpen;
  m.addEllipse(Head, 69, Flat, sf::Color(255, 255, 255, 200), {6.3f, -102.2f}, .25f, .25f, 0, 0).tag = EyesOpen;
  m.addStroke(Head, 70, Flat, kInk, {{3, -102.6}, {5.2, -105.1}, {8.4, -105.3}, {10.6, -103.4}, {11.2, -103.9}}, 1.5f, .5f).tag = EyesOpen;
  m.addStroke(Head, 67, Flat, sf::Color(92, 56, 40), {{4.8, -101}, {6.8, -100.6}, {8.6, -100.9}}, .45f, .3f);
  m.addStroke(Head, 70, Flat, sf::Color(64, 38, 26, 220), {{4.4, -105.7}, {7.6, -106.7}, {10.2, -105.7}}, .5f, .3f);
  m.addStroke(Head, 70, Flat, kInk, {{3.2, -102.6}, {6.8, -101.8}, {10.4, -102.6}}, 1.1f, .6f).tag = EyesClosed;
  // far eye (foreshortened)
  m.addSmooth(Head, 66, Flat, kWhiteEye, {{12.2, -102.9}, {13.4, -104.4}, {15.2, -104.2}, {15.8, -103}, {14.9, -101.7}, {13, -101.6}}, .3f, 5).tag = EyesOpen;
  m.addEllipse(Head, 67, Gem, kIris, {14.2f, -102.9f}, 1.45f, 1.9f, 0, 0).tag = EyesOpen;
  m.addEllipse(Head, 68, Flat, sf::Color(14, 8, 6), {14.3f, -102.9f}, .7f, .9f, 0, 0).tag = EyesOpen;
  m.addEllipse(Head, 69, Flat, sf::Color(255, 255, 255), {14.7f, -103.7f}, .4f, .4f, 0, 0).tag = EyesOpen;
  m.addStroke(Head, 70, Flat, kInk, {{12, -102.8}, {13.4, -104.9}, {15.4, -104.7}, {16.1, -103.3}}, 1.25f, .5f).tag = EyesOpen;
  m.addStroke(Head, 70, Flat, kInk, {{12.2, -102.8}, {14, -102.1}, {15.8, -102.8}}, .9f, .5f).tag = EyesClosed;
  // brows: thick, calm or battle-focused
  m.addStroke(Head, 71, Hair, kHair, {{2.4, -106.6}, {6, -108.3}, {10.2, -107.6}}, 2.7f, 1.4f).tag = BrowCalm;
  m.addStroke(Head, 71, Hair, kHair, {{12.4, -107.6}, {14.8, -108}, {16.6, -107}}, 2.f, 1.f).tag = BrowCalm;
  m.addStroke(Head, 71, Hair, kHair, {{2.6, -107.4}, {6.4, -107.6}, {10.4, -106}}, 2.8f, 1.5f).tag = BrowAngry;
  m.addStroke(Head, 71, Hair, kHair, {{12.4, -106.4}, {14.8, -107.6}, {16.6, -107.4}}, 2.1f, 1.f).tag = BrowAngry;
  // lips: closed (calm) or open (battle cry)
  m.addSmooth(Head, 66, Skin, sf::Color(88, 46, 36), {{8.8, -90.8}, {10.6, -91.8}, {11.7, -91.4}, {12.8, -91.8}, {14.3, -90.9}, {11.6, -90.4}}, 0, 4).tag = MouthClosed;
  m.addSmooth(Head, 66, Skin, sf::Color(106, 62, 48), {{9.4, -90.4}, {14, -90.5}, {13, -89.1}, {10.6, -89.1}}, 0, 4).tag = MouthClosed;
  m.addStroke(Head, 67, Flat, sf::Color(46, 22, 18), {{8.8, -90.7}, {11.6, -90.35}, {14.3, -90.8}}, .6f, .4f).tag = MouthClosed;
  m.addEllipse(Head, 67, Skin, sf::Color(150, 100, 82, 150), {11.6f, -89.6f}, 1.1f, .35f, 0, 0).tag = MouthClosed;
  m.addSmooth(Head, 66, Flat, sf::Color(40, 12, 12), {{9, -91}, {14.2, -91}, {13.3, -87.9}, {10.2, -87.9}}, .3f, 4).tag = MouthOpen;
  m.addSmooth(Head, 67, Flat, sf::Color(238, 234, 226), {{9.6, -90.8}, {13.6, -90.8}, {13.3, -89.9}, {9.9, -89.9}}, 0, 2).tag = MouthOpen;
  // hair: a high top of tight curls with a short side and sideburn
  m.addSmooth(Head, 72, Hair, kHair, {{15.8, -110.5}, {16.6, -116}, {13, -123}, {6, -127.5}, {-2, -128.5}, {-9.5, -126}, {-14.5, -120},
                                      {-16, -111}, {-14.6, -102}, {-11.5, -96.5}, {-9.6, -100.5}, {-7.5, -106}, {-3, -109.5},
                                      {3, -111.5}, {9, -112.5}, {13.4, -111.8}}, 1.f, 5);
  int k = 0;
  for (float a = -20; a <= 210; a += 9.5f) {
    float rad = a * DEG;
    V2 c{1.f + std::cos(rad) * 16.4f, -113.f - std::sin(rad) * 14.8f};
    float r = 2.5f + float((k * 37) % 13) / 10.f;
    auto& cs = m.addEllipse(Head, 74, Hair, k % 3 ? kHair : sf::Color(30, 24, 22), c, r, r * .9f, float(k * 41 % 180), .55f);
    cs.bounce = .5f + float(k % 4) * .15f;
    auto& hi = m.addStroke(Head, 75, Hair, kHairHi, {c + V2{-r * .55f, -r * .15f}, c + V2{-r * .1f, -r * .65f}, c + V2{r * .45f, -r * .35f}, c + V2{r * .2f, r * .1f}}, .55f, .25f);
    hi.bounce = cs.bounce;
    k++;
  }
  for (V2 c : {V2{1, -121}, V2{-5, -122}, V2{7, -120}, V2{-10, -117}, V2{12, -116}, V2{-2, -116}, V2{5, -114.6}}) {
    auto& cs = m.addEllipse(Head, 74, Hair, sf::Color(28, 22, 20), c, 3.f, 2.7f, float(k++ * 53 % 180), .5f);
    cs.bounce = .7f;
  }
  for (V2 c : {V2{14, -111}, V2{10.6, -112.2}, V2{7, -112.6}}) {   // curls falling over the forehead
    auto& cs = m.addEllipse(Head, 76, Hair, kHair, c, 2.1f, 2.6f, 20, .5f);
    cs.bounce = 1.f;
  }
}

// ---------------------------------------------------------------- torso
void torso(CharacterModel& m) {
  // hips and trousers
  m.addSmooth(Spine, 30, Cloth, kTrouser, {{-10.5, 4}, {-11.5, -12}, {-10, -30}, {10, -30}, {11.5, -12}, {10.5, 4}, {0, 7}}, 1.f);
  // pouch at the hip
  m.addSmooth(Spine, 33, Leather, kLeather, {{8.6, -27}, {13.4, -26.6}, {13.6, -16.4}, {9, -16.6}}, .7f, 2);
  m.addSmooth(Spine, 34, Leather, dark(kLeather, .8f), {{8.4, -27.4}, {13.6, -27}, {13.4, -22.4}, {8.8, -22.6}}, .5f, 2);
  m.addEllipse(Spine, 34, Gold, kGold, {11.f, -22.8f}, .9f, .9f, 0, .3f);
  // doublet: broad chest, narrow waist, turned three-quarters to the viewer
  auto& doublet = m.addSmooth(Chest, 40, Cloth, kNavy,
      {{-9.5, -30}, {-11.5, -44}, {-12.8, -58}, {-12, -68}, {-7, -74}, {0, -76}, {8, -75}, {12.5, -70}, {15.2, -61},
       {15, -50}, {12.5, -38}, {10.5, -30}}, 1.f);
  doublet.c1 = kNavyDeep; doublet.gA = {0, -76}; doublet.gB = {0, -30};
  // the placket down the centre line: lighter panel framed by gold trims and diamond ornaments
  m.addSmooth(Chest, 41, Cloth, sf::Color(40, 52, 104), {{2.8, -66}, {7.4, -66}, {7.6, -31}, {2.6, -31}}, 0, 2);
  m.addStroke(Chest, 42, Gold, kGold, {{2.8, -66}, {2.6, -48}, {2.6, -31}}, 1.f, 1.f);
  m.addStroke(Chest, 42, Gold, kGold, {{7.4, -66}, {7.6, -48}, {7.6, -31}}, 1.f, 1.f);
  for (float y : {-60.f, -44.f, -37.f})
    m.add(Chest, 43, Gold, kGold, {{5.1f, y - 2.4f}, {6.5f, y}, {5.1f, y + 2.4f}, {3.7f, y}}, .3f);
  m.addStroke(Chest, 41, Cloth, kNavyDeep, {{7.5, -60}, {11.5, -58.6}, {14.6, -59.6}}, .8f, .4f);
  // white shirt: open collar and a V at the throat
  m.addSmooth(Chest, 44, Cloth, kShirt, {{2.6, -74}, {7.4, -74}, {5, -66.4}}, .4f, 2);
  m.addSmooth(Chest, 45, Cloth, kShirt, {{-1, -74}, {3, -81.6}, {5, -74.5}}, .6f, 3);
  m.addSmooth(Chest, 45, Cloth, kShirt, {{5, -74.5}, {9.6, -80.4}, {10.6, -73.8}}, .6f, 3);
  m.addStroke(Chest, 46, Cloth, kShirtShade, {{1.2, -76}, {3.4, -79}}, .5f, .3f);
  // crossed leather straps with rivets, and the gold medallion where they meet
  m.addStroke(Chest, 44, Leather, kLeather, {{12, -68}, {1.4, -52.4}, {-9, -37}}, 3.8f, 3.6f, .55f);
  m.addStroke(Chest, 44, Leather, dark(kLeather, .88f), {{-10, -68}, {1.4, -52.4}, {12, -38}}, 3.6f, 3.4f, .55f);
  for (float t : {.18f, .34f, .66f, .82f}) {
    m.addEllipse(Chest, 45, Gold, kGold, lerp(V2{12, -68}, V2{-9, -37}, t), .65f, .65f, 0, 0);
    m.addEllipse(Chest, 45, Gold, kGold, lerp(V2{-10, -68}, V2{12, -38}, t), .65f, .65f, 0, 0);
  }
  m.addEllipse(Chest, 46, Gold, kGold, {1.4f, -52.4f}, 3.8f, 3.8f, 0, .7f);
  m.addEllipse(Chest, 47, Gold, dark(kGold, .72f), {1.4f, -52.4f}, 2.7f, 2.7f, 0, 0);
  m.addEllipse(Chest, 48, Gem, kGem, {1.4f, -52.4f}, 1.7f, 1.7f, 0, 0);
  // belt with studs and an ornate buckle on the centre line
  m.addSmooth(Spine, 35, Leather, kLeather, {{-11, -27.5}, {11.5, -28.5}, {11.5, -34}, {-10.6, -33.4}}, .8f, 2);
  for (int i = 0; i < 4; i++) m.addEllipse(Spine, 36, Gold, kGold, {-8.f + i * 3.f, -30.6f}, .7f, .7f, 0, 0);
  m.addSmooth(Spine, 37, Gold, kGold, {{1.2, -31}, {4.5, -35.4}, {7.8, -31}, {4.5, -26.6}}, .7f, 4);
  m.addEllipse(Spine, 38, Gem, kGem, {4.5f, -31.f}, 1.3f, 1.3f, 0, 0);
}

// ---------------------------------------------------------------- cloak: shoulder mantle, front drape, cloth cape
void cape(CharacterModel& m) {
  auto& mantle = m.addSmooth(Chest, 58, Silk, kRoyal,
      {{-15, -55}, {-16.5, -66}, {-12, -76}, {-4, -80.5}, {5, -81}, {12, -78}, {16.5, -71}, {16, -63}, {12.5, -66},
       {8, -71.5}, {1, -72.5}, {-6, -70.5}, {-11, -62}, {-12.5, -54}}, 1.f);
  mantle.c1 = kRoyalDeep; mantle.gA = {0, -81}; mantle.gB = {0, -55};
  m.addSmooth(Chest, 59, Silk, kLining, {{-1, -78.4}, {6, -78.6}, {8.6, -74}, {1, -73.8}}, .4f, 3);
  m.addStroke(Chest, 59, Gold, kGold, {{-15, -55.6}, {-12.4, -54.6}, {-11, -62}, {-6, -70.5}, {1, -72.5}, {8, -71.5}, {12.5, -66}, {16, -63.4}}, 1.f, 1.f);
  m.addStroke(Chest, 59, Silk, sf::Color(70, 110, 230), {{-10, -76}, {-2, -79.4}, {6, -79.8}}, .8f, .4f);
  m.addEllipse(Chest, 60, Gold, kGold, {12.6f, -69.5f}, 2.9f, 2.9f, 0, .6f);
  m.addEllipse(Chest, 60, Gem, kGem, {12.6f, -69.5f}, 1.4f, 1.4f, 0, 0);
  m.addEllipse(Chest, 60, Gold, kGold, {-10.4f, -66.6f}, 2.2f, 2.2f, 0, .5f);
  // the part of the cloak that falls from the near shoulder behind the sword arm
  auto& drape = m.addSmooth(Chest, 78, Silk, kRoyal, {{13, -70}, {17.4, -62}, {18.4, -40}, {16.4, -18}, {12.4, -5}, {9.4, -12}, {11.2, -36}, {11.6, -58}}, 1.f, 5);
  drape.c1 = kRoyalDeep; drape.gA = {14, -70}; drape.gB = {14, -5};
  m.addStroke(Chest, 79, Gold, kGold, {{11.6, -58}, {11.2, -36}, {9.6, -12}, {12.4, -5.6}}, .9f, .9f);
  ClothDef c;
  c.bone = Chest; c.layer = 2;
  c.anchors = {{-2, -80}, {-7, -78.5}, {-11.5, -75}, {-14.6, -69}, {-16.2, -62}, {-16.6, -55}};
  c.rows = 11; c.rowLen = 16.5f;
  c.lengths = {1.f, 1.04f, .96f, 1.06f, .94f, 1.02f};
  c.outer = kRoyal; c.inner = kLining; c.trim = kGold; c.spread = 3.4f;
  m.cloths.push_back(c);
}

// ---------------------------------------------------------------- arms
void arm(CharacterModel& m, Bone up, Bone fore, Bone hand, float cx, int L, float k) {
  auto D = [&](sf::Color c) { return dark(c, k); };
  auto S = [&](std::vector<V2> p) { return shift(std::move(p), {cx, 0}); };
  // full white shirt sleeve with folds
  m.addSmooth(up, L, Cloth, D(kShirt), S({{-6.5, -66}, {-8, -52}, {-6.8, -36}, {-5, -23.5}, {4.6, -22.5}, {6.4, -36}, {7.4, -52}, {6.2, -66}, {0, -70}}), 1.f);
  m.addStroke(up, L + 1, Cloth, D(kShirtShade), S({{-4.4, -50}, {-3.6, -40}, {-4.2, -30}}), .8f, .3f);
  m.addStroke(up, L + 1, Cloth, D(kShirtShade), S({{3.2, -46}, {4, -36}, {3, -27}}), .7f, .3f);
  // forearm: shirt cuff, vambrace with gold bands, filigree and a steel highlight
  m.addSmooth(fore, L + 1, Cloth, D(kShirt), S({{-6, -24}, {5.6, -24}, {6, -16.4}, {-6.4, -16.4}}), .7f, 2);
  m.addSmooth(fore, L + 2, Steel, D(kSteelNavy), S({{-5.6, -16.8}, {5.4, -17.4}, {4.8, 4}, {3.8, 15.6}, {-4.4, 15.6}, {-5.4, 4}}), .9f);
  m.addStroke(fore, L + 3, Gold, D(kGold), S({{-5.6, -15.4}, {0, -16.4}, {5.2, -15.8}}), 1.5f, 1.5f);
  m.addStroke(fore, L + 3, Gold, D(kGold), S({{-4.4, 14.2}, {0, 13.6}, {3.8, 14.2}}), 1.4f, 1.4f);
  m.addStroke(fore, L + 3, Gold, D(kGold), S({{-3.6, -10}, {0, -2}, {3.4, -10}}), .8f, .8f);
  m.addStroke(fore, L + 3, Gold, D(kGold), S({{-3.2, 2}, {0, 9}, {3, 2}}), .7f, .7f);
  m.addStroke(fore, L + 3, Steel, D(sf::Color(150, 166, 210)), S({{3.2, -12}, {3, 0}, {2.6, 11}}), .8f, .4f);
  // gloved fist: palm, finger lines and thumb
  m.addSmooth(hand, L + 4, Leather, D(kGlove), S({{-5.4, 17.6}, {4.8, 17.6}, {6.6, 23.4}, {6, 30.8}, {2.4, 34.8}, {-4.2, 34.2}, {-6, 27.6}}), .9f);
  for (float y : {24.f, 27.6f, 31.f}) m.addStroke(hand, L + 5, Leather, D(sf::Color(34, 22, 16)), S({{5.8f, y}, {2.f, y + .6f}}), .55f, .4f);
  m.addSmooth(hand, L + 5, Leather, D(kGlove), S({{2, 19.2}, {7.2, 21.6}, {7, 26.4}, {3.2, 25.6}}), .6f, 3);
  // pauldron: three overlapping steel plates with gold trim and rivets
  m.addSmooth(up, L + 6, Steel, D(kSteelNavy), S({{-7.6, -57.6}, {7.6, -57.8}, {7, -52.4}, {-7, -52.2}}), .8f, 2);
  m.addStroke(up, L + 7, Gold, D(kGold), S({{-7, -52.6}, {0, -51.8}, {7, -52.8}}), .9f, .9f);
  m.addSmooth(up, L + 7, Steel, D(kSteelNavy), S({{-8.5, -63.5}, {8.6, -63.8}, {8, -57.6}, {-8, -57.4}}), .8f, 2);
  m.addStroke(up, L + 8, Gold, D(kGold), S({{-8, -57.8}, {0, -57}, {8, -58}}), 1.f, 1.f);
  m.addSmooth(up, L + 8, Steel, D(kSteelNavy), S({{-9, -70}, {-1, -75}, {8, -71.5}, {9, -63.5}, {0, -61}, {-9, -63.5}}), .9f);
  m.addStroke(up, L + 9, Gold, D(kGold), S({{-9, -63.5}, {0, -61}, {9, -63.5}}), 1.2f, 1.2f);
  m.addStroke(up, L + 9, Steel, D(sf::Color(160, 176, 220)), S({{-4, -71.6}, {1, -73}, {5.6, -71}}), .8f, .4f);
  for (float x : {-6.f, 0.f, 6.f}) m.addEllipse(up, L + 9, Gold, D(kGold), {cx + x, -66.f}, .55f, .55f, 0, 0);
}

// ---------------------------------------------------------------- legs
void leg(CharacterModel& m, Bone thigh, Bone shin, Bone foot, float cx, int L, float k) {
  auto D = [&](sf::Color c) { return dark(c, k); };
  auto S = [&](std::vector<V2> p) { return shift(std::move(p), {cx, 0}); };
  m.addSmooth(thigh, L, Cloth, D(kTrouser), S({{-9.8, 0}, {-10.4, 16}, {-8.6, 38}, {-7, 56}, {7, 57}, {8.8, 38}, {10, 16}, {9.6, 0}}), 1.f);
  m.addStroke(thigh, L + 1, Cloth, D(kNavyDeep), S({{-4.6, 12}, {-3, 28}, {-3.6, 44}}), .8f, .3f);
  m.addStroke(thigh, L + 1, Cloth, D(kNavyDeep), S({{4, 30}, {5, 42}}), .6f, .3f);
  // knee-high leather boot with a bronze shin plate
  m.addSmooth(shin, L + 1, Leather, D(kBoot), S({{-6.6, 60}, {7.2, 60}, {8, 74}, {7.2, 94}, {6.8, 110}, {-6, 110}, {-6.8, 94}, {-7.4, 74}}), 1.f);
  m.addSmooth(shin, L + 2, Gold, D(kBronze), S({{.5, 62}, {7.8, 61.5}, {8.6, 74}, {7.6, 92}, {6.6, 104}, {1.6, 102}, {1, 86}, {.4, 72}}), .7f);
  m.addStroke(shin, L + 3, Gold, D(kGold), S({{.6, 63}, {.5, 80}, {1.4, 101}}), .9f, .8f);
  m.addStroke(shin, L + 3, Gold, D(kGold), S({{7.8, 62}, {8.4, 78}, {6.8, 103}}), .9f, .8f);
  m.addStroke(shin, L + 3, Gold, D(kGold), S({{1.6, 78}, {4.6, 84}, {7.8, 78}}), .8f, .8f);
  m.addSmooth(shin, L + 2, Leather, D(dark(kBoot, .8f)), S({{-7, 59}, {8, 58.6}, {8.4, 63.4}, {-7.2, 63.8}}), .6f, 2);
  // pointed knee cop with a gem
  m.addSmooth(shin, L + 4, Gold, D(kGold), S({{-1, 50.5}, {6, 49}, {10.6, 54.6}, {6.6, 61.6}, {0, 60.8}}), .8f, 4);
  m.addEllipse(shin, L + 5, Gem, D(kGem), {cx + 5.2f, 55.4f}, 1.15f, 1.15f, 0, 0);
  // shoe with a sole, heel and gold buckle strap
  m.addSmooth(foot, L + 3, Leather, D(kBoot), S({{-6.4, 104}, {6.6, 104}, {10, 108}, {19, 112.6}, {22, 117.4}, {21, 120}, {-6.4, 120}, {-7.4, 113}}), 1.f, 4);
  m.addStroke(foot, L + 4, Leather, D(sf::Color(20, 12, 10)), S({{-6.4, 119.3}, {8, 119.5}, {21, 119.3}}), 1.5f, 1.2f);
  m.addStroke(foot, L + 4, Leather, D(sf::Color(30, 20, 16)), S({{-6, 106.6}, {1, 106}, {8.4, 107.6}}), 1.6f, 1.6f);
  m.addEllipse(foot, L + 5, Gold, D(kGold), {cx + 2.f, 106.4f}, 1.1f, .9f, 0, .3f);
}

// ---------------------------------------------------------------- tabard and side panels
void tabard(CharacterModel& m) {
  for (auto [bone, cx, L, k] : {std::tuple{ThighB, kLegB, 18, .62f}, std::tuple{ThighF, kLegF, 57, 1.f}}) {
    m.addSmooth(bone, L, Cloth, dark(kCream, k), shift({{-8.4, -4}, {8.6, -4}, {9.6, 20}, {1, 24.5}, {-6.6, 22}}, {cx, 0}), .8f, 3);
    m.addStroke(bone, L + 1, Gold, dark(kGold, k), shift({{-8.2, -3}, {-7.4, 10}, {-6.4, 21.6}, {1, 24}, {9.4, 19.6}}, {cx, 0}), 1.1f, 1.1f);
  }
  auto& t = m.addSmooth(Tabard, 59, Cloth, kNavy, {{0, -29}, {9, -29}, {9.8, 4}, {8.6, 34}, {4.5, 44}, {.4, 34}, {-.8, 4}}, .9f, 4);
  t.c1 = kNavyDeep; t.gA = {4.5f, -29}; t.gB = {4.5f, 44};
  m.addStroke(Tabard, 60, Gold, kGold, {{.2, -28}, {-.2, 4}, {1, 33.4}, {4.5, 43}}, 1.1f, 1.1f);
  m.addStroke(Tabard, 60, Gold, kGold, {{8.8, -28}, {9.2, 4}, {8, 33.4}, {4.5, 43}}, 1.1f, 1.1f);
  m.addStroke(Tabard, 60, Gold, kGold, {{4.5, -22}, {4.5, 6}, {4.5, 32}}, .9f, .6f);
  for (float y : {12.f, 20.f, 28.f}) m.addStroke(Tabard, 60, Gold, kGold, {{2.6, y - 2}, {4.5, y + 1}, {6.4, y - 2}}, .8f, .8f);
}

// ---------------------------------------------------------------- sword
void sword(CharacterModel& m) {
  const float x = kArmF;
  m.addEllipse(Weapon, 81, Gold, kGold, {x, 20.2f}, 2.6f, 2.6f, 0, .6f);
  m.addEllipse(Weapon, 82, Gem, kGem, {x, 20.2f}, 1.1f, 1.1f, 0, 0);
  m.addSmooth(Weapon, 81, Leather, sf::Color(52, 30, 20), {{x - 1.2, 21.6}, {x + 1.2, 21.6}, {x + 1.4, 36.6}, {x - 1.4, 36.6}}, .5f, 2);
  for (float y : {24.f, 28.f, 32.f}) m.addStroke(Weapon, 81, Leather, sf::Color(30, 18, 12), {{x - 1.3, y}, {x + 1.3, y + 1.8}}, .55f, .55f);
  m.addSmooth(Weapon, 82, Gold, kGold, {{x - 11, 37.6}, {x - 9.6, 35.2}, {x, 36.2}, {x + 9.6, 35.2}, {x + 11, 37.6}, {x + 9.6, 40.2}, {x, 39.4}, {x - 9.6, 40.2}}, .8f, 4);
  m.addEllipse(Weapon, 83, Gem, kGem, {x, 37.9f}, 1.4f, 1.4f, 0, 0);
  auto& blade = m.add(Weapon, 80, Steel, kBlade, {{x - 2.4f, 39.8f}, {x + 2.4f, 39.8f}, {x + 2.2f, 120}, {x, 136}, {x - 2.2f, 120}}, .8f);
  blade.c1 = sf::Color(150, 162, 186); blade.gA = {x - 2.4f, 40}; blade.gB = {x + 2.4f, 40};
  m.addStroke(Weapon, 81, Steel, sf::Color(124, 136, 160), {{x, 42}, {x, 80}, {x, 114}}, 1.1f, .6f);
  m.addStroke(Weapon, 81, Steel, sf::Color(244, 248, 255), {{x + 1.7f, 42}, {x + 1.6f, 80}, {x + 1.3f, 118}}, .45f, .2f);
  m.weaponBase = {x, 39.8f};
  m.weaponTip = {x, 136};
}

// ---------------------------------------------------------------- animation library
RigPose guard() {
  RigPose p;
  p.spine = 6; p.chest = 4; p.neck = -3; p.head = -4;
  p.shF = 42; p.elF = 58; p.wrF = 8; p.weap = -38;
  p.shB = 26; p.elB = 72;
  p.plant = 1; p.footF = 20; p.footB = -17; p.dy = 9;
  return p;
}
Clip::Key K(float t, RigPose p, int e = 1) { return {t, p, e}; }

void animations(CharacterModel& m) {
  auto& C = m.clips;
  RigPose g = guard();
  // 1. idle: breathing in a ready stance
  { RigPose a = g, b = g; b.chest += 2; b.dy += 1.4f; b.shF += 3; b.weap -= 3; b.head -= 2;
    RigPose c = g; c.blink = 1;
    C["idle"] = {2.6f, true, {K(0, a), K(.45f, b), K(.88f, a), K(.9f, c), K(.94f, a)}}; }
  // 2. walk: four-beat cycle, arms counter-swing
  { RigPose base = g; base.plant = 0; base.dy = 3;
    RigPose k0 = base, k1 = base, k2 = base, k3 = base;
    k0.hipF = 26; k0.knF = 8;  k0.hipB = -20; k0.knB = 14; k0.anB = 10;
    k1.hipF = 6;  k1.knF = 4;  k1.hipB = 4;   k1.knB = 42; k1.dy = -1;
    k2.hipF = -20; k2.knF = 14; k2.anF = 10; k2.hipB = 26; k2.knB = 8;
    k3.hipF = 6;  k3.knF = 42; k3.hipB = 4;  k3.knB = 4; k3.dy = -1;
    k0.shB = 36; k2.shB = 16; k1.chest = 5; k3.chest = 3;
    C["walk"] = {.95f, true, {K(0, k0), K(.25f, k1), K(.5f, k2), K(.75f, k3)}}; }
  // 3. run: forward lean, high knees, sword trailing
  { RigPose base; base.spine = 18; base.chest = 6; base.neck = -10; base.head = -6;
    base.shF = 20; base.elF = 70; base.weap = -70; base.shB = 30; base.elB = 80; base.brow = 1;
    RigPose k0 = base, k1 = base, k2 = base, k3 = base;
    k0.hipF = 48; k0.knF = 16; k0.hipB = -34; k0.knB = 48; k0.dy = 6; k0.shB = 60;
    k1.hipF = 10; k1.knF = 24; k1.hipB = 18; k1.knB = 100; k1.dy = -5;
    k2.hipF = -34; k2.knF = 48; k2.hipB = 48; k2.knB = 16; k2.dy = 6; k2.shB = -10;
    k3.hipF = 18; k3.knF = 100; k3.hipB = 10; k3.knB = 24; k3.dy = -5;
    C["run"] = {.58f, true, {K(0, k0), K(.25f, k1), K(.5f, k2), K(.75f, k3)}}; }
  // 4. jump: crouch, push off, tuck at the apex, reach for the ground
  { RigPose c = g; c.dy = 16; c.spine = 18;
    RigPose push = g; push.plant = 0; push.dy = -2; push.hipF = 10; push.knF = 6; push.hipB = -14; push.knB = 10; push.shB = 70; push.spine = 2;
    RigPose tuck = push; tuck.hipF = 72; tuck.knF = 105; tuck.hipB = 34; tuck.knB = 96; tuck.shF = 70; tuck.elF = 40; tuck.weap = -60; tuck.spine = 12;
    RigPose reach = tuck; reach.hipF = 30; reach.knF = 30; reach.hipB = -6; reach.knB = 30; reach.spine = 6;
    C["jump"] = {.8f, false, {K(0, c), K(.15f, push, 2), K(.55f, tuck), K(1, reach)}}; }
  // 5. landing: absorb the impact, then settle
  { RigPose air = g; air.plant = 0; air.hipF = 30; air.knF = 30; air.hipB = -6; air.knB = 30;
    RigPose hit = g; hit.dy = 22; hit.spine = 22; hit.chest = 8; hit.shB = 50;
    C["land"] = {.38f, false, {K(0, air), K(.3f, hit, 2), K(1, g)}}; }
  // 6. light attack: overhead cut to forward slash (driven by move phases)
  { RigPose wind = g; wind.shF = 140; wind.elF = 50; wind.wrF = 20; wind.weap = 20; wind.spine = -4; wind.chest = -6; wind.brow = 1;
    RigPose hit = g; hit.shF = 82; hit.elF = 2; hit.wrF = -8; hit.weap = -6; hit.spine = 22; hit.chest = 10; hit.footF = 30; hit.dy = 13; hit.mouth = 1; hit.brow = 1;
    C["light"] = {.5f, false, {K(0, g), K(.35f, wind, 3), K(.5f, hit, 2), K(.62f, hit), K(1, g)}}; }
  { RigPose wind = g; wind.shF = -10; wind.elF = 40; wind.weap = 130; wind.spine = -2; wind.brow = 1;
    RigPose hit = g; hit.shF = 110; hit.elF = 6; hit.weap = -20; hit.spine = 18; hit.chest = 12; hit.footF = 28; hit.mouth = 1; hit.brow = 1;
    C["light2"] = {.5f, false, {K(0, g), K(.35f, wind, 3), K(.5f, hit, 2), K(.62f, hit), K(1, g)}}; }
  // 7. heavy attack: two-handed overhead blow
  { RigPose wind = g; wind.shF = 172; wind.elF = 22; wind.shB = 165; wind.elB = 30; wind.weap = 10; wind.spine = -14; wind.chest = -8;
    wind.dy = 4; wind.footF = 14; wind.brow = 1;
    RigPose hit = g; hit.shF = 62; hit.elF = 0; hit.shB = 52; hit.elB = 12; hit.weap = -8; hit.spine = 36; hit.chest = 12;
    hit.dy = 20; hit.footF = 34; hit.footB = -24; hit.mouth = 1; hit.brow = 1;
    C["heavy"] = {.7f, false, {K(0, g), K(.36f, wind, 3), K(.5f, hit, 2), K(.66f, hit), K(1, g)}}; }
  // kicks and low attacks used by the combat moves
  { RigPose wind = g; wind.plant = 0; wind.hipF = 70; wind.knF = 110; wind.hipB = -10; wind.knB = 14; wind.spine = -6;
    RigPose hit = wind; hit.hipF = 98; hit.knF = 2; hit.anF = 20; hit.spine = -16; hit.shB = 60; hit.mouth = 1; hit.brow = 1;
    C["kick"] = {.5f, false, {K(0, g), K(.35f, wind, 3), K(.5f, hit, 2), K(.62f, hit), K(1, g)}}; }
  { RigPose low = g; low.dy = 40; low.spine = 30;
    RigPose hit = low; hit.plant = 0; hit.hipF = 86; hit.knF = 0; hit.hipB = 40; hit.knB = 128; hit.mouth = 1;
    C["sweep"] = {.5f, false, {K(0, g), K(.35f, low, 3), K(.5f, hit, 2), K(.62f, hit), K(1, g)}}; }
  { RigPose low = g; low.dy = 34; low.spine = 24; low.shF = 10; low.weap = 40;
    RigPose hit = g; hit.shF = 172; hit.elF = 0; hit.weap = -4; hit.spine = -10; hit.dy = -4; hit.mouth = 1; hit.brow = 1;
    C["rising"] = {.5f, false, {K(0, g), K(.35f, low, 3), K(.5f, hit, 2), K(.62f, hit), K(1, g)}}; }
  { RigPose air = g; air.plant = 0; air.hipF = 60; air.knF = 90; air.hipB = 20; air.knB = 90;
    RigPose wind = air; wind.shF = 165; wind.elF = 30; wind.weap = 20;
    RigPose hit = air; hit.shF = 40; hit.elF = 0; hit.weap = -4; hit.spine = 30; hit.mouth = 1;
    C["air"] = {.5f, false, {K(0, air), K(.35f, wind, 3), K(.5f, hit, 2), K(1, hit)}}; }
  { RigPose air = g; air.plant = 0; air.hipF = 60; air.knF = 90; air.hipB = 20; air.knB = 90;
    RigPose hit = air; hit.hipF = 100; hit.knF = 0; hit.hipB = -10; hit.knB = 40; hit.spine = -18; hit.mouth = 1;
    C["flykick"] = {.5f, false, {K(0, air), K(.35f, air), K(.5f, hit, 2), K(1, hit)}}; }
  // 8. block: blade raised vertically, off hand bracing the flat
  { RigPose b = g; b.shF = 66; b.elF = 98; b.wrF = -8; b.weap = -98; b.shB = 64; b.elB = 108; b.spine = -2; b.chest = -5; b.dy = 10; b.brow = 1;
    C["block"] = {.2f, false, {K(0, g), K(1, b, 2)}};
    RigPose cb = b; cb.dy = 32; cb.spine = 16;
    C["crouchblock"] = {.2f, false, {K(0, g), K(1, cb, 2)}};
    RigPose cr = g; cr.dy = 32; cr.spine = 18;
    C["crouch"] = {.2f, false, {K(0, g), K(1, cr, 2)}}; }
  // 9. dodge: lean back and slide away
  { RigPose d = g; d.plant = 0; d.rot = -8; d.spine = -16; d.chest = -6; d.head = 6; d.hipF = 34; d.knF = 46; d.hipB = -14; d.knB = 64;
    d.shF = 20; d.shB = -40; d.elB = 30; d.weap = -60;
    C["dodge"] = {.3f, false, {K(0, g), K(.3f, d, 2), K(.8f, d), K(1, g)}}; }
  // 10. taking damage
  { RigPose h = g; h.spine = -22; h.chest = -10; h.neck = -10; h.head = -24; h.shF = 12; h.elF = 30; h.weap = 40; h.shB = -32;
    h.dy = 5; h.rot = -6; h.mouth = 1; h.blink = 1;
    C["hit"] = {.4f, false, {K(0, g), K(.22f, h, 2), K(1, g)}}; }
  // 11. knockback: thrown back, flailing, landing on the back
  { RigPose h = g; h.plant = 0; h.spine = -22; h.head = -24; h.mouth = 1; h.blink = 1;
    RigPose air = h; air.rot = -45; air.shF = -60; air.elF = 20; air.shB = -80; air.hipF = 40; air.knF = 60; air.hipB = 10; air.knB = 70; air.weap = 60;
    RigPose down; down.rot = -90; down.head = -10; down.shF = -95; down.elF = 15; down.shB = -115; down.elB = 10;
    down.hipF = 6; down.knF = 12; down.hipB = -4; down.knB = 22; down.weap = 0; down.blink = 1;
    C["knockback"] = {1.f, false, {K(0, h), K(.35f, air), K(.7f, down, 2), K(1, down)}}; }
  // 12. getting up: roll to a knee and rise
  { RigPose down; down.rot = -90; down.shF = -95; down.shB = -115; down.hipF = 6; down.knF = 12; down.knB = 22; down.blink = 1;
    RigPose knee = g; knee.plant = 0; knee.rot = -8; knee.spine = 30; knee.hipF = 82; knee.knF = 118; knee.hipB = 12; knee.knB = 132; knee.shF = 40; knee.weap = 30;
    C["getup"] = {.55f, false, {K(0, down), K(.45f, knee), K(1, g)}}; }
  // 13. victory: sword raised to the sky, fist on the hip
  { RigPose v; v.spine = -2; v.chest = -5; v.head = -14; v.shF = 172; v.elF = 6; v.weap = -4; v.shB = 30; v.elB = 96; v.wrB = 20;
    v.plant = 1; v.footF = 12; v.footB = -12; v.dy = 2;
    RigPose v2 = v; v2.chest = -7; v2.shF = 176; v2.dy = 1;
    C["victory"] = {2.2f, true, {K(0, v), K(.5f, v2)}}; }
  // 14. defeat: knees buckle, then a fall
  { RigPose h = g; h.spine = -10; h.head = -20; h.blink = 1;
    RigPose kneel = g; kneel.plant = 0; kneel.spine = 30; kneel.head = 26; kneel.hipF = 70; kneel.knF = 120; kneel.hipB = 6; kneel.knB = 150;
    kneel.shF = 5; kneel.elF = 10; kneel.weap = 70; kneel.blink = 1;
    RigPose down; down.rot = -90; down.head = -14; down.shF = -100; down.shB = -120; down.hipF = 8; down.knF = 10; down.knB = 16; down.blink = 1;
    C["defeat"] = {1.4f, false, {K(0, h), K(.4f, kneel), K(.75f, down, 3), K(1, down)}}; }
  // 15. special: "Blue Edge" - the blade gathers light and is swung to release a wave
  { RigPose w = g; w.shF = 160; w.elF = 40; w.weap = 40; w.spine = -10; w.chest = -8; w.shB = 120; w.brow = 1;
    RigPose r = g; r.shF = 78; r.elF = -4; r.weap = -4; r.spine = 26; r.chest = 8; r.footF = 30; r.dy = 14; r.mouth = 1; r.brow = 1;
    C["special"] = {.8f, false, {K(0, g), K(.38f, w, 3), K(.5f, r, 2), K(.7f, r), K(1, g)}}; }
  // 16. ultimate: "Thinker's Verdict" - gather, spinning leap, overhead finisher
  { RigPose gather = g; gather.dy = 24; gather.spine = 22; gather.shF = 30; gather.elF = 90; gather.weap = 80; gather.brow = 1;
    RigPose spin = g; spin.plant = 0; spin.rot = -180; spin.hipF = 60; spin.knF = 90; spin.hipB = 30; spin.knB = 90; spin.shF = 120; spin.weap = 30;
    RigPose over = g; over.plant = 0; over.rot = -360; over.shF = 175; over.elF = 10; over.shB = 168; over.weap = 6; over.dy = -10; over.mouth = 1; over.brow = 1;
    RigPose slam = g; slam.rot = -360; slam.shF = 52; slam.shB = 44; slam.weap = -8; slam.spine = 40; slam.dy = 26; slam.footF = 34; slam.mouth = 1; slam.brow = 1;
    RigPose end = g; end.rot = -360;
    C["ultimate"] = {1.4f, false, {K(0, g), K(.22f, gather, 3), K(.4f, spin), K(.52f, over), K(.62f, slam, 2), K(.82f, slam), K(1, end)}}; }
  // casting / power stance (hero power)
  { RigPose c = g; c.shF = 150; c.elF = 10; c.weap = -10; c.shB = 100; c.elB = 20; c.head = -12; c.brow = 1;
    C["cast"] = {.4f, false, {K(0, g), K(1, c, 2)}}; }
  // story poses
  { RigPose st; st.plant = 1; st.footF = 10; st.footB = -10; st.shF = 14; st.elF = 24; st.weap = -60; st.shB = 8; st.elB = 14; st.head = -2;
    C["stand"] = {3.f, true, {K(0, st), K(.5f, [&] { RigPose q = st; q.chest = 1.5f; q.dy = .8f; return q; }())}};
    RigPose look = st; look.head = -18; look.neck = -6; look.chest = -3;
    C["look"] = {3.f, true, {K(0, look), K(.5f, [&] { RigPose q = look; q.chest = -1.5f; return q; }())}};
    RigPose kneel = st; kneel.plant = 0; kneel.spine = 12; kneel.hipF = 82; kneel.knF = 92; kneel.hipB = -2; kneel.knB = 162; kneel.weap = 60; kneel.dy = 28;
    C["kneel"] = {3.f, true, {K(0, kneel)}};
    RigPose bow = st; bow.spine = 36; bow.head = 20;
    C["bow"] = {3.f, true, {K(0, bow)}};
    RigPose raise = st; raise.shF = 170; raise.elF = 8; raise.weap = -6; raise.head = -14;
    C["raise"] = {3.f, true, {K(0, raise)}}; }
}

CharacterModel buildLysandros() {
  CharacterModel m;
  m.id = "lysandros";
  m.rim = sf::Color(150, 190, 255);
  bones(m);
  head(m);
  torso(m);
  cape(m);
  arm(m, ArmB, ForeB, HandB, kArmB, 20, .62f);   // far arm, in shadow
  arm(m, ArmF, ForeF, HandF, kArmF, 83, 1.f);
  leg(m, ThighB, ShinB, FootB, kLegB, 10, .62f);
  leg(m, ThighF, ShinF, FootF, kLegF, 50, 1.f);
  tabard(m);
  sword(m);
  // broad-shouldered heroic build: widen the torso, cloak and limbs around their own axes
  for (auto& sh : m.shapes) {
    float k = 1.f, cx = 0.f;
    switch (sh.bone) {
      case Spine: case Tabard: k = 1.18f; cx = 1.f; break;
      case Chest: k = 1.3f; cx = 1.5f; break;
      case Neck: k = 1.15f; cx = 2.f; break;
      case ThighF: case ShinF: k = 1.12f; cx = kLegF; break;
      case ThighB: case ShinB: k = 1.12f; cx = kLegB; break;
      case ArmF: case ForeF: k = 1.1f; cx = kArmF; break;
      case ArmB: case ForeB: k = 1.1f; cx = kArmB; break;
      default: break;
    }
    if (k != 1.f) for (auto& q : sh.pts) q.x = cx + (q.x - cx) * k;
  }
  for (auto& c : m.cloths) for (auto& a : c.anchors) a.x = 1.5f + (a.x - 1.5f) * 1.3f;
  animations(m);
  m.finalize();
  return m;
}

}  // namespace

const CharacterModel* modelFor(const std::string& id) {
  static const CharacterModel lysandros = buildLysandros();
  if (id == "lysandros") return &lysandros;
  return nullptr;
}

}  // namespace ig::rig
