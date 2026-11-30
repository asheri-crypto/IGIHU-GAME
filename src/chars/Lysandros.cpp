// IGIHU - LYSANDROS, "The Thinker". Built entirely from C++ vector geometry.
// Reference: The Shattered Crown roster art (design blueprint only).
//
// Design space: the character faces right, the hip centre is (0,0), y grows downward and the
// ground is at y = +120. Every shape is attached to one bone of the shared humanoid rig.
#include "../rig/CharacterRig.hpp"

namespace ig::rig {

namespace {

// ---------------------------------------------------------------- palette
const sf::Color kSkin(108, 68, 46), kSkinDark(86, 52, 36), kLip(84, 46, 36), kHair(24, 19, 18), kHairHi(64, 56, 60);
const sf::Color kNavy(30, 38, 80), kNavyDeep(18, 22, 50), kTrouser(26, 32, 66), kRoyal(40, 72, 190), kLining(18, 26, 72);
const sf::Color kShirt(230, 228, 224), kShirtShade(196, 196, 204), kGold(214, 168, 74), kBronze(168, 116, 54);
const sf::Color kLeather(110, 64, 34), kGlove(58, 38, 28), kBoot(44, 30, 24), kSteelNavy(54, 64, 104), kBlade(196, 204, 218);
const sf::Color kGem(90, 160, 255), kInk(20, 12, 10), kWhiteEye(238, 232, 222), kIris(70, 40, 22);

sf::Color dark(sf::Color c, float k) { return sf::Color(std::uint8_t(c.r * k), std::uint8_t(c.g * k), std::uint8_t(c.b * k), c.a); }
std::vector<V2> shift(std::vector<V2> p, V2 d) { for (auto& q : p) q += d; return p; }

void bones(CharacterModel& m) {
  auto& b = m.bones;
  b[Root]   = {-1, {0, 0}, 0, 0};
  b[Spine]  = {Root, {0, 0}, -90, 30};
  b[Chest]  = {Spine, {0, -30}, -90, 44};
  b[Neck]   = {Chest, {1, -74}, -90, 12};
  b[Head]   = {Neck, {1, -86}, -90, 30};
  b[ArmF]   = {Chest, {-1, -67}, 90, 46};
  b[ForeF]  = {ArmF, {-1, -21}, 90, 40};
  b[HandF]  = {ForeF, {-1, 19}, 90, 14};
  b[ArmB]   = {Chest, {-5, -67}, 90, 46};
  b[ForeB]  = {ArmB, {-5, -21}, 90, 40};
  b[HandB]  = {ForeB, {-5, 19}, 90, 14};
  b[ThighF] = {Root, {3, 2}, 90, 56};
  b[ShinF]  = {ThighF, {3, 58}, 90, 52};
  b[FootF]  = {ShinF, {3, 110}, 0, 22};
  b[ThighB] = {Root, {-3, 2}, 90, 56};
  b[ShinB]  = {ThighB, {-3, 58}, 90, 52};
  b[FootB]  = {ShinB, {-3, 110}, 0, 22};
  b[Weapon] = {HandF, {-1, 30}, 90, 103};
  b[Tabard] = {Root, {9, -24}, 90, 70};
}

// ---------------------------------------------------------------- head and face
void head(CharacterModel& m) {
  // neck with the shadow cast by the jaw
  m.addSmooth(Neck, 58, Skin, kSkin, {{-5, -75}, {5, -75}, {6.5, -82}, {7, -88}, {-1, -90}, {-5.5, -86}}, .8f);
  m.addSmooth(Neck, 59, Skin, kSkinDark, {{1.5, -87.4}, {8.5, -86.6}, {6, -83.6}, {1, -84.3}}, 0).shade = .2f;
  // skull, face profile (3/4 view facing right): brow, nose, lips and chin in one silhouette
  auto& face = m.addSmooth(Head, 62, Skin, kSkin,
      {{-11, -100}, {-12.2, -110}, {-6, -117.5}, {3, -119}, {10, -115.5}, {13.6, -109}, {14.6, -104}, {14.8, -102},
       {17.5, -97.6}, {15.7, -96}, {15.4, -94.8}, {16, -93.6}, {15.2, -92.6}, {15.7, -91.5}, {14.3, -89.7},
       {13.6, -87.5}, {10.5, -86.2}, {3, -88}, {-3, -91}, {-6.5, -95}}, .8f, 5);
  face.c1 = sf::Color(122, 80, 54); face.gA = {-10, -100}; face.gB = {15, -100};
  // ear
  m.addEllipse(Head, 63, Skin, kSkin, {-2.6f, -99}, 2.8f, 4.3f, -10, .5f);
  m.addEllipse(Head, 64, Flat, sf::Color(74, 44, 30), {-2.3f, -99}, 1.3f, 2.5f, -10, 0);
  // sculpting: cheekbone light, cheek hollow, jaw shadow, temple
  m.addSmooth(Head, 64, Skin, sf::Color(132, 88, 60, 150), {{6, -100}, {11, -100.5}, {13, -98.5}, {9, -97.5}}, 0).shade = .2f;
  m.addSmooth(Head, 64, Skin, sf::Color(80, 48, 34, 120), {{5, -96}, {10.5, -95.5}, {12.6, -92}, {9, -90}, {5, -92}}, 0).shade = .2f;
  m.addSmooth(Head, 64, Skin, sf::Color(76, 46, 32, 110), {{-4, -91.5}, {4, -88.6}, {11, -87.2}, {6, -89.5}, {-2, -93}}, 0).shade = .2f;
  // near eye: white, iris, pupil, highlight, lash line, lower lid
  auto& eye = m.addSmooth(Head, 65, Flat, kWhiteEye, {{5.6, -102.6}, {7.6, -104.3}, {10.6, -104.4}, {12.6, -103}, {10.8, -101.4}, {7.6, -101.3}}, .45f, 4);
  eye.tag = EyesOpen;
  m.addEllipse(Head, 66, Gem, kIris, {9.9f, -102.85f}, 1.75f, 1.9f, 0, 0).tag = EyesOpen;
  m.addEllipse(Head, 67, Flat, sf::Color(10, 8, 8), {10.1f, -102.85f}, .85f, .9f, 0, 0).tag = EyesOpen;
  m.addEllipse(Head, 68, Flat, sf::Color(255, 255, 255), {10.6f, -103.6f}, .45f, .45f, 0, 0).tag = EyesOpen;
  m.addStroke(Head, 69, Flat, kInk, {{5.2, -102.7}, {7.4, -104.7}, {10.6, -104.9}, {13.2, -103.2}}, 1.25f, .6f).tag = EyesOpen;
  m.addStroke(Head, 66, Flat, sf::Color(80, 50, 35), {{7, -101.1}, {9, -100.9}, {11.4, -101.1}}, .4f, .3f);
  m.addStroke(Head, 69, Flat, kInk, {{5.4, -102.6}, {9, -102}, {13, -102.7}}, .9f, .6f).tag = EyesClosed;
  // far eye, partly hidden behind the nose bridge
  m.addSmooth(Head, 65, Flat, kWhiteEye, {{15.3, -102.8}, {16.4, -103.9}, {17.2, -103.3}, {16.6, -102.2}}, .35f, 4).tag = EyesOpen;
  m.addEllipse(Head, 66, Gem, kIris, {16.3f, -103}, .8f, .9f, 0, 0).tag = EyesOpen;
  // eyebrows: calm and battle-focused
  m.addStroke(Head, 70, Hair, kHair, {{4.6, -106.1}, {8.5, -107.6}, {13.6, -106.6}}, 2.5f, 1.3f).tag = BrowCalm;
  m.addStroke(Head, 70, Hair, kHair, {{4.8, -106.8}, {9, -106.9}, {13.6, -105.2}}, 2.2f, 1.2f).tag = BrowAngry;
  m.addStroke(Head, 70, Hair, kHair, {{15, -106.5}, {16.4, -106.6}, {17.7, -105.9}}, 1.3f, .7f);
  // jawline, eyelid crease and laugh line give the face an adult, determined look
  m.addStroke(Head, 66, Skin, sf::Color(70, 40, 28, 200), {{-3.5, -92}, {3, -88.6}, {9.5, -87}, {13.2, -87.8}}, .9f, .5f);
  m.addStroke(Head, 69, Flat, sf::Color(60, 34, 24, 200), {{6.4, -104.9}, {9.4, -105.9}, {12.4, -104.9}}, .45f, .3f).tag = EyesOpen;
  m.addStroke(Head, 66, Skin, sf::Color(74, 44, 30, 170), {{13.3, -96.2}, {12.6, -94.2}, {12.1, -92.4}}, .55f, .3f);
  m.addStroke(Head, 66, Skin, sf::Color(130, 84, 60, 150), {{10, -100.2}, {12.8, -99.8}}, 1.2f, .6f);
  // nose: bridge shadow, nostril, tip highlight
  m.addStroke(Head, 66, Skin, sf::Color(76, 46, 32, 190), {{13.8, -103.4}, {15.4, -100.8}, {16.7, -98.5}}, .9f, .5f);
  m.addEllipse(Head, 67, Flat, sf::Color(40, 22, 16), {15.3f, -96.3f}, .95f, .55f, 15, 0);
  m.addEllipse(Head, 67, Skin, sf::Color(146, 100, 72, 160), {16.4f, -98.4f}, .9f, .7f, 0, 0).shade = .2f;
  // mouth: closed (calm) and open (battle cry)
  m.addEllipse(Head, 66, Skin, sf::Color(80, 44, 34), {14.2f, -93.8f}, 1.5f, .5f, 0, 0).tag = MouthClosed;
  m.addEllipse(Head, 66, Skin, sf::Color(98, 58, 46), {14.f, -92.2f}, 1.8f, .85f, 0, 0).tag = MouthClosed;
  m.addStroke(Head, 67, Flat, sf::Color(52, 28, 22), {{12.6, -93.1}, {14.2, -93}, {15.4, -93.2}}, .7f, .5f).tag = MouthClosed;
  m.addEllipse(Head, 66, Flat, sf::Color(40, 14, 14), {14.2f, -92.5f}, 1.9f, 1.5f, 0, .3f).tag = MouthOpen;
  m.addEllipse(Head, 67, Flat, sf::Color(235, 230, 220), {14.4f, -93.5f}, 1.4f, .45f, 0, 0).tag = MouthOpen;
  // hair: a dark volume plus springy curls along the silhouette
  m.addSmooth(Head, 72, Hair, kHair, {{14, -110}, {12.5, -115.5}, {7, -120.5}, {-1, -122.5}, {-9, -121}, {-14.5, -116},
                                      {-15.5, -108}, {-13.5, -100}, {-9.5, -96.5}, {-7.5, -101}, {-4, -106}, {1, -109.5},
                                      {7, -110.5}, {11, -109}}, .9f, 5);
  const V2 curls[] = {{13, -111.5}, {10.5, -114.5}, {12.8, -116.4}, {8, -118.6}, {4, -121}, {0, -122.6}, {-4, -123.2},
                      {-8, -122}, {-11.6, -119.5}, {-14.2, -115.8}, {-15.6, -111.4}, {-16, -106.6}, {-15, -102},
                      {-12.6, -98.6}, {6, -122.6}, {1.6, -124.8}, {-3, -125.6}, {-7.6, -125}, {11.4, -119.6}, {15, -112.5},
                      {9, -112.2}, {-11, -125.4}};
  int k = 0;
  for (V2 c : curls) {
    float r = 2.3f + float((k * 37) % 11) / 10.f;
    auto& cs = m.addEllipse(Head, 73, Hair, k % 3 == 0 ? sf::Color(30, 24, 22) : kHair, c, r, r * .85f, float(k * 47 % 180), .55f);
    cs.bounce = .5f + float(k % 4) * .15f;
    if (k % 2 == 0) {
      auto& hi = m.addStroke(Head, 74, Hair, kHairHi, {c + V2{-r * .6f, -r * .2f}, c + V2{0, -r * .7f}, c + V2{r * .5f, -r * .3f}}, .6f, .3f);
      hi.bounce = cs.bounce;
    }
    k++;
  }
}

// ---------------------------------------------------------------- torso
void torso(CharacterModel& m) {
  // hips and trousers
  m.addSmooth(Spine, 30, Cloth, kTrouser, {{-10, 3}, {-11, -12}, {-10.5, -30}, {10.2, -30}, {10.8, -14}, {10.2, 3}, {0, 6}}, .9f);
  // pouch on the back hip
  m.addSmooth(Spine, 34, Leather, kLeather, {{-12.4, -24}, {-6, -24}, {-6.4, -13.5}, {-12, -14}}, .7f);
  m.addSmooth(Spine, 35, Leather, dark(kLeather, .8f), {{-12.6, -24.4}, {-5.8, -24.4}, {-6.6, -19}, {-12.2, -19.4}}, .5f);
  m.addEllipse(Spine, 36, Gold, kGold, {-9.3f, -19.6f}, .9f, .9f, 0, .3f);
  // doublet, with a slight gradient towards the waist
  auto& doublet = m.addSmooth(Chest, 40, Cloth, kNavy,
      {{-10, -29}, {-11.5, -46}, {-12, -60}, {-9, -71}, {-3, -74.5}, {5, -75}, {11, -69}, {13.5, -60}, {13, -48}, {10.6, -36}, {10.2, -29}}, .9f);
  doublet.c1 = kNavyDeep; doublet.gA = {0, -75}; doublet.gB = {0, -29};
  // shirt opening and high white collar
  m.addSmooth(Chest, 41, Cloth, kShirt, {{4.5, -73.5}, {9.4, -73}, {7.4, -65.5}}, .4f);
  m.addSmooth(Chest, 44, Cloth, kShirt, {{2, -74}, {3.8, -79.6}, {9.6, -77.8}, {10.2, -73}, {6, -72}}, .6f);
  m.addStroke(Chest, 45, Cloth, kShirtShade, {{3.5, -75.5}, {6.5, -76.6}, {9.2, -75.6}}, .5f, .3f);
  // gold trim down the front edge and a vertical ornament with small diamonds
  m.addStroke(Chest, 42, Gold, kGold, {{10.2, -31}, {12.9, -48}, {13.4, -60}, {10.6, -69}, {6, -73.2}}, 1.2f, 1.f);
  m.addStroke(Chest, 42, Gold, kGold, {{11, -36}, {11.8, -48}, {12.4, -62}}, .7f, .6f);
  for (V2 d : {V2{11.6f, -44}, V2{12.2f, -54}})
    m.add(Chest, 43, Gold, kGold, {d + V2{0, -2.2f}, d + V2{1.3f, 0}, d + V2{0, 2.2f}, d + V2{-1.3f, 0}}, .3f);
  // crossed leather straps with rivets and the medallion where they meet
  m.addStroke(Chest, 43, Leather, kLeather, {{6, -72}, {-2, -52}, {-10, -33}}, 3.4f, 3.2f, .5f);
  m.addStroke(Chest, 43, Leather, dark(kLeather, .9f), {{-9, -70}, {1, -54}, {11, -38}}, 3.2f, 3.f, .5f);
  for (float t : {.15f, .3f, .7f, .85f}) {
    m.addEllipse(Chest, 44, Gold, kGold, lerp(V2{6, -72}, V2{-10, -33}, t), .6f, .6f, 0, 0);
    m.addEllipse(Chest, 44, Gold, kGold, lerp(V2{-9, -70}, V2{11, -38}, t), .6f, .6f, 0, 0);
  }
  m.addEllipse(Chest, 45, Gold, kGold, {-.4f, -56.3f}, 3.4f, 3.4f, 0, .6f);
  m.addEllipse(Chest, 46, Gold, dark(kGold, .75f), {-.4f, -56.3f}, 2.4f, 2.4f, 0, 0);
  m.addEllipse(Chest, 47, Gem, kGem, {-.4f, -56.3f}, 1.5f, 1.5f, 0, 0);
  // belt and ornate buckle
  m.addSmooth(Spine, 36, Leather, kLeather, {{-11.4, -23.8}, {11.2, -24.4}, {11.3, -30.6}, {-11.2, -30.2}}, .7f, 2);
  for (int i = 0; i < 4; i++) m.addEllipse(Spine, 37, Gold, kGold, {-8.f + i * 4.f, -27.3f}, .7f, .7f, 0, 0);
  m.add(Spine, 38, Gold, kGold, {{7.6, -27.4}, {10.6, -31.6}, {13.6, -27.4}, {10.6, -23.2}}, .6f);
  m.addEllipse(Spine, 39, Gem, kGem, {10.6f, -27.4f}, 1.2f, 1.2f, 0, 0);
}

// ---------------------------------------------------------------- cape (shoulder mantle + cloth)
void cape(CharacterModel& m) {
  auto& mantle = m.addSmooth(Chest, 76, Silk, kRoyal,
      {{-14.5, -57}, {-15.5, -70}, {-10, -78.5}, {-2, -81}, {5, -79.5}, {9.2, -75.5}, {8, -70.5}, {4, -68.6},
       {-2, -69.6}, {-8, -66}, {-11.2, -58}}, .9f);
  mantle.c1 = sf::Color(26, 50, 150); mantle.gA = {0, -81}; mantle.gB = {-12, -57};
  m.addSmooth(Chest, 77, Silk, kLining, {{2, -78.6}, {7.4, -76.4}, {5.4, -72.2}, {1, -74.2}}, .4f);
  m.addStroke(Chest, 77, Gold, kGold, {{-14.6, -58}, {-11.4, -58.4}, {-8, -66.2}, {-2, -69.8}, {4, -68.8}, {8, -70.6}}, .9f, .9f);
  m.addEllipse(Chest, 78, Gold, kGold, {6.4f, -71.4f}, 2.6f, 2.6f, 0, .5f);
  m.addEllipse(Chest, 79, Gem, kGem, {6.4f, -71.4f}, 1.3f, 1.3f, 0, 0);
  ClothDef c;
  c.bone = Chest; c.layer = 2;
  c.anchors = {{2, -80}, {-3, -80.5}, {-8, -78.5}, {-12.4, -74.5}, {-15.6, -68}, {-17, -60}};
  c.rows = 10; c.rowLen = 18.f;
  c.lengths = {1.f, 1.03f, .97f, 1.05f, .95f, 1.02f};
  c.outer = kRoyal; c.inner = kLining; c.trim = kGold; c.spread = 3.2f;
  m.cloths.push_back(c);
}

// ---------------------------------------------------------------- arms
void arm(CharacterModel& m, Bone up, Bone fore, Bone hand, float x0, int L, float k) {
  auto D = [&](sf::Color c) { return dark(c, k); };
  // puffed white shirt sleeve with two fold lines
  m.addSmooth(up, L + 1, Cloth, D(kShirt), shift({{-5, -66}, {-6.6, -52}, {-5.6, -36}, {-4.2, -24}, {3.8, -23}, {5.2, -36}, {6.2, -52}, {5, -66}, {0, -69}}, {x0, 0}), .8f);
  m.addStroke(up, L + 2, Cloth, D(kShirtShade), shift({{-3.5, -55}, {-2.6, -44}, {-3.2, -33}}, {x0, 0}), .7f, .3f);
  m.addStroke(up, L + 2, Cloth, D(kShirtShade), shift({{2.4, -50}, {3.2, -40}, {2.4, -30}}, {x0, 0}), .6f, .3f);
  // steel pauldron in two plates with gold trim
  m.addSmooth(up, L + 3, Steel, D(kSteelNavy), shift({{-7.5, -62}, {6.5, -62.5}, {6, -55.6}, {-7, -55.6}}, {x0, 0}), .7f, 2);
  m.addSmooth(up, L + 4, Steel, D(kSteelNavy), shift({{-8, -70}, {-1, -73.6}, {6.2, -70}, {7.2, -62}, {-.5, -59.4}, {-8.2, -62}}, {x0, 0}), .8f);
  m.addStroke(up, L + 5, Gold, D(kGold), shift({{-8.2, -62}, {-1, -59.4}, {7.2, -62}}, {x0, 0}), 1.1f, 1.1f);
  m.addStroke(up, L + 5, Gold, D(kGold), shift({{-7, -56}, {-.5, -54.6}, {6, -56}}, {x0, 0}), .8f, .8f);
  // forearm: shirt cuff, steel vambrace with gold bands and a diamond ornament
  m.addSmooth(fore, L + 1, Cloth, D(kShirt), shift({{-5.6, -24}, {4.6, -24}, {5, -16.6}, {-5.4, -16.6}}, {x0, 0}), .6f);
  m.addSmooth(fore, L + 2, Steel, D(sf::Color(44, 52, 86)), shift({{-5, -17}, {4.6, -17.6}, {4.1, 4}, {3.2, 15}, {-4, 15}, {-4.7, 4}}, {x0, 0}), .8f);
  m.addStroke(fore, L + 3, Gold, D(kGold), shift({{-5, -15.6}, {0, -16.4}, {4.6, -16}}, {x0, 0}), 1.3f, 1.3f);
  m.addStroke(fore, L + 3, Gold, D(kGold), shift({{-4, 13.6}, {0, 13.2}, {3.4, 13.6}}, {x0, 0}), 1.2f, 1.2f);
  m.add(fore, L + 3, Gold, D(kGold), shift({{-.3, -5}, {2, -1}, {-.3, 3}, {-2.6, -1}}, {x0, 0}), .4f);
  m.addStroke(fore, L + 3, Steel, D(sf::Color(120, 130, 168)), shift({{2.8, -12}, {2.6, 0}, {2.2, 10}}, {x0, 0}), .7f, .4f);
  // gloved fist with thumb and knuckle line
  m.addSmooth(hand, L + 5, Leather, D(kGlove), shift({{-4.6, 18}, {3.8, 18}, {5.6, 23}, {5, 30}, {2, 33.6}, {-3.6, 33}, {-5.2, 27}}, {x0, 0}), .7f);
  m.addStroke(hand, L + 6, Leather, D(sf::Color(36, 24, 18)), shift({{3.4, 23.5}, {3.8, 27.5}, {3.2, 31}}, {x0, 0}), .7f, .5f);
  m.addSmooth(hand, L + 6, Leather, D(kGlove), shift({{1.8, 19.6}, {6.2, 21.8}, {6.2, 25.8}, {3, 25}}, {x0, 0}), .5f);
}

// ---------------------------------------------------------------- legs
void leg(CharacterModel& m, Bone thigh, Bone shin, Bone foot, float x0, int L, float k) {
  auto D = [&](sf::Color c) { return dark(c, k); };
  m.addSmooth(thigh, L, Cloth, D(kTrouser), shift({{-9, 0}, {-9.6, 18}, {-8, 40}, {-6.5, 56}, {6.5, 57}, {8.2, 40}, {9.2, 18}, {8.6, 0}}, {x0, 0}), .9f);
  m.addStroke(thigh, L + 1, Cloth, D(kNavyDeep), shift({{-4, 14}, {-2.4, 30}, {-3, 44}}, {x0, 0}), .7f, .3f);
  // armoured greave and boot
  m.addSmooth(shin, L + 1, Gold, D(sf::Color(150, 104, 48)), shift({{-6.2, 58}, {7.2, 58}, {8.2, 72}, {7.2, 92}, {6.6, 108}, {-5.6, 108}, {-6.6, 92}, {-7.2, 72}}, {x0, 0}), .9f);
  m.addStroke(shin, L + 2, Gold, D(kGold), shift({{7.2, 60}, {7.6, 80}, {6.8, 106}}, {x0, 0}), 1.3f, 1.f);
  m.addStroke(shin, L + 2, Gold, D(kGold), shift({{-6.4, 61.2}, {0, 60.4}, {7.6, 61.2}}, {x0, 0}), 2.f, 2.f);
  m.addStroke(shin, L + 2, Gold, D(kGold), shift({{-5, 78}, {1, 84.5}, {7, 78}}, {x0, 0}), 1.f, 1.f);
  m.addStroke(shin, L + 2, Gold, D(kGold), shift({{-5.2, 90}, {1, 96}, {6.8, 90}}, {x0, 0}), .8f, .8f);
  // pointed knee cop
  m.addSmooth(shin, L + 3, Gold, D(kGold), shift({{-2, 50}, {6, 48.6}, {11.4, 55}, {7, 62}, {-1, 61}}, {x0, 0}), .8f, 4);
  m.addEllipse(shin, L + 4, Gem, D(kGem), {x0 + 5.f, 55.3f}, 1.1f, 1.1f, 0, 0);
  // shoe with sole and gold toe cap
  m.addSmooth(foot, L + 3, Leather, D(kBoot), shift({{-6, 104}, {6, 104}, {9, 108}, {18, 113}, {21, 117.6}, {20, 120}, {-6, 120}, {-7, 113}}, {x0, 0}), .9f, 4);
  m.addStroke(foot, L + 4, Leather, D(sf::Color(22, 14, 12)), shift({{-6, 119.4}, {8, 119.6}, {20, 119.4}}, {x0, 0}), 1.4f, 1.2f);
  m.addSmooth(foot, L + 4, Gold, D(kGold), shift({{15, 114}, {20.6, 117.4}, {20, 119.4}, {14, 119}}, {x0, 0}), .4f, 3);
  m.addStroke(foot, L + 4, Gold, D(kGold), shift({{-6.2, 106}, {0, 105}, {7, 106.6}}, {x0, 0}), 1.4f, 1.4f);
}

// ---------------------------------------------------------------- tabard and faulds
void tabard(CharacterModel& m) {
  // side panels (white with gold borders) over each thigh
  for (auto [bone, x0, L, k] : {std::tuple{ThighB, -3.f, 15, .72f}, std::tuple{ThighF, 3.f, 54, 1.f}}) {
    m.addSmooth(bone, L, Cloth, dark(sf::Color(224, 220, 208), k), shift({{-7.4, -3}, {7.6, -3}, {8.8, 22}, {-5.4, 26}}, {x0, 0}), .7f, 3);
    m.addStroke(bone, L + 1, Gold, dark(kGold, k), shift({{-7.2, -2}, {-6.6, 12}, {-5.4, 25}, {1.6, 24}, {8.6, 21.5}}, {x0, 0}), 1.f, 1.f);
  }
  auto& t = m.addSmooth(Tabard, 56, Cloth, kNavy, {{4, -25}, {13, -25}, {13.6, 10}, {12, 38}, {9.5, 46.5}, {6.6, 38}, {5, 10}}, .8f, 4);
  t.c1 = kNavyDeep; t.gA = {9, -25}; t.gB = {9, 46};
  m.addStroke(Tabard, 57, Gold, kGold, {{5, -24}, {5.6, 10}, {6.9, 37}, {9.5, 45.4}}, 1.f, 1.f);
  m.addStroke(Tabard, 57, Gold, kGold, {{12.4, -24}, {12.9, 10}, {11.8, 37}, {9.5, 45.4}}, 1.f, 1.f);
  m.addStroke(Tabard, 57, Gold, kGold, {{9, -14}, {9.2, 8}, {9.4, 30}}, .8f, .6f);
  for (float y : {14.f, 22.f, 30.f}) m.addStroke(Tabard, 57, Gold, kGold, {{7.4, y - 2}, {9.3, y + 1}, {11.2, y - 2}}, .7f, .7f);
}

// ---------------------------------------------------------------- sword
void sword(CharacterModel& m) {
  m.addEllipse(Weapon, 79, Gold, kGold, {-1, 20.4f}, 2.2f, 2.2f, 0, .5f);
  m.addSmooth(Weapon, 79, Leather, sf::Color(50, 30, 20), {{-2.2, 21.6}, {.2, 21.6}, {.4, 36.4}, {-2.4, 36.4}}, .5f, 2);
  for (float y : {24.f, 28.f, 32.f}) m.addStroke(Weapon, 79, Leather, sf::Color(32, 20, 14), {{-2.2, y}, {.3, y + 1.6f}}, .5f, .5f);
  m.addSmooth(Weapon, 80, Gold, kGold, {{-11.4, 37.4}, {-9.2, 35.4}, {-1, 36.4}, {7.2, 35.4}, {9.4, 37.4}, {7.2, 39.8}, {-1, 39.2}, {-9.2, 39.8}}, .7f, 4);
  m.addEllipse(Weapon, 81, Gem, kGem, {-1, 37.8f}, 1.3f, 1.3f, 0, 0);
  auto& blade = m.add(Weapon, 78, Steel, kBlade, {{-3.4, 39.6}, {1.4, 39.6}, {1.2, 118}, {-1, 133}, {-3.2, 118}}, .7f);
  blade.c1 = sf::Color(150, 160, 182); blade.gA = {-3, 40}; blade.gB = {1.4f, 40};
  m.addStroke(Weapon, 79, Steel, sf::Color(128, 138, 160), {{-1, 42}, {-1, 80}, {-1, 112}}, 1.1f, .6f);
  m.addStroke(Weapon, 79, Steel, sf::Color(240, 245, 255), {{.9, 42}, {.8, 80}, {.5, 118}}, .45f, .2f);
  m.weaponBase = {-1, 39.6f};
  m.weaponTip = {-1, 133};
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
  arm(m, ArmB, ForeB, HandB, -4.f, 20, .66f);   // far arm, in shadow
  arm(m, ArmF, ForeF, HandF, 0.f, 80, 1.f);
  leg(m, ThighB, ShinB, FootB, -3.f, 10, .66f);
  leg(m, ThighF, ShinF, FootF, 3.f, 50, 1.f);
  tabard(m);
  sword(m);
  // heroic build: widen torso, tabard, limbs and armour around each bone's axis
  for (auto& sh : m.shapes) {
    float k = 1.f, cx = 0.f;
    switch (sh.bone) {
      case Spine: case Chest: case Tabard: k = 1.24f; cx = 0.f; break;
      case ThighF: case ShinF: k = 1.16f; cx = 3.f; break;
      case ThighB: case ShinB: k = 1.16f; cx = -3.f; break;
      case ArmF: case ForeF: k = 1.14f; cx = -1.f; break;
      case ArmB: case ForeB: k = 1.14f; cx = -5.f; break;
      case Neck: k = 1.2f; cx = 1.f; break;
      default: break;
    }
    if (k != 1.f) for (auto& q : sh.pts) q.x = cx + (q.x - cx) * k;
  }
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
