# PC graphics enhancements

> **TL;DR**
> - 15 options under **Tab → Graphics**. All **on** by default.
> - Saved in `sim_config_prj.ini` `[Graphics]`. Changes apply live.
> - DS build: untouched, original rendering.

## The 15 settings

| Menu name | Key | One line |
| --- | --- | --- |
| Richer day/night lighting | `EnhancedDayNight` | Smooth time-of-day blends + a color grade per time of day |
| Regional atmosphere | `RegionalAtmosphere` | Distance haze that fits the region |
| Smooth 3D edges | `Antialias3D` | MSAA + better downsampling |
| Correct lighting | `CorrectLighting` | Fixes the backend's light math, adds specular highlights |
| Environmental details | `EnvironmentalParticles` | Indoor lighting, cave atmosphere, moving cloud shade and particles |
| Soft character shadows | `SoftContactShadows` | Feathered blob under each character |
| Character cast shadows | `CastShadows` | Sprite-shaped sun shadow |
| Water shimmer and ripples | `WaterEffects` | Light bands, sparkles, rings when you move through water |
| Weather effects | `WeatherEffects` | Wind-driven rain, wet ground, puddles, low mist, drifting snow, blizzards, volcanic ash and sandstorms |
| Coherent night lighting | `NightLighting` | Real dusk/dawn, shadows fade at night |
| Night window and lamp glow | `NightGlows` | Windows, signs, lamps light up |
| Emissive bloom | `EmissiveBloom` | Soft halo around glowing things + reflections on water |
| BW2 Arena Upgrade | `HDBattleArenas` | Adds detailed scenery to BW2 battles |
| Arena reflections | `ArenaReflections` | Mirrors battlers on water and polished floors |
| Battle sprite lighting | `BattleSpriteLighting` | Tints BW2 battlers to match the time of day |

An older ini without these keys still gets them all on.

---

## What each one does

### Richer day/night lighting
- Crossfades the original lighting templates over **30 min** around each time boundary (shorter for short intervals).
- One outdoor color grade (`FieldVisuals_Grade`): exposure → saturation → contrast → split tone.
  - **Day:** original look.
  - **Dawn:** peach light, lavender shadows.
  - **Sunset:** warm light, cool shadows (not one sepia cast).
  - **Night:** dark blue, materials still readable.
  - **Rain:** duller, flatter. **Snow:** crisp.
- Glowing materials skip the grade. Haze gets graded with the scene.
- Midnight wraps smoothly. Interiors stay neutral.

### Regional atmosphere
- Distance haze by region:
  - forest/marsh → green mist
  - snow/mountain → cool haze
  - coast/lake → blue haze
  - cave → subdued haze
- Rain = cooler and denser. Dims at night. Foreground stays clear.
- **Not applied to:** buildings, authored fog, Flash darkness, blizzards, sandstorms, supernatural weather, Distortion
  World, encounter transitions, scenes that suspend area lighting, orthographic cameras.

### Smooth 3D edges
- Up to **4× MSAA** on the world target; color and fog resolve separately.
- Also averages the high-res scene when downsampling, so high internal resolutions win even without MSAA.
- Textures stay nearest-sampled. UI keeps its filters.
- **Fallback:** 2×, then none, on weak GPUs or when buffers would pass ~85 MiB each (~341 MiB total).
- At the default 10× the downsampling does most of the work. Want less GPU load? Use **2×–4×** with this on.

### Correct lighting
- Decodes signed 10-bit light/normal vectors properly (no truncation).
- Adds directional specular + the model's shininess table.
- Outdoor sun/moon direction is **fixed northwest** to match painted ground shadows. Colors still follow time.
- Interior and scripted light directions: unchanged.
- Scaled-up models (terrain at 32×) keep full light on faces toward a light, then ramp off within **20°**. No patchy
  lit/unlit faces.
- Only affects models that use hardware lighting.

### Environmental details

