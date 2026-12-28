# Scout, 2026-12-28: Forsaken on the Tanmatsu

**Verdict: go, with two conditions.** Every mission level fits in memory after cuts that are made and tested on the PC, and the
engine reads the level, model and texture data of Forsaken Remastered (GOG, 1.4.1) through a small converter. The
speed is an estimate from a simulator: about 25 to 40 pictures a second at 400x240 in most places, 13 to 30 in the
heaviest tenth of the places, with a rasteriser that exists and both cores drawing.

The conditions:

1. **Speed must be proven on the badge first**, with one level and no menus (the first playable step below). Stop or
   change the plan if level 1 stays under 20 pictures a second with both cores drawing.
2. **Ten of the 32 missions use enemies that this engine does not have**, and those enemies fire a trigger when they die.
   These missions open and can be flown through, but may be impossible to finish until the enemies are made or replaced.

Nothing ran on a badge. Nobody played the game by hand. "Measured" below means a run on the PC (32 bits), or the badge's
compiler with a simulator of its processor. "Read" means from source or data files. "Guess" is a guess.
MB is 10^6 bytes, a picture is a frame.

## What was built

- The engine (ForsakenX/forsaken, commit 5b24870) as a 32-bit PC program with a null SDL, no Lua, no network, no OpenAL
  and an own software renderer (`host/`). It starts, draws the title, starts a mission with the arrow and Enter keys alone, saves and
  loads (measured).
- `tools/mkdata.py`: the unpacked data of Remastered to a folder that this engine reads. The result is game data and
  stays out of the repository.
- `patches/engine.patch`: small changes to the engine (610 lines of patch), listed under "Faults found".
- The same code with the badge's compiler (GCC 15.2 of ESP-IDF 6.0.2): **0.79 MB of code** (measured, linked, with the
  renderer and the C library). All files compile. Missing in newlib: `u_int8_t` and its family, `GLOB_ABORTED`, `ftime`, `access`,
  `glob`; `chdir` always fails.

## Memory

Need, in MB. The heap is measured with the badge's rounding of blocks; textures are in it, sound is not.

