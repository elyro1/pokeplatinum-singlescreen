# Pokémon Platinum Single-Screen

![Walking the rainy boardwalks on Route 212, Luxio using Thunderbolt against Gyarados at sunset, surfing on Route 222, and walking through snow on Route 216 at night](docs/gameplay-preview.webp)

Pokémon Platinum on PC, widescreen, on one screen.
This is a PC port of Pokémon Platinum. The focus here is a widescreen, single-screen experience, with adapted interfaces, expanded overworld rendering, and quality-of-life improvements.

You must provide your own dumped US Pokémon Platinum ROM (CPUE01). Game assets are extracted from that ROM on first launch. For the full experience, you also need a BW2 ROM.

## Start playing

You need a **dumped US Pokémon Platinum ROM (CPUE01)**. It is not included.

1. Download the ZIP for Windows or Linux from [Releases](https://github.com/elyro1/pokeplatinum-singlescreen/releases/).
2. Extract it into a new folder.
3. Put your Platinum `.nds` file in that folder, right next to the executable.
4. *Optional, recommended:* add a **US Black 2 or White 2** `.nds` too. This turns on BW2 battle visuals.
5. Run `main.exe` (Windows) or `main` (Linux).

Done. Assets extract by themselves on first launch. 
Press **Tab** for settings.

- **ROM filename?** Doesn't matter.
- **No ROM found?** A file picker opens. Choose your `.nds`.
- **Running slow?** Lower the internal resolution under Graphics.
- **Bug in this fork?** Use the [issue tracker](https://github.com/elyro1/pokeplatinum-singlescreen/issues).

## Features

- **Single-screen:** every screen reworked to play on just the top screen
- **Widescreen:** wider overworld view, adjusted world
- **Black 2 / White 2 style battles**
- **Three save slots:** pick one from the main menu
- **Pokétch in the in-game menu:** once you have it, switch apps with L/R, leave with B or X
- **Better graphics:** richer day/night lighting, improved model lighting, regional haze, smooth 3D edges, post-processing, soft character shadows
- **[Gameplay config](docs/gameplay_config.md):** independent gameplay rules for each save, so you can play how you want
- **[New-game setup and Nuzlocke](docs/nuzlocke.md):** pick each save's rules at New Game, including a Nuzlocke mode
- **[Shareable randomizer worlds](docs/randomizer_seeds.md):** play a friend's world from its code, or the world of the day

Visual upgrades are **on by default**. Toggle them under **Tab → Graphics** ([graphics notes](docs/visual_upgrades.md)).

## Keys

| Key | Does |
| --- | --- |
| **Arrow keys** | Move / navigate (D-pad) |
| **Z** | Confirm / interact (A) |
| **X** | Cancel / run where available (B) |
| **C** | Open / close the in-game menu (X) |
| **V** | Use a registered item (Y) |
| **Q** / **E** | L / R, or previous / next Pokétch app |
| **Enter** | Start |
| **Right Shift** | Select |
| **Tab** | Settings and debug tools |
| **F1** | Settings, even if you remapped Tab |
| **+** | Swap screens in vertical, horizontal or large-screen layouts |
| **Left Shift** (hold) | Fast-forward (5× by default) |
| **F11** | Fullscreen |
| **Left mouse** | Touch, where the screen supports it |

Remap keys under **Tab → Controls → Keyboard**. Existing settings keep your old bindings. **F1** is reserved for settings. The default **+** shortcut also works with **Shift + =** and the numeric keypad. Set `SwapScreensKey=0` under `[PAD]` in `sim_config.ini` to disable it.

### Pokétch controls

Open the Pokétch from the in-game menu. Use **L/R** to switch apps, **Start** to pick an app, and **B** or **X** to leave.
In widescreen, the Pokétch has solid gray sides. Turn off **Tab → Speed & text → Widescreen Pokétch** to restore the gradient.

| App | Controls |
| --- | --- |
| Memo Pad, Roulette | Move the crosshair with the D-pad. Hold **A** to draw or press **A** over a tool or button. |
| Marking Map | Hold **A** on a marker, move it with the D-pad, then release **A** to drop it. |
| Friendship Checker | Move the crosshair over a Pokémon and hold **A** to see its reaction. |
| Dot Artist | Move one cell at a time with the D-pad. Press **A** to cycle shades or hold it while moving. |
| Matchup Checker, Kitchen Timer, Alarm Clock | Select a button with the D-pad and press **A**. Hold **A** on a time adjustment arrow to repeat. |
| Stopwatch | Press **A** to start or pause. Hold **A** to reset. |

<details>
<summary>Controller setup</summary>

- Found in **Tab → Controls → Controller**.
- Each direction has a Primary and a Secondary binding.
- Primary is the D-pad. Secondary is the left stick (axis 0 left/right, axis 1 up/down). Either one works for movement and menus.
- **Clear** removes a secondary binding.
- **Escape** cancels binding capture.
- Saved mappings are preserved, including cleared secondary bindings.
- Configurations without secondary bindings inherit the left-stick defaults.

**Touch cursor** is off by default. Turn on **Use controller for touch** in the Controller tab. Move the right stick to aim, then click and hold the stick to tap or drag. The ring turns from blue to orange while pressed. Move the mouse to switch back after releasing.

In single-screen mode the cursor appears on screens with mouse controls, including the Trainer Card and PC box panels. In dual-screen layouts it follows the touch panel, even when the screens are swapped.

For other layouts, select **Move stick right** and **Move stick down** and move the stick as prompted. Bind **Touch / drag** to an unused input. **Clear** restores automatic mapping for that row. Adjust **Cursor speed** for precision and raise **Axis deadzone** if the cursor drifts.

</details>

<details>
<summary>Single-screen Super Contests</summary>

### Single-screen Super Contests

- **Dress-up** — Drag an accessory onto your Pokémon or drag it back into the case to remove it. With the D-pad, select an item, press **A** to pick it up, move it, then press **A** to place it. **B** cancels a drag. **Y** cycles through worn items, including covered ones. Press **B** on a selected worn item to remove it.
- **L / R** change pages, **X** switches between accessories and backdrops, and **Start** opens the finish prompt. The item name, theme and timer sit above the stage. The accessory count is below the case.
- **Dance** — Follow the beat track. Click the top buttons, use the D-pad, or press **Y** for left, **X** for jump, **B** for front and **A** for right.
- **Acting** — Choose a move, then a judge. Click a choice or use the D-pad and **A**. **B** returns to the moves.
</details>
<details>
<summary>Single-screen editors and cooking</summary>

### Single-screen editors and cooking

Use the mouse or the mapped buttons. In Yes/No prompts, **A** chooses Yes and **B** chooses No.

- **Jubilife TV Gallery** uses the contest dress-up controls without a timer. Press **Start** to preview. Decline the first prompt to keep editing. The second prompt asks whether to save the design.
- **Ball Capsules** — Move the cursor with the D-pad. Hold **A** to drag a Seal and release to drop it. **L / R** change pages, **X** previews the throw, **Start** saves and **B** cancels.
- **Trainer Card signature** — Move with the D-pad and hold **A** to draw. Press **Start** to finish or **B** while drawing to leave the previous signature unchanged.
- **Poffins** — Stir in circles with the mouse or hold **Left / L** for counterclockwise and **Right / R** for clockwise. Follow the direction above the bowl. Hold **A** with a direction to accelerate, then release the direction to slow down. Keep the speed bar green.
</details>

<details>
<summary>Single-screen PC, badges, Poffin Case, Battle Arcade, Geonet and Game Corner</summary>

| Screen | Controls |
| --- | --- |
| PC → Compare Pokémon | Use **A** to set a Pokémon on one side, then highlight another. **X** opens the comparison. **L / R** switch between stats, contest conditions and moves. **B** returns to the box. Higher stats appear in green. Wide windows also show stats beside the box. |
| PC → Markings | **X** opens Find. Use **Left / Right** to select Item or a marking and **A** to toggle it. Filters stay active when you close the bar with **B**. Choose **Clear** to reset them. |
| Trainer Card | **X** opens the badge case. Select a badge with the D-pad. Tap **A** to hear it or hold **A** to polish it. You can also click a badge or rub it with the mouse. **B** returns to the card. |
| Poffin Case | **L / R** cycle through flavors and All. You can also click either side of the flavor name. |
| Battle Arcade | Press **A** or click **STOP** while the roulette is moving. |
| Global Terminal → Geonet | Rotate with the D-pad or drag the globe. **A** or a click changes zoom when available. **X** inspects a marker. **B** leaves the globe. |
| Veilstone Game Corner | **X** inserts coins. **Down** or **X** spins. Stop the left, middle and right reels with **Y**, **B** and **A**. During a bonus, the ring shows which reel Clefairy points to. Watch the moon beside the reels. **Start** exits between spins. |

</details>

## Local trading

Open the game twice and choose **different save slots**, or run it on two PCs on the same local network.
Bring at least two non-Egg Pokémon per party. In both games, go upstairs in a Pokémon Center, enter the
**Union Room** and accept the save prompt. Talk to the other trainer and choose **Trade**. Both players
confirm their offers. On a single screen, hold **X** to inspect the Pokémon while browsing or confirming.
Wait for the party screen to return in both games before leaving.

**Tab → Multiplayer** defaults to **Automatic**. Discovery runs only during a Union Room visit.
Each session pairs two games. Choose **This PC only** to keep both games on loopback, **Manual** for the
existing host and IPv4 controls, or **Disabled** to turn off automatic and manual connections.
Automatic LAN discovery uses IPv4 UDP broadcast on ports 2010–2017 and a dynamically assigned game port.
If your network blocks broadcasts, use Manual on both PCs and connect to the host on UDP 2009.

A slot marked **In use** is reserved by another instance. The lock releases when the game closes, even
after a crash, or returns to the title screen. If the connection drops during a trade, the game shows an error
and restarts at the save menu; continue from your last save. Each window shows its slot and trainer. Switch focus to control the other game.

## Settings (press Tab)

Out of the box: one screen, 60 FPS, Smooth battle pacing, Fast text, Fast HP/EXP bars. Speed correction is automatic at 60 FPS. Existing config files may override these.

| Page | What's there |
| --- | --- |
| **General** | Fullscreen, menu scale, master volume, [GBA Slot-2](#pal-park-migration), BW2 ROM selection, battle visuals, overworld encounters, Pokémon follower and **More features** |
| **Graphics** | Internal resolution, VSync, frame cap, [shader packs](docs/shader_packs.md), lighting, atmosphere, shadows, water, weather, bloom, BW2 Arena Upgrade |
| **Speed & text** | Fast-forward speed, fast wild intros (BW2), battle pacing, text speed, HP/EXP bar speed, low-HP beep toggle, Improved Pokétch, party Pokédex shortcut, single-screen bag |
| **Controls** | Keyboard and controller mappings, touch cursor, directions, deadzone, PC shortcuts |
| **Gameplay** | The loaded save's gameplay rules |
| **Help** | [Discovery journal](docs/living_world.md#rare-world-events), [legendary encounters](docs/gameplay_config.md#hidden-legendaries), mythical gifts, evolution, HMs and training |
| **Cheats & tools** | Cheats, Pokétch unlocks, Pokémon/item creation, map jumping |
| **Multiplayer** | Local discovery, manual connections, trainers and diagnostics |
| **Mods** | LayeredFS file replacements, individual mod toggles and load order |
| **Developer** | 30/60 FPS, screen layout and swap, 3D texture cache, graphics statistics, frame/GPU timings, lighting previews, assertions, build info, ImGui demo |

Under **General → More features**, choose **Customize...** for [Living world](docs/living_world.md), [local scenes](docs/living_world.md#local-scenes), weather, mounts and BW sprites.
**Enable all** and **Disable all** change only the available options in that submenu. Battle visuals, overworld encounters and the follower keep their own settings.

<details>
<summary>File replacement mods (LayeredFS)</summary>

1. Open **Tab → Mods** and choose **Create mods folder** if needed.
2. Put each mod in its own folder under `mods/` in the game directory. Keep the same paths as the extracted files. For example, a replacement for `graphic/pl_font.narc` goes in `mods/My Mod/graphic/pl_font.narc`.
3. Click **Refresh folders**, turn on **Enable mods**, and check the mods you want. Use the arrows to change priority. The first enabled mod containing a file wins.
4. Restart the game after adding, changing or removing files or editing the load order. Some archives stay in memory for the whole session.

LayeredFS is off by default. The switch is stored as `Enabled` in `[Mods]` in `sim_config.ini`. The game reads folder order and checkboxes from `mods.csv`. New folders start checked and appear alphabetically below saved entries. Uncheck **Enable mods** and restart to return to the original files.

Only whole files read through NitroFS can be replaced. If a replacement is missing, the game tries the next mod and then the base file. For a NARC archive, use a complete archive compatible with this port's patches. Extraction, startup patching, saves and settings stay separate from the mod folders.

</details>

<details>
<summary>Shader packs</summary>

Choose **Tab → Graphics → Create example pack** to try Sunprint. It adds bands of light to scenery, sharpens edges and warms highlights. The game writes editable GLSL files to `shaderpacks/Sunprint/` beside the executable. To install another trusted pack, put its folder under `shaderpacks/` and open the **Shader pack** list.

**3D world** keeps menus, dialogue and character sprites clear. **Whole screen** applies post-processing to the game UI too. **Live reload** previews saved edits. If a shader fails, the game returns to the built-in shaders and displays the error under **Graphics**. Select **Built-in** to turn packs off.

See [Writing shader packs](docs/shader_packs.md) for the file format, examples and troubleshooting.

</details>

<details>
<summary>Graphics statistics and the 3D texture cache</summary>

Enable **Tab → Developer → Graphics statistics overlay** to see FPS, frame time and CPU render time while playing. The overlay counts 3D draw calls, submitted triangles, texture cache hits, uploads and evictions per frame. The last line shows the cached texture count, estimated GPU storage and encoded source data size. These totals exclude other GPU resources. The overlay is off by default.

Open **Tab → Developer → View 3D texture cache**. Select a thumbnail for a larger preview, dimensions, format, memory use and CRC32 checksums. Switch between checkerboard, dark and white backgrounds to inspect transparent pixels. Filter by DS texture format or sort by newest, largest or most recently used.

The viewer shows textures held by the 3D renderer, including preloaded textures and ones from earlier scenes. Turn on **Pause while open** to hold the scene still while browsing. Press **Esc** to return to Developer or **Tab** to resume the game.

</details>

<details>
<summary>Speed & text options</summary>

| Setting | Options |
| --- | --- |
| Battle pacing | **Smooth:** original effect timing with sprite interpolation. **Quick:** faster effects. **Turbo:** 3× effects, minimal pauses, near-instant fades. |
| Text | Normal, Fast, Faster, Instant. Overrides the in-game setting, in and out of battle. |
| HP/EXP bars | Normal, Fast, Faster |
| Party Pokédex shortcut | On by default. Choose Pokédex above Cancel to view a party member’s entry. Press B to return to the same party slot. |

Works with both Platinum and BW2 visuals. More in [battle speed settings](docs/battle_speed.md).

</details>

<details>
<summary>Changing bindings, gameplay options and tools</summary>

**Bindings:** select one, press the new input. Escape cancels. The window stays responsive during capture.

**Gameplay page** has evolution/eggs, encounters/events, progression/prices, moves/tutors, and battle rules.

- It edits the loaded save's rules. Changes apply at once and are kept when you save the game.
- Randomizers are chosen at New Game, as are Nuzlocke mode and the choice between **Single-screen mod** and **Classic Platinum** rules.
- More in [gameplay configuration](docs/gameplay_config.md).

**Cheats & tools:** creation and travel need normal overworld control.

</details>

<details>
<summary>How the menu behaves</summary>

**Layout**

- It is one centered panel. Categories replace the current page, and tools stay inside the panel.
- It remembers your category and scroll positions during the session.
- On small windows or large menu scales, categories collapse into a picker and pages scroll.

**Pausing**

- **Pause while open** is off by default.
- Closing with Tab, Escape, or Resume clears the automatic pause.
- **Developer → Manual pause** is separate and stays active after closing the panel.
- Pause and fast-forward are suspended during multiplayer discovery and connections. Menu input still stays out of gameplay.
- Escape cancels a binding or dialog, or returns from a tool, before it closes settings.

**Menu scale** (General)

- Auto, or 100–200% in 25% steps.
- Auto uses the display scale SDL reports. Use a manual value if yours is reported wrong.
- Fonts, spacing, controls, and dialogs scale together.
- Internal resolution changes game sharpness separately.

</details>

<details>
<summary>Where settings are stored</summary>

- PC settings save automatically to `sim_config.ini` and `sim_config_prj.ini`.
- The `[Interface]` section of `sim_config.ini` stores `MenuScalePercent` (0 = Auto) and `PauseWhileOpen`.
- Files without those values get Auto and no automatic pause.
- Gameplay rules are stored per save, in a run file next to it (`save1.bin.run.ini`). Copy it along with the save.
- Settings the game can't use (wrong section, misspelled, invalid value) are reported as `[config]` lines on the console.
  `main --print-config` lists every effective setting and where it came from; see [configuration](docs/environment_variables.md).

</details>

## If the game crashes or freezes

Send `log.txt` from the game folder (and `log.prev.txt`, the previous run's log, if you've restarted since) with your bug
report. When the game crashes or stops responding for 5 seconds, it writes what it was doing there: where in the code,
which map and position, and your settings. More in [crash reports](docs/crash_reports.md).

## Saves

- **Save in-game before you quit.** Slots are `save1.bin`, `save2.bin`, and `save3.bin` in the game folder.
- **DS saves work as they are:** slots use the same format as a Platinum cartridge. Rename a `.sav` or DeSmuME `.dsv` to `save1.bin`, `save2.bin`, or `save3.bin` to play it here, or copy a slot file to a flashcart or emulator (rename it to `.sav`) to play it there.
- **Saves from older PC builds** used a different format. They're converted automatically on the first start, and the untouched original is kept as `save1.bak` (or `save1.1.bak` if that name is taken). To undo it, rename the `.bak` back to the slot name and use an older build. If the file can't be converted, it's left as it is and the slot shows as unavailable.
- **Back up your saves** before updating builds or deleting a slot.
- Loading a slot always uses your last **manual** save. Autosaves are separate.

<details>
<summary>Autosaves and restoring one</summary>

**What happens**

- A separate autosave is made every 2 minutes of real time.
- It goes in `autosave/`, for example `autosave/save1.bin.2026-10-28_14-30-00-0000.bak`.
- The newest 10 per slot are kept. Older ones are deleted after a successful autosave.
- During dialogue, menus, battles, transitions, communication or special activities, it waits for normal overworld control at a tile boundary.
- Autosaves never replace or create your normal slot files.
- Autosaves use a temporary file and atomic publication, so a failed one leaves existing saves intact.

**Restore one**

1. Close the game.
2. Copy or move the autosave over the slot file.
3. Rename it to `save1.bin`, `save2.bin`, or `save3.bin`.

**Turn it off:** **Tab → Developer → Saving → Autosave**. It applies immediately and is stored as `[Developer] Autosave` in `sim_config_prj.ini` (default: `true`).

</details>

### Pal Park migration

**Migration moves six Pokémon out of your GBA save.** Close any emulator using that save before starting.

1. Put your Ruby, Sapphire, Emerald, FireRed or LeafGreen ROM and matching raw 128 KiB save in `ctrdg/` next to the executable. Use the same base name, for example `Emerald.gba` and `Emerald.sav`.
2. Open **Tab → General → GBA Slot-2**, choose the ROM and restart. Choose **Empty** and restart to remove it. The selection is stored under `[Slot2]` as `Rom` in `sim_config.ini`.
3. Highlight a Platinum slot with the National Dex and press **X** where it shows **X: Migrate**. The GBA game must match Platinum's language. On a single screen, click the box icons or use the D-pad and **A**. **L/R** switch boxes and **B** cancels. Confirm both prompts, then continue that Platinum slot and catch the six at Pal Park.

The original migration restrictions apply, including the 24-hour wait. A save from another system may prompt you to adjust the clock first. The selected cartridge also takes priority over the daily GBA encounter rotation.

Before transferring, the game backs up both files beside the originals with matching numbered suffixes, for example `ctrdg/Emerald.sav.slot2-1.bak` and `save2.bin.slot2-1.bak`. If either backup fails, the transfer stops. The game verifies the staged files and replaces Platinum first, then the GBA save. A crash between replacements can leave the pair out of sync. To recover, close the game and emulator, keep copies of the current files, restore **both** backups with the same number to their original names, and move any leftover `.slot2.tmp` files aside.

## Build from source

- [Building from source](BUILD.MD)
- [Windows executable, built on Linux (MinGW)](docs/build_mingw.md)

## Credits

| Project | Role |
| --- | --- |
| [pret/pokeplatinum](https://github.com/pret/pokeplatinum) | Decompilation, documentation, original source tree |
| [cybervisi0n/pokeplatinum](https://github.com/cybervisi0n/pokeplatinum) | The native PC port this fork is built on |
| [cybervisi0n/libntr](https://github.com/cybervisi0n/libntr) | NitroSDK replacement libraries powering the port |
| [fuddlesworth/pokebw2](https://github.com/fuddlesworth/pokebw2/commits/main/) | BW2 battle engine |
| [nothings/stb](https://github.com/nothings/stb) | `stb_image.h` (public domain), decodes the HD battle arenas' detail textures |