The existing `EnvironmentalParticles` key controls the whole effect. Older settings carry over.

- Windows cast daylight across the floor. Dust stays in the beam. At night the glass has a warm glow.
- Windworks terminals, servers and generators pulse independently. Pokémon Center equipment, Mart counters and
  Galactic tanks have local light pools.
- Fuego Ironworks has a warm palette and rising furnace sparks. The Old Chateau foyer has a shaft of moonlight.
- Caves and mines use cooler shadows and low mist. Water drips from the ceiling, in some corners more than in others.
  Drops burst on stone, where some have left small puddles. In water they throw up a bead, and rings spread to the bank.
  Light falls in through exits leading outdoors, warm by day and pale at night, and dust drifts and glints in it.
  Oreburgh Gate 1F has brief glints on rocks. Terrain sets distinguish caves from buildings and temples.
- Clear daylight brings moving cloud shadows to plains and coasts when the weather mist layer is free.
  Shadows keep drifting across route borders. When the region or weather changes, the tint, haze and shade
  blend over **1.5 s**, even if you turn back midway.
  Walking on sand kicks up dust.
- Petals come off the flowers of Floaroma Town and Floaroma Meadow, each in the color of the flower it left. Gusts carry
  them downwind until they settle on the ground or on other flowers, and walking or running through the flowers kicks up
  more. Pollen drifts up and glints, gold by day and pale at night. The petal is Petal Dance's, read from the ROM, and
  takes the same light as the flowers at any time of day.
- Gusts roll across the plains and coasts and lift leaves out of the tall grass. They tumble downwind, some looping
  once, then land and fade. The art is Razor Leaf's, read from the ROM and recolored to show against the grass.
- Waves reach the coasts. Swells roll in from the southeast every 4.6 s and break on the rocks in the water: spray
  shoots up, drops and mist drift off with the wind, and a ring of foam spreads and dissolves. Cliffs and sea walls get
  smaller splashes. On beaches some waves run past the game's own surf line, further up the sand in some places than in
  others, and leave it wet. They follow the surf animation's timing. The sea is roughest on Routes 223, 224, 226 and 230
  and around Sunyshore, and calm in the harbors of Canalave and Snowpoint. Rain, which only Route 213 gets, makes the
  waves bigger. Rivers and lakes stay still. The spray is Brine's, read from the ROM.
- In the snow, gusts lift glittering powder off the ground and the treetops and carry it out over ledges and water. Now and
  then a load of snow slides off a tree, bursts on the ground and leaves a bare streak that the wind dusts over again.
  Lake Acuity, the only snow area with clear weather, gets the most of it. While it snows on Route 216, in Snowpoint, at
  Acuity Lakefront and on Mt. Coronet there is less, and in a blizzard none. The lumps are Avalanche's, read from the ROM.
- In forests the leaves drop from the trees by day, swinging down to the forest floor. Fireflies come out at dusk,
  most of them over tall grass. They flash as they wander, light the ground below and feed the bloom. Rain splashes follow the weather.
- Effects use world coordinates and a separate visual clock. They consume no gameplay randomness.

### Soft character shadows
- Replaces the blob shadow with a feathered ellipse.
- Same anchor as the original (animation position, model bounds, time-based scale).
- Side-by-side shadows blend instead of cutting each other off (alternating polygon IDs).
- Jump → wider and fainter. Night → weaker. Indoors → fixed strength.
- On steps: tilts with the slope.
- Tall grass: still shows (the original blob stays hidden). Water, snow, mud, reflective floors: hidden.

### Character cast shadows
- The character's current sprite frame, laid flat as a silhouette, cast **southeast** like the painted building shadows.
- Shortest at noon (half the sprite height per axis), longer at sunrise/sunset, fades at dusk.
- **None** in rain, snow, other weather, at night, indoors, or on water.
- Crossing into other weather (e.g. rainy Route 215) fades it over **1.5 s**.
- How: redraw the sprite model with the billboard command skipped + a shear onto the ground. Works for every sprite and
  frame, no new assets.
