# Art requests for IGIHU

The game already uses the poster art, but these images would make it look even better. Drop
each file into the folder shown and the game uses it the next time it starts. No code changes
are needed.

## 1. Characters (`assets/sprites/<id>.png`)

The poster's name plates hide the legs, so the top-row characters stand in mist. For perfect
characters, make **each character alone**, with:

- a full body, head to feet, with nothing covered
- a **transparent background** (or plain flat grey)
- no text and no name plate
- the same outfit as on the poster, standing in a fighting stance and facing **right**

Save each one with its id, for example `fallen_count.png`. The ids are: lysandros, keza,
fallen_count, black_sorceress, shadow_assassin, warlord, crimson_lady, arcane_seer, dread_queen,
void_prince, iron_inquisitor, frost_enchantress, brigand_lord, plague_master, cult_leader,
ruin_knight, poison_priestess, ogre_chieftain, dancer_of_death, shadow_general, dark_alchemist,
masked_herald.

Then add a line for each new character to `assets/sprites/sprites.json`, for example
`"warlord": {"footX": <x pixel between the feet>, "fadedFeet": false}`.

**For real limb animation (best quality):** make each character as separate body-part images:
head, torso, upper arm, forearm, hand, thigh, shin and foot for each side, plus cape and weapon.
The C++ skeleton can then move every limb (like Spine or Shadow Fight).

## 2. Backgrounds (`assets/backgrounds/<place>/`)

Make up to five layers per place, each **wide (about 2400×1080)**. Only the sky layer should be
fully filled; every other layer should be on a **transparent background**:

| File | What it contains | Scroll speed |
|---|---|---|
| `sky.png` | sky, moon or sun, clouds (no transparency needed) | slowest |
| `far.png` | distant mountains or hills | slow |
| `mid.png` | closer hills, buildings, trees | medium |
| `near.png` | nearby ground details | fast |
| `front.png` | optional foreground leaves or rocks in front of the fighters | fastest |

The folders are `kigali`, `nyungwe`, `kivu`, `nyanza` and `kalisimbi`.

### Ready-to-use prompts (add "transparent background, separate layer, 2D game parallax layer" for every layer except the sky)

- **kigali**: "Kigali, Rwanda at night, rolling thousand hills covered with city lights, misty
  valleys, glowing moon, magical dark fantasy painting, cinematic, high detail"
- **nyungwe**: "Nyungwe rainforest in Rwanda at dusk, giant ancient trees, a canopy rope bridge,
  glowing bioluminescent mist, god rays, magical dark fantasy, painterly 2D game background"
- **kivu**: "Lake Kivu in Rwanda at sunset, calm silver water, fishermen's boats with long poles,
  misty islands, violet and orange sky, magical fantasy painting"
- **nyanza**: "Rwandan royal palace with a great thatched dome on green hills, Inyambo cattle with
  long horns, golden morning light and mist, fantasy painting"
- **kalisimbi**: "Virunga volcano Kalisimbi at night, glowing lava cracks, ash and embers in the
  air, dark red sky, dramatic magical dark fantasy background"

I don't download pictures from random websites, because the game will be sold and most online
images are copyrighted. Images you generate yourself, or ones marked CC0 or public domain, are safe.
