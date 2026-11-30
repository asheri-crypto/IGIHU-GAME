# IGIHU — *Two hearts. Twenty shadows. One fate.*

**ASHERI PICTURES presents a story based game by ASHERI LUCKY DAVID**, Class Y2A, Rwanda Coding Academy.

A cinematic 2D fighting adventure set in Rwanda, written in **C++20** with **SFML 3**, embedded
**GLSL** shaders, **JSON** game data and a **Python** asset pipeline.

> Long ago, the people of the thousand hills (*imisozi igihumbi*) beat one sacred drum: the
> Drum of Unity (*Ingoma y'Ubumwe*). Then the Masked Herald broke it into five pieces, the fog
> (*igihu*) woke up, and twenty Shadows (*ibicucu makumyabiri*) seized Rwanda.
> Two guardians answer the call: **Lysandros, the Thinker** and **Keza, the Observer**.

## How to run

Requirements (Ubuntu/Debian): `g++` (C++20), `cmake`, SFML 3 (`libsfml-dev`), and optionally `python3-pil` for the asset tool.

```bash
./run.sh
```

The first launch composes the whole soundtrack in C++, which takes a few seconds. The audio is then
cached in `build/cache/`, so later launches are instant.

## Controls

| Action | Key | Kinyarwanda |
|---|---|---|
| Move / Dash | A D (double-tap to dash) | Genda / Iruka |
| Jump / Crouch | W / S | Simbuka / Unama |
| Block (Keza: tap just before a hit to **parry**) | Space | Kwirinda |
| Strike (3× combo) / Kick / Whirlwind | J / K / L | Gukubita / Umugeri / Imbaraga |
| Projectile (½ energy) | I | |
| **Hero power** (40 energy): Insight or Mark | U | Ubushishozi / Ikimenyetso |
| Ingoma drums | J K L (or A S D) | Ingoma |
| Pause / Fullscreen | Esc / F11 | Hagarara |

## What's in the game

- **A story in 5 acts with 20 levels**, set in real places: Kigali (Nyabugogo, Nyamirambo, Kacyiru,
  Mount Kigali), Nyungwe (the swamps, the Uwinka trail, the canopy walkway, Kamiranzovu), Lake Kivu
  (Rubavu, Karongi, the islands, Rusizi), Nyanza and Huye (the Huye hills, the Nyamagabe ridge, the
  old forge, Rukari Palace), and the Virunga volcanoes (the Musanze caves, Burera, the Bisoke
  crater, the Kalisimbi summit).
- **A general prologue, an intro for each act, and a story before and after every level.** Dialogue
  boxes show the speaker's portrait from the character art. Text is English first, with
  Kinyarwanda in brackets.
- **22 characters drawn as layered cut-out figures**, each with a face, hair (with physics), clothes,
  armour, crowns or masks, a cape (with cloth physics) and their own weapon (sword, spear, axe, mace,
  glaive, daggers, claws, fan, staff or orb).
- **2 heroes with different play styles**:
  - Lysandros: *Insight* slows time, and he sees enemy attacks coming.
  - Keza: *Mark* adds +60% damage, and she can *parry*.
- **20 villains with 19 different powers**: fire, ice (which can freeze you), poison, void drain,
  homing arcane bolts, shadow daggers, blood drain, fan gusts, ground eruptions, ice spikes, poison
  clouds, teleporting, iron shields, rage, healing (which you can interrupt), charges, shadow clones,
  darkness, and the final boss's **Mirror** (he copies *your* power).
- **Arena hazards**: rain, snow, ash, poison pools, falling rocks, lava geysers, frozen ground,
  darkness and wind gusts.
- **A difficulty curve that stays beatable**: each villain is stronger and smarter than the last.
  Every power is telegraphed (a cast label, glowing warning circles on the ground). After a loss you
  get a specific tip on how to beat that villain, and each loss adds an "Ancestors' blessing" (+12
  health on the next try).
- **The Ingoma rhythm game**: at the end of each act you play three traditional drums in time to
  restore a piece of the Drum of Unity. Each piece permanently makes both heroes stronger.
- **A world map of Rwanda** with fog over locked regions, a **villain codex** of all 20 portraits,
  and saved progress.
- **Graphics**: a dynamic 2D lighting shader (lights from magic, lava and eruptions, plus darkness
  powers), FXAA, bloom, heat haze on the volcano, a slow-motion colour grade, chromatic aberration
  on impact, film grain, parallax fog, weather particles, weapon trails and afterimages.
- **Audio**: 13 music tracks (a battle theme for each act, a final boss theme, menu, story and five
  drum-game backing tracks) and around 40 sound effects, all synthesised in C++. They are rendered
  on a thread pool, cached to disk, and the music ducks under voice-overs.

## Film-style features

- **Studio intro** in an old-film style: "Rwanda Coding Academy presents... a film by Asheri Lucky David".
- **The legend** opens with the storyteller's "Kera habayeho..." (once upon a time) in a sepia old-film look.
- **Animated journey before every level**, with narration at the bottom of the screen while the
  heroes travel: crossing the Nyabarongo, Rukarara and Rusizi rivers on wooden bridges, the Nyungwe
  canopy walkway, rowing across Lake Kivu and Lake Burera, campfire nights, the villain revealed far
  away on a ridge, and the final approach.
- **Intore dancers** celebrate every time a drum piece is restored.
- **Rolling movie credits** with the whole cast and their portraits.
- **A sound signature for every location**: Kigali night (crickets, distant dogs), Nyungwe forest
  night (crickets, frogs, owls), the Lake Kivu breeze and lapping water, Nyanza savanna wind with
  cattle and birds, and rumbling volcanoes with distant eruptions.
- **Dark, bass-heavy battle music**: 808 sub-bass, Reese bass, cinematic braams, a ticking clock,
  ingoma hits and risers.

## Painted characters and backgrounds

- **Characters** are the original artwork from *The Shattered Crown* roster, cut out by
  `tools/make_sprites.py` and animated in C++ as "living paintings" driven by the combat skeleton.
  You can switch between **PAINTED** and **ANIMATED CUT-OUT** in Settings.
- **Backgrounds** can be painted parallax layers (`assets/backgrounds/<place>/`). Glowing
  **recursive fractal trees** (a classic recursion example, inspired by preeti1205/fractal-trees)
  grow in every location.
- **Film cameras**: story scenes cut between wide, medium, close-up, over-the-shoulder, low-angle
  and crane shots.
- See `ART_REQUESTS.md` for the art that would make the game even better.

## Recorded sound packs (optional)

Fight sounds are synthesised, but recorded samples are used automatically if you add them. For
example, download Kenney's free **Impact Sounds** pack (CC0) from kenney.nl and unzip it anywhere
inside `assets/sfx/`. Files starting with `impactPunch_heavy`, `impactPunch_medium` and
`impactMetal_*` replace the hits and clashes, and several files of the same kind become random
variations.

## Languages used

| Language | Used for |
|---|---|
| C++20 | The engine and all game logic (`src/`) |
| GLSL | The post-processing and lighting shader, embedded in `src/Game.cpp` |
| JSON | All characters, stats, powers and story (`assets/data/game.json`), read by a hand-written recursive-descent parser (`src/Json.hpp`) |
| Python | The asset pipeline: portraits (`tools/make_portraits.py`) and full-body sprite cut-outs with flood-fill background removal (`tools/make_sprites.py`) |

## Data structures and algorithms

| Where | Technique |
|---|---|
| `Json.hpp` | Recursive-descent parser that builds a tree (`std::map` / `std::vector`) |
| `Data.cpp` | Hash maps (`std::unordered_map`) for string-to-enum lookups and id indexing |
| `Audio.cpp` | Thread pool with an atomic work index; disk cache; DSP (state-variable filters, Karplus-Strong delay lines, Freeverb comb and all-pass filters) |
| `Stage.cpp` | Particle object pool with a ring index; value noise and fBm terrain |
| `Fighter.cpp` | Forward kinematics; keyframe interpolation; Verlet cloth and hair; deques as bounded history (trails, afterimages) |
| `Mesh.hpp` | Batched triangle meshes, so each character is a single draw call |
| `Fight.cpp` | AI decision making with per-power cooldown maps; capsule collision (point-to-segment distance) |
| `Game.cpp` | Time-stamped input buffer (`std::deque`) for dash detection; finite state machines for screens and rounds |
| `Stage.cpp` (trees) | Recursive fractal tree generation (binary recursion with a size base case) |
| `tools/make_sprites.py` | BFS flood fill, connected-component labelling, per-column interpolation |
| `Rhythm.cpp` | Seeded procedural chart generation; nearest-note search within timing windows |

## Customising

- **Story, journeys and Kinyarwanda text:** edit `assets/data/game.json` (no recompiling needed).
  Journey scenes are `walk`, `river`, `bridge`, `boat`, `camp`, `reveal` and `approach`.
- **Voice-overs:** record `assets/voice/<voice id>.ogg`, for example `prologue_1.ogg`. The game plays
  it automatically and lowers the music.
- **New character art:** replace `art/characters_poster.webp` and run:

  ```bash
  python3 tools/make_portraits.py
  ```