- Edge softens away from the feet. Trees and ledges hide it. Tilts on steps.

### Water shimmer and ripples
- Soft light bands + pixel sparkles on collision-marked water.
- World space, on the DS pixel grid → no seams, matches the pixel art.
- Tile corners fade unless all 4 neighbours are water → never spills onto banks.
- Rings follow you through water; shores clip them. Bridges and waterfalls excluded.
- **Limits:** 2048 tiles per draw, 16 rings, particles in 25 nearby cells.
- Carries the scene's fog, so no unfogged holes.

### Weather effects
- **Snowpoint City, Acuity Lakefront and Route 216** have slow, swaying flakes. On the way into **Route 217**,
  the same flakes accelerate sideways as blowing powder and distant haze close in. The change
  takes 1.5 seconds and reverses if you turn back. Visibility varies with each gust.
  Turn off Weather effects for Platinum's original snow.
- **Route 227 and the approach to Stark Mountain** have slowly tumbling ash, smoke and occasional
  glowing cinders that rise against the falling flakes.
- **Route 228** has windblown sand. Gusts lift plumes of dust and reduce visibility in the distance.
  Ash and sand fade over **1.5 s** at clear route borders. Turn off Weather effects for the original visuals.
- **Eterna Forest and the forests of Fullmoon and Newmoon Island** have light falling through the canopy in place of
  the game's flat overlay and white fog. Shafts of light stand between the trees, and each ends in a leaf-shaped pool of
  light with small dapples around it. The pools stay in place and brighten and dim with their shaft's rays; trees,
  cliffs and characters catch the light too. It is white-gold by day, amber when the sun is low and blue at night.
  Turn off Weather effects for the original overlay.
- The shader rebuilds each pixel's world position and normal, so effects stay put as the camera moves.
- **Rain:**
  - On **Routes 212 South, 213 and 215**, rain falls in four layers, from drizzle far below the camera to drops right in
    front of it, and sweeps across the view in denser and thinner sheets. Drops burst on the ground and throw up small
    crowns of water. The land turns darker and bluer.
  - Heavy rain brings stronger gusts and drifting spray. Thunderstorms are denser and darker still, and lightning lights
    up the land and the puddles, with less of the original white flash over it.
  - **Puddles** gather in irregular hollows on level paths, sand and paving (`puddle_ground` in
    `res/pc_port/field_lights.txt`). They mirror the clouds and whatever stands behind them: characters, trees, rocks and
    signs. Drops leave rings in them, and so do your steps, which also splash. The ponds on Route 212 (`pond`) mirror too.
  - The mirror is drawn like the game's own reflections, turned over at the feet, because the camera looks down too
    steeply for a true one. It uses the last frame's picture, so things outside the view are missing from it.
  - The sea takes on the gray of the clouds, and water catches rings from the drops.
  - Rain fades in and out over **1.5 s** at route borders. Turning back reverses the fade. Puddles stay until the ground
    has dried. Turn off Weather effects for Platinum's original rain.
  - Wetting/drying takes **4.5 s** when you cross a weather border.
- **Mist** (low, settles in hollows):
  - Snow regions: drifting snow (more while it snows).
  - Forests, lakes, coasts: morning mist before sunrise, gone by mid-morning.
  - Rain: thin spray.
  - Thins shadows and shimmer instead of brightening them.

### Coherent night lighting
- Separate controls for sun/moon, painted shadow opacity, contact shadows, glow.
- **Dawn** 05:00–07:00. **Dusk** 18:00–20:00. Colors come from the grade above.
- Fade to **4%** at night: `h_kage` shadow materials, `shadowchip` under bridges and boardwalks.
- Tree shadows fade to **35%** (trees stay grounded):
  - `tshadow` grass tiles: the dark disc lifts toward the tile's lit corner color. Non-uniform tiles (Great Marsh grass)
    stay.
  - Tree atlases (`conttree_b`, `conttree2_b`, `tree01`, `tree04_2`, `tree2_01`): non-red texels inside the disc of a
    32×32 red-brown stump cell fade. Palm and Eterna gray stumps keep their discs.