| Item | As it came | Now, with the cuts made | After the cuts still planned |
|---|---|---|---|
| Static tables (.bss, without this test's own buffers) | 368.9 (measured) | 11.2 (measured) | 6 (guess) |
| Initialised data (.data), almost all zeros | 2.8 (measured) | 2.4 (measured) | 0.3 (guess) |
| Heap in play, level 1 `vol2` | 21.0 (measured) | 6.1 (measured) | same |
| Heap in play, largest level `biolab` | 29.3 (measured) | 12.9, at most 14.0 while loading (measured) | same |
| Sound of one level, as on the disc | 0.7 to 4.2 in five levels (measured) | same | 1 to 2 with a limit (guess) |
| Two pictures 400x240, list of triangles | | 0.9 (read, from Descent 3) | same |
| **Sum, level 1** | | **21.8** | **14.5** |
| **Sum, `biolab`, while loading** | | **29.9** | **22.6** |

Have: 28.4 MB of PSRAM free when an app starts, 27.1 MB when the engine is a plugin in PSRAM (measured on the badge by other ports; read in
the skill). With 2 MB kept free, 25 to 26 MB.

- Level 1 fits now. All 32 missions fit after the planned cuts. Heap of the missions: 5.7 to 12.9 MB, median 7.5 (measured).
- The planned cuts: a union or pointers for the two tables of models (5.1 MB now, each index uses one of them), the copies
  of pickups and mines for multiplayer (1.5 MB), menus with lists of their own length instead of a fixed one (2.2 MB of .data).
- Code can stay in flash: 0.8 MB of code is far below the 3.2 MB limit of an app image, so **no plugin is needed**, if .data
  is packed or moved to .bss (it lands in internal RAM and in the image otherwise).
- The heap was 125 MB after 32 levels in a row. The engine never freed its copy of the vertices; fixed, and the heap no longer grows.

## Drawing

Counted at 400x240 in every room of all 63 levels, four directions each (measured, 2216 rooms):

| In one picture | Median | One in ten is above | Most |
|---|---|---|---|
| Triangles given to the renderer | 1026 | 2296 | 9824 |
| Triangles drawn | 350 | 647 | 2686 |
| Vertices transformed | 2752 | 6899 | |
| Solid pixels, in screens (overdraw) | 1.15 | 1.46 | |
| Shining pixels, in screens | 0 | 0.12 | 7.4 |
| Textures | 4 | 7 | 11 |

While firing in level 1: 436 drawn, 731 at one in ten; up to 0.85 screens of shine.

What a renderer needs (read in `render.h`, `render_gl1.c`): texture times vertex colour, repeating textures, a depth buffer, one kind
of blending (addition, no depth written), textures with holes, clip windows for portals. No fog, no lightmaps, no second
texture: light is worked out on the vertices by the processor.

**Which renderer: Descent 3's rasteriser (`d3_raster.cpp`) behind the engine's own `render.h`.** The game goes through about 50
functions there, so an OpenAL-like cut is easy and an OpenGL layer (Quake 3's, Glest's) would only add work between. Descent 3's file knows
nothing of its engine, takes textured triangles with vertex colours and portal windows, draws in bands on two cores, and uses the
vector instructions. It was tried here: `host/d3ras.cpp` compiles it from its own checkout, and the pictures are right. To add: blending by
addition, and textures of 256 x 256 (it takes 128 x 256 at most; the test halved the larger ones, which looks coarser).

## Speed

From the simulator, at the prices that Descent 3 fitted on the badge (1.31 cycles an instruction, 7 a miss of the first cache, 187 a line of
PSRAM). Milliseconds a picture on one core at 400x240, Descent 3's rasteriser, tour of rooms:

| Level | Drawing, median / 1 in 10 | Game, median / 1 in 10 | Both cores drawing: pictures a second, median / 1 in 10 |
|---|---|---|---|
| `vol2` (small) | 31 / 40 | 3 / 3 | 37 / 28 |
| `thermal` | 21 / 29 | 4 / 5 | 47 / 36 |
| `powerdown` (middle) | 25 / 38 | 7 / 8 | 36 / 27 |
| `azt-sp01` | 32 / 45 | 8 / 14 | 30 / 19 |
| `biolab` (large) | 34 / 63 | 10 / 13 | 27 / 15 |
| `fishy` (much water) | 31 / 77 | 11 / 12 | 28 / 14 |

Each row is 321 pictures. The first two columns are from the simulator. The last one is an estimate: the game, then half of the drawing at 1.46 times its price, and
10% lost in sharing.

- **The game part is small once the mathematics is in single precision**: `sqrt`, `sin` and the like were calls for
  `double`, which is software on this processor. `sqrtf` and `sinf` cut `fishy` from 51 to 11 ms and `biolab` from 17 to 10.
- **Most walls are drawn as textures with holes**, because a texture with a black dot counts as one (120 of 357). That loses the early
  depth test. Drawn solid, `vol2` goes from 31 to 26 ms, `biolab` from 34 to 27 (the bound; the converter can mark the real ones).
- Drawing costs 1.46 times as long when the other core uses the same PSRAM (measured in Descent 3). So the game on one core and the drawing on the other
  gains nothing here; **both cores must draw**, and the game runs between pictures.
- My own simple renderer, with no tuning, gave 33 ms of drawing in the median of 20 missions. So the estimate does not hang on one file.
- Not in the figures: the panel's scaling, sound (a few ms together, a guess), and more enemies in one place than a tour meets.
  800x480 has four times the pixels: about 8 to 10 pictures a second, a guess from the share of drawing. Not worth it.
- The prices were fitted on another game. An error of 20% either way is normal; with 300 cycles a line instead of 187 the last column falls by 6 to 18%.

## Data: Forsaken Remastered from GOG

The page is <https://www.gog.com/en/game/forsaken> (read on 2026-12-28: on sale, Windows, Linux and Mac).

- **The levels are the 1998 formats.** All 63 `.bsp`, `.mxv` and `.nme` files are read to their end; so are the models that a level asks for (measured; the readers stop up to 2 bytes beside the end of some, without a fault).
  62 of 63 levels open; `unknownn64level1` has no start place and is not in the game's own list.
- Files of version 1 (26 `.mx`, 26 `.mxa`) are left over: no level asks for them (measured).
- In another form in Remastered, and made by the converter: lists of sprites (`.off`), level lists, textures of the menus' letters and some
  sprites, `.bmp` and `.png` to one small format. Not there at all: `Enemies.txt` (the engine has the values built in), the letters of the
  old menus, a few sprites (blood, splashes, flags).
- **Levels from the N64 game**: enemy types 100 to 108 and pickups 100 to 105 have no code in this engine. 19 of 32 missions use none of these enemies.
  Three more only miss some enemies (`defend2`, `powerdown`, `nuken64`). Ten miss an enemy that fires a trigger: `starship`,
  `munitions`, `biolab`, `ramqan`, `temple`, `shipn64`, `aztec64`, `blackhole`, `genstation`, `tuben64` (measured). A cheap first
  repair: put an existing enemy in its place, so that the trigger still fires.
- The 1998 CD: the engine was made for it, and its level files are scrambled in a known way (`mload.c:1356`). Not tried, no CD here.
- Music: 18 Ogg files in Remastered; the engine has no music code (issue #296, #299).

## Is single player whole?

- Yes as far as a script can tell. The campaign was walked from mission 1 to 32 and back to the title, with address checks, by ending each level by
  force after 20 pictures. Save and load work (measured). Death and the return after it were not looked at.
- Open: nobody finished a level by its own goal, and no boss was fought. Read in the source: bosses, goals, crystals, the secret level and the end are there.
- The return to the title after the last mission crashed (issue #259 looks like the same); repaired in the patch. The engine's end sequence plays a demo file, and Remastered has films instead.
- Bots exist only for multiplayer, in Lua, in a build of their own. Not needed.

## Parts to replace

| Part | Use in the engine | On the badge |
|---|---|---|
| SDL 1.2 | window, input, time | the shim of the Descent ports, `tpk_*` parts of the port kit |
| Lua | 175 reads and writes of settings, the list of games | a plain settings file (`host/parts.c` shows how little is needed) |
| ENet | multiplayer only | left out |
| OpenAL | about 18 functions in `sound.h`; volume, pan, pitch, loops, no 3D | a mixer as in Descent 3; at most 32 voices seen, 7 to 13 usual |
| libpng, zlib | textures | the converter on the PC |
| OpenGL | `render_gl*.c` | Descent 3's rasteriser |

Sounds are 22,050 Hz, mono, 8 or 16 bits (measured, 1186 of 1190). They are read on first use.

## Controls

The engine has the moves of Descent, so Descent 3's layout on the badge fits (its README): arrows or right stick turn, W and S or left stick forward and back, A and D
slide, Q and E or the shoulders bank, space bar or triggers fire, comma and period change weapons. In addition: mine, turbo, rear view and headlight. All are settings in `config.c`.
Menus work with arrows, Enter and Escape alone (measured for the start of a mission).

## Order of work

1. **First playable step**: level 1 (`vol2`) starts by itself, Descent 3's rasteriser on both cores at 400x240, keyboard, no sound, no menus, pictures a second in the log.
   All parts exist; to make: the app around them, the split over two cores, blending by addition, .data out of internal RAM, single precision.
2. USB pad and mouse with Descent 3's layout; the title and the menus.
3. Sound: mixer, a limit on what is held in memory. Then music from the Ogg files (new code).
4. The rest of the memory cuts, then all missions.
5. The enemies and pickups of the N64 levels: first stand-ins, then their own behaviour.
6. Save files without pointers (issue #333), a play test by a person, the README with the way to GOG and the converter.

The converter needs Python on a PC today. For a release it should run in the browser or on the badge.

## Faults found

Repaired in `patches/engine.patch`: vertex copies never freed (3.4 MB a level, issue #123); enemies and pickups of unknown types read past their
tables; more than 16 links at a node; texture animation outside its points (`biolab`, `temple`); water without a surface wrote into a block of size zero;
null nodes in `stableizers`; the end of the campaign drew from freed models. Address checks then found nothing
in a tour of every room of 62 levels before the last memory cuts, and after them in a tour of the 32 missions, the campaign walk, a fight in three levels and a flight without protection of 4000 pictures.

Still there: `render_gl_shared.c` frees the address of a pointer in the OpenGL 1 build (`free(&...)`), which debug builds only report. That is
the likely reason for the Makefile's remark that a build without debug "would probably crash anyway"; our renderer does not have it.
`file.c` and `util.c` put every path in lower case into one static buffer. Structures are read as they are from files and hold no `long` or pointer except
in save files: a save of one build crashes another (issue #333). The vertex list is shared, 8192 now and 32,767 before, with no check;
the most seen is 869 for moving things. Unaligned reads happen while loading (1.1 million in level 1); the processor does them in hardware.

## Licence

- Facts: the original is by Probe Entertainment for Acclaim (1998). The project says that it got the source on 22 August 2007 and that it is "considered Abandonware". No
  release under a free licence by its owners was found. The original code is commit 9fa7de8 of the project.
- The community's parts (the ForsakenX project; Daniel Aquino and Pim Goossens are named in the headers) are under the GPL, version 2 or later in the files that say so; some Lua files
  are BSD-3. The project's `LICENSE` says that only its own parts are surely GPL.
- Descent 3's rasteriser is GPL-3.0-or-later by the badge owner. GPL-2-only files would clash with it; the owner can give it another licence.
- Game data stays out of the app and of this repository. The README will send people to GOG.

## Open questions for the owner

1. Missions with N64 enemies: is a first version with 22 missions right, or all 32 with stand-in enemies?
2. Do you want 400x240 smooth (the plan), or a sharper picture at about 10 a second as a choice in the menu?
3. May the rasteriser of Descent 3 go to the port kit under MIT, so that this game and later ones share one file?