- Everything else painted or untagged: unchanged.

### Night window and lamp glow
- Only **explicitly tagged** materials glow. Untagged never do.
- Glow skips daylight tint and keeps dark frame details.

**What glows:**

| Where | Material / prop |
| --- | --- |
| House glass | `h_mado` (warm) |
| Pokémon Center / Poké Mart signs + trim | `light_a`, `light2` |
| Houses the game already lights (Twinleaf, Sandgem; 40% dimmer there) | `light` / `Light` |
| Jubilife lit windows, red roof beacons | `c1_lamp01/02`, `lamp01` / `lamp03` |
| Jubilife street lamps (near-white texels only) | `c1_o02` |
| Hearthome / Amity Square globe lamps (near-white only) | `c5_light` |
| Canalave canal bollards | `c2_light_a/b` |
| Battle Frontier plaza lamps | `bf_light*` |
| Cycling Road downlights (Route 206 only) | lens `lambert14`, pool over `lambert13` |
| Stark Mountain lava (day **and** night, pulsing) | prop 584, `magma` |

**Tagged per prop model:** every Gym emblem · Veilstone Game Corner (crown sign + blinking door bulbs, the brightest at
bloom 3) · Sunyshore Market windows · Pokémon League emblem · Battle Frontier Tower/Hall/Factory/Arcade · Route 210
Café · Trainers' School emblem (yellow texels) · Jubilife offices, round tower, Global Terminal, Pokétch Co., the
flickering TV screen.

**Special ones:**
- Vista Lighthouse: two beams every 8 s; the lantern flares when a beam faces the camera.
- Cycling Road: glowing lens + a blooming cone down to a warm pool that follows the deck's height. On while the head
  or the pool is in view.
- Stark Mountain: glow + bloom by day on those two maps; the original ash haze remains when Weather effects is off.

**Light pools** (characters in them get warm light, up to 70% near the source):
- All 16 Jubilife street lamps, 12 Cycling Road lights, Eterna `c4_h01` round window (tile **317,520**), Pokémon
  Center entrances.
- Walls are **not** relit (see [Not done yet](#not-done-yet)).

#### The light table
- File: `field_lights.txt` in the game folder. Source: `res/pc_port/field_lights.txt` (format at the top).
- Lists: fading shadows, glowing materials, puddle ground, water, lamps in land meshes, prop lights, maps that glow by
  day, homes whose windows [go dark at night](living_world.md#towns-at-night). Entries can be scoped to a map or prop.
- **Developer → Reload light table** re-reads it live. Errors are shown by line and the old table stays.
- Missing file → built-in copy. The build copies the source over when it changes.

### Emissive bloom
- Halo follows the real shape: Center trim looks like neon, windows and lamps glow.
- Pipeline: emission buffer (occluded by nearer surfaces) → box filter to one texel per DS pixel → 6 half-res blur
  levels → screen-blend onto the 3D layer after fog.
  - Same halo size and blur cost at any internal resolution.
  - UI, menus, text and 2D sprites are never touched. No clipping to white.
- Night field frames only (plus the lava maps by day).
- Per-material strength in the table: **2** windows/lamps, **0.85** big Center/Mart signs. Peak: `FIELD_BLOOM_PEAK`.
- Bloom off → windows and the Center logo keep their original small halos.

**Water reflections** (needs water shimmer + night glows):
- Lamps, windows, signs and bollards make wavy columns on the water below them, in their own color.
- libntr records glowing polygons (merged per ~1 tile) and level water (`sea`, `lake`, `asasea`, `bf_lake`) each frame,
  on screen or not.
- 48 lights nearest screen center. Bank lamps within 12 units reflect 9 units onto the water; lights further back
  don't.
- Column: dashes on the DS pixel grid, ≤ ~3 tiles long, shifting 6×/s, catching on the painted wave crests, tapering,
  white at the start with a colored haze.
- Uses last frame's data in world space; the delay doesn't show.

---

### BW2 battles

On routes with a water background, including Route 213, battles in grass or on sand use the beach arena. Surf and fishing battles there keep the open sea. This applies with the arena upgrade on or off.

- **BW2 Arena Upgrade** is on by default. It applies when **General → BW2 battle visuals** is enabled. Turn it off to restore the original BW2 scenery. Your resolution and reflection preferences are saved either way.

  Cynthia's first battle and rematch use the Sinnoh Champion room with its glass elevator, illuminated cubes and teal-ringed court. When the room loads in the overworld, the upgrade gives its elevator the same graphite platform and teal lighting. Other League elevators keep their original colors.

  Iris always keeps her original BW2 starry arena. The Distortion World keeps the upgraded star field.

  Cave and Cave 2 use the local stone colors, from blue-grey at Mt. Coronet to brown at Oreburgh Gate and red at Stark Mountain. Daylight spills through the entrance in Cave. In Cave 2, the passage winds between stacked ledges. The ice cave keeps its icy haze and crystals.

  **Arena resolution** defaults to Pixel 360p. Pixel 270p and 540p change the size of the scenery pixels. Each pixel averages four samples to reduce shimmer during camera movement. Sprites and menus keep their usual resolution.

  ![HD battle arena on the grass field](../images/hd_battle_arena_grass.png)

  The pixel presets share three **Graphics → Visual effects** controls with the overworld.

  - **Richer day/night lighting** brings golden skies and longer shadows to outdoor arenas from 16:00 to 20:00, strongest at 18:00. Overcast weather softens the sunset. Moonlight picks out the forest clearing and foliage at night.
  - **Night window and lamp glow** lights the windows and street lamps in both town variants through dusk and night.
  - **Environmental details** adds pollen in meadows and forests, falling leaves in forests and fireflies as daylight fades. Dust drifts through all three caves.

  BW2 samples the clock when a battle starts. To preview a different time, use **Developer → Game clock** for an exact time, or **Cycle time of day** for the lighting alone, before starting the battle. That preview leaves the gameplay clock alone.

  **Scenery and surfaces**

  - Ground: the texture's colors as a smooth gradient, with a painted detail
    texture on top (grass, dirt, sand, rock, snow, marble or forest floor;
    `res/bwbattle/arena`, built into the game). Rooms and towns cut it into
    slabs, polished in the rooms so that light lies on them as a soft sheen.
  - Sea: broad bands of color, moving highlights and ripples around the
    battlers update eight times a second.
    BW2's water platform (a disc with a 32-pixel wave texture) isn't drawn
    there: the Pokémon is in the open water, which ripples around it and
    mirrors it. On other fields that disc stays a pond.
  - Sky: smoothed, with cloud banks drifting along the horizon on the grass
    field, town, mountain and sea, and their shadows crossing the ground.
  - Platforms: smoothed, with a detail texture where one fits.
  - Grass: tufts in patches across grass fields, forests and mountains, and a
    ring of tall grass around a grass or earth platform. Such a platform is
    drawn as a patch with a ragged edge inside the ring, without its own rim,
    outline and small tufts. Blades are drawn in the shader as fanned, curved
    tufts, take the ground's color under them and sway in gusts.
  - Pokémon and trainers cast their animated silhouettes away from the sun
    in the backdrop. Without a visible sun, outdoor shadows swing left in the
    morning and right in the afternoon. A small soft shadow stays underfoot.
    Shadows shorten at night and indoors and fade when a sprite rises.

  `src/port/battle_arena.c` selects the field and platform effects.
  `src/port/arena_scenery.c` draws the pixel panoramas and scenery objects.
  The shading uses libntr field effects 30 to 35 (`SIM_SetArena`) and the overworld's particle and glow effects 4 to 7.
  The detail paintings were generated for this project and made tileable with
  `tools/scripts/make_arena_texture.py`.

- **Arena reflections** (with BW2 Arena Upgrade) mirrors Pokémon and trainers
  in the sea and in the rooms' polished floors and platforms. The view draws
  each sprite a second time, turned over about the line where it stands
  (`MCSSSys_DrawMirrored`), and libntr's field effect 35 blends it over the
  ground before the sprite itself is drawn: it fades with the height of what
  it shows, the sea's ripples shift and break it into streaks, and the sea's
  platforms hide it. A move that fades the arena to a color fades the images
  with it. Turning reflections off keeps the upgraded water and floors.

- **Battle sprite lighting** (with BW2 battle visuals) tints Pokémon and
  trainers with about half of the light the arena's ground gets, so they dim
  and cool at night and warm at dawn and dusk instead of keeping full daylight
  colors. Battles that the time of day doesn't light are unchanged. It works
  with or without BW2 Arena Upgrade (`BwArena_SpriteColor`).

**Graphics → BW2 Arena Upgrade** is on by default and applies when **General → BW2 battle visuals** is enabled. Turn the upgrade off for the original BW2 scenery.

**Arena resolution** controls the scenery independently of the sprites and HUD. Pixel 360p is the default (640×360 at 16:9). Choose 270p for coarser pixels or 540p for finer pixels.

In the pixel presets, outdoor clouds have stepped edges and the bright horizon takes on a blue tint. Both meadows use layered hills, wildflowers and sunlit clearings. Beach and desert battles use sand platforms for dry terrain with HD arenas enabled. Open water uses broad bands of color, short moving highlights and concentric ripples. The water updates eight times a second. **Arena reflections** still controls the reflections of Pokémon and trainers.

Outdoor battles use the time when the battle starts. Watch the shadows stretch across the grass at sunset, the town windows light up and moonlight filter through the forest canopy. **Environmental details** adds drifting pollen, falling leaves, fireflies and dust in caves. The [graphics notes](docs/visual_upgrades.md#bw2-battles) cover the lighting and particle controls.

The pixel presets use the current aspect ratio and never exceed the internal 3D resolution. With multisample antialiasing active, the arena keeps the simplified grass and textures at full internal resolution. The setting is stored as `ArenaHeight` under `[Graphics]` in `sim_config_prj.ini`.
  
## Edge cases

- Forests with the dappled overlay and outdoor lakes get outdoor lighting, even though their map headers say cave.
- If game logic is paused in the Tab menu, resume it to see time or effect changes.

## Debug tools (Tab → Developer)

- **Game clock:** any exact date and time, for the whole game ([living_world.md](living_world.md#testing)).
- **Cycle time of day:** Night (00:00) → Dawn (06:00) → Day (12:00) → Sunset (18:00) → Real time.
  - Cosmetic only. Saved time, encounters and clock gameplay use the real clock.
  - Resets on restart. **Use real time** snaps back.
- **Show emission only:** see what glows.
- Counters: particles, water tiles, ripples, AA allocation, night sources.
- **Measure water timings:** async GPU queries for shimmer + CPU submission time.
- **Measure frame timings:** CPU work, frame time, GPU time + result age, renderer.
  - CPU and GPU overlap: don't add them up.
  - High frame time but low CPU and GPU → swap/pacing/waiting, not rendering.
  - GPU near 16.67 ms → GPU-bound.
  - Large result age → that sample is from an older frame.

## Where to compare

| Feature | Go here |
| --- | --- |
| Atmosphere | Eterna Forest, Snowpoint: look at the far trees. Cities are lighter on purpose. |
| Smooth edges | Jubilife/Canalave roofs, lamp posts, fences at 2×–4×. |
| Correct lighting | Building faces, trees, rotating 3D models. Try with richer day/night off first. |
| Environmental details | Valley Windworks terminals, Fuego furnace, Twinleaf windows, Oreburgh Gate exits and Eterna Forest at night. |
| Contact shadows | Town pavement with NPCs. Walk, jump, toggle. |
| Cast shadows | Jubilife central crossing, day and sunset. |
| Water | Canalave canal, Lake Verity shore. Surf or wade for rings. |
| Weather | Walk west from Route 215 (`382:578:597`) into Route 210 and turn back. Check `field.weather` on Route 212 South (2 for rain, 3 for heavy rain, 4 for thunderstorms). Lake Verity / Eterna outskirts at dawn for mist. Walk north from Route 216 (`383:304:386`) into Route 217 and turn back mid-gust. |
| Ash and sand | Walk south from Route 227 (`403:755:318`) onto Route 226 and turn back. Check ash (weather 9) outside Stark Mountain (`262:741:248`) and sand (weather 10) on Route 228 (`406:781:365`) by day and night. |

**Full in-game pass:** town at dawn and sunset · Eterna Forest · snow route · coast · cave · Flash area · authored fog ·
Distortion World · native **and** wide view · battle/menu transitions · toggle each option while playing.

## Tests

```sh
python3 tools/scripts/test_field_visuals.py --build build_linux       # lighting archives, haze, MSAA, effect shaders
python3 tools/scripts/test_lighting_correctness.py --build build_linux # 10-bit normals, specular, shininess
python3 tools/scripts/test_terrain_coverage.py --build build_linux    # gap repair + compositor (--benchmark for 4K GPU time)
```

These run headless on Mesa via SDL's offscreen driver.

## Benchmarks

Close every other game window first: anything else on the GPU ruins the numbers.

```sh
# Night: per-effect cost in Jubilife, Eterna, Canalave, Cycling Road, Route 215 rain
python3 tools/scripts/benchmark_field_night.py --build build_linux \
  --scales 3 10 --width 3840 --height 2068 --output /tmp/night-benchmark.json
# --scenes Jubilife Eterna ... · --repeats N (default 2) · --baseline /path/to/old/main

# Water: off/on alternated, median + p95
python3 tools/scripts/benchmark_field_water.py --build build_linux --output /tmp/water-benchmark.json
```

- Night: an effect's cost = night with everything − night without that effect.
- If repeats (`gpu_by_repeat`) disagree by more than an effect's cost, the run was disturbed. Run it again.
- Last measured water results: [water_performance.md](water_performance.md). As of October 2026 every night scene
  fit in a 60 FPS frame at 3× and 10× with everything on.

---

## How it's built

- **Game side:** `src/port/visuals/field_visuals.c`. The field picks region, time and whether the scene qualifies;
  every frame starts neutral until the field opts in.
- **Backend:** libntr, pinned in `subprojects/libntr.wrap`. The shader applies tint and haze before authored fog.
- **Gap repair:** at internal resolution 1 with MSAA off, a 448×384 pass fills isolated empty pixels inside opaque
  terrain (black specks at mesh T-junctions). Bigger openings and translucent pixels stay. Cost doesn't grow with
  window size.
- **Water draw path:** one scan per candidate tile, batched native geometry reusing one GPU vertex buffer. GPU timers
  are opt-in and async.

## Not done yet

- Walls and terrain aren't relit by lamps. Needs libntr to keep world positions + normals to the fragment shader;
  today it lights vertices on the CPU.
- No shadow maps. Cast shadows are sheared sprites, so buildings and props cast nothing new, and the sun stays fixed
  northwest.

**Rules for future work:**
- Keep nearest sampling and pixel art. No scene lighting or bloom on UI, menus, text.
- Only fade **tagged** shadow materials. Painted shadows need masks or clean textures. Never guess from dark pixels.
- No double shadows: replace an authored shadow only where the replacement exists.
- Budget: ~**2 ms** extra GPU at 3× for any new lighting or shadow pass (measure with the night benchmark).
