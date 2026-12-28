# Scout, 2026-12-28: Forsaken on the Tanmatsu

*Updated the same day after the first run on a badge: both test missions ran, 48 and 20 pictures a second in the middle (see "On the
badge"). The tables of the scout stay as they were made; what the badge said against them stands beside them.*

**Verdict: go, with two conditions.** Every mission level fits in memory after cuts that are made and tested on the PC, and the
engine reads the level, model and texture data of Forsaken Remastered (GOG, 1.4.1) through a small converter. The
speed is an estimate from a simulator: about 25 to 45 pictures a second at 400x240 in most places, 14 to 35 in the
heaviest tenth of the places, with a rasteriser that exists and both cores drawing.

The conditions:

1. **Speed must be proven on the badge first**, with one level and no menus (the first playable step below). Stop or
   change the plan if level 1 stays under 20 pictures a second with both cores drawing.
2. **Ten of the 32 missions use enemies that this engine does not have**, and those enemies fire a trigger when they die.
   These missions open and can be flown through, but may be impossible to finish until the enemies are made or replaced.

Condition 1 is met: level 1 stays at 38 a second at its start and 48 in its rooms. "Measured" below means a run on the PC (32 bits), or the badge's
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

| Item | As it came | Now |
|---|---|---|
| Static tables, with start values or without, in PSRAM | 371.7 (measured) | 5.0 (measured, the badge build's `.ext_ram.bss`) |
| Heap in play, level 1 `vol2` | 21.0 (measured) | 7.7 (measured) |
| Heap in play, largest level `biolab` | 29.3 (measured) | 15.1 (measured) |
| More while a level loads | | 1.1 (measured) |
| Two lists of triangles, 9500 each | | 2.7 (measured) |
| Pictures (three) and the game's stack | | 0.8 (read) |
| Sounds in memory | | 0.7 in `vol2`, 1.1 in `biolab`, 1.6 at most in all 32 missions (measured on the PC; the limit is 1.5 and what is heard) |
| Code that runs from PSRAM | | 0.6 (measured, linked) |
| Boxes around pieces of the models and rooms | | 0.1 (measured, `biolab`) |
| **Sum, level 1, while loading** | | **18.7** |
| **Sum, `biolab`, while loading** | | **26.5** |

The heap holds the textures: 2.8 to 3.7 MB a level, at 16 bits, up to 256 x 256, with smaller copies. Measured on the PC (32 bits) with the
badge's own files, in one walk through all 32 missions; the badge's heap may round blocks in another way.

Have: 28.4 MB of PSRAM free when an app starts (measured on the badge by other ports; read in the skill). By that sum 1.9 MB stay free in the
worst mission. The badge says better: the lists became shorter, and the first build had 7.67 MB left at the lowest point in `biolab`, 15.0 in `vol2` (measured there, without
sound). Less sound, code and boxes, about 5.9 MB should stay free in `biolab` (worked out, not measured).

- The cuts are made: one table in place of two for models, the copies of pickups and mines for multiplayer, menus with lists of their own
  length. All 32 missions ran after them with address checks, without an error.
- Code stays in flash: the app image is 1.84 MB of the 3.2 MB that an app may have (measured), so no plugin is needed. The start values of
  the engine's tables are in flash and are copied to PSRAM at the start.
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
vector instructions. It was tried here: `host/d3ras.cpp` compiles it from its own checkout, and the pictures are right. Since then it is
`tpk_raster` in the port kit, under MIT, with blending by addition and textures of 256 x 256. Its pictures are the same as before, byte for
byte, and its price in the simulator is 0.4% higher.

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
- Not in the figures: the panel's scaling, sound (see "Sound"), and more enemies in one place than a tour meets.
  800x480 has four times the pixels: about 8 to 10 pictures a second, a guess from the share of drawing. Not worth it.
- A list needs room for more triangles than Descent 3's 2600: a view through a whole mission gives up to 9200 (measured, `fishy`); start places give 170 to 1640. That view was from outside the walls; from inside the rooms it is 3190 at most, and the list now holds 4500.
- **The finished port, priced again** (`tools/rvport.sh`, `tools/rvframe.py`): the badge's own port files and `tpk_raster`, textures of 256x256, the tour of rooms that `run.c`
  makes. Milliseconds a picture, median / slowest tenth. The estimate now follows the port: one core makes the next picture while the other draws, then both draw.
  In brackets the formula of the table above, which is stricter.

  | Level | Pictures | Game | Triangles | Bands | Pictures a second |
  |---|---|---|---|---|---|
  | `vol2` | 317 | 2.7 / 3.3 | 2.5 / 4.3 | 25.1 / 31.9 | 46 / 35 (40 / 31) |
  | `biolab` | 589 | 12.0 / 14.1 | 15.5 / 23.1 | 30.3 / 43.4 | 26 / 19 (19 / 14) |

  Textures cut to 128x128 give 46 / 36 and 26 / 20: **the larger textures cost about 1%** of the time, and 2.1 MB (`vol2`) and 2.5 MB (`biolab`) of PSRAM. What makes `biolab` slow
  is its triangles: transforming and sorting them takes as long as the game.
- The tour leaves out rooms whose middle is not inside their walls (11 of 48 in `vol2`). A bike put there is outside the level: the engine then draws every room and
  sends the bike back to the start. The first run of the new measurement had that fault (up to 6479 triangles, 4 pictures a second in the slowest tenth of `biolab`). The table above
  comes from an older tour with all rooms, so the two do not compare exactly.
- The prices were fitted on another game. An error of 20% either way is normal; with 300 cycles a line instead of 187 the last column falls by 6 to 18%.

## On the badge

The first build, without sound, 2026-12-28 (measured there; pictures a second, middle / slowest tenth):

| Level | Start place | Rooms | The simulator had said for the rooms |
|---|---|---|---|
| `vol2` | 38 / 32 | 48 / 36 | 46 / 35 |
| `biolab` | 15 / 15 | 20 / 16 | 26 / 19 |

No lost triangle, no late refresh of the panel in 12,716, vector rows as in C.

**Why `biolab` is slower than the simulator said.** 104 seconds of the log beside the same rooms in the simulator give the prices with both cores at work: 379 cycles for a line of
data from PSRAM and **1872 for a line of code from flash** (fitted, 1.8 ms error), where the simulator took 187 for both. A picture needs about 1000 lines of code in `vol2` and 1500
in `biolab`: 5 and 8 ms of waiting. The rest is work that nobody sees, below.

**Why a triangle cost 19 us there against 9 in `vol2`.** The engine sends whole rooms through every door. In `biolab` 18,000 corners a picture were moved, lit and
projected for 1100 triangles on the screen; in `vol2` 2000 for 500 (measured on the PC). Not the textures, and not triangles that are cut late.

What was done, each step compared by the sum of all 13,154 pictures of a walk through the 32 missions, with no difference:

| Simulator, `biolab`, middle of the rooms | Before | After |
|---|---|---|
| Triangles: boxes around pieces of 16, a corner is projected when a triangle needs it | 15.5 ms | 7.9 ms |
| Game: a model outside the view gets no light, colours are put back only where a light was | 12.2 ms | 8.7 ms |
| Code of a flight in PSRAM (0.6 MB) | | not in the simulator; about 6 ms by the fitted price |

The second build (c742672), with sound, on the badge the same day (measured there, the same tour):

| Level | Start place | Rooms | Longest picture | From the start to the mission |
|---|---|---|---|---|
| `vol2` | 42 / 37 | **56 / 41** | 56 ms | 1.4 s |
| `biolab` | 24 / 22 | **29 / 23** | 72 ms | 5.1 s |

The estimate from the fitted prices was 54 / 41 and 26 / 19 without sound. No late refresh in 9126, no picture lost, lowest free PSRAM 6.99 MB. Drawing the pixels is the largest part of `biolab`.

**Loading** took 18 s (`vol2`) and 36 s (`biolab`). Both together opened 940 files, 528 of them again (one of them 30 times), and read 13.5 MB in small pieces (measured on the PC); the processor needs
under a second for the start. That was the first build. Now the whole folder `data` can be one file, `data.fpk` (`tools/mkpack.py`): one open, reads of whole files into aligned memory, small files stay
in memory for a while: 1.4 and 5.1 s on the badge.

## Sound

Effects are made (`port/f_sound.c`): volume, pan and pitch, the 16 loudest are heard, others go on silently. Files are read by another task, so a new sound starts some
milliseconds late and the game does not wait.

- Time, in the simulator with its cache misses: 1.4% of one core in `vol2` (2.7% in one block of ten), 3.6% in `biolab` (9.8%). At most 28 sounds at once, 16 heard.
- Memory: the table above. The limit throws out what was not heard for the longest time (55 files in a walk through all missions).
- The limiter worked in 929 blocks of the badge's tour. That is right: up to 43 sounds at once in `biolab` (on the PC, the same tour: 951 blocks, 10% quieter on average, 65% once), and without it
  they would crack. It lets go in 0.4 s. The owner of the badge heard nothing wrong.
- Music: 16 of the 18 tracks belong to a level. `tools/mkmusic.py` makes them 22,050 Hz, stereo, 7 to 9 kB a second; stb_vorbis (public domain) decodes them in a task of its own. It needs **5.4% of one core** with
  the badge's fitted prices (4.5% with the simulator's; an earlier test that decoded one file alone gave 2.5%) and 0.33 MB while it plays. Both cores are busy for the whole of each picture, so it costs 3 to 5% of the pictures: about 56 to
  53-55 in `vol2` and 29 to 27-28 in `biolab` (estimate). Off by default.

## Data: Forsaken Remastered from GOG

The page is <https://www.gog.com/en/game/forsaken> (read on 2026-12-28: on sale, Windows, Linux and Mac).

- **The levels are the 1998 formats.** All 63 `.bsp`, `.mxv` and `.nme` files are read to their end; so are the models that a level asks for (measured; the readers stop up to 2 bytes beside the end of some, without a fault).
  62 of 63 levels open; `unknownn64level1` has no start place and is not in the game's own list.
- Files of version 1 (26 `.mx`, 26 `.mxa`) are left over: no level asks for them (measured).
- In another form in Remastered, and made by the converter: lists of sprites (`.off`), level lists, textures of the menus' letters and some
  sprites, `.bmp` and `.png` to one small format. Not there at all: `Enemies.txt` (the engine has the values built in), the letters of the
  old menus, a few sprites (blood, splashes, flags).
- **Levels from the N64 game**: enemy types 100 to 108 and pickups 100 to 105 have no code in this engine. 19 of 32 missions use none of these enemies. By their triggers nine missions could not be ended:
  `powerdown`, `ramqan`, `temple`, `nuken64`, `shipn64`, `aztec64`, `blackhole`, `genstation`, `tuben64` (computed). Seven of them are repaired, `ramqan` and `blackhole` are not (NOTES.md). An earlier list of ten here was made from
  the missing enemies alone; it wrongly held `starship`, `munitions` and `biolab` and lacked `powerdown` and `nuken64`.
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

1. **First playable step**: level 1 (`vol2`) starts by itself at 400x240, both cores draw, pictures a second in the log. Ran on the badge on 2026-12-28.
2. USB pad and mouse with Descent 3's layout; the title and the menus. The pad works on the badge; the keys were tried on the PC with scripts.
3. Sound: effects run on the badge. Music is made, off by default, not heard on the badge yet.
4. Play tests of all missions.
5. The nine missions without an end: seven are repaired (NOTES.md). `ramqan` and `blackhole` want stand-ins; after that the N64 enemies' own behaviour.
6. Save files without pointers (issue #333), a play test by a person, the README with the way to GOG and the converter.

The converter needs Python on a PC today. For a release it should run in the browser or on the badge.

## Faults found

Repaired in `patches/engine.patch`: vertex copies never freed (3.4 MB a level, issue #123); enemies and pickups of unknown types read past their
tables; more than 16 links at a node; texture animation outside its points (`biolab`, `temple`); water without a surface wrote into a block of size zero;
null nodes in `stableizers`; a write behind the table of ships before the first game (`primary.c`, ship 255);
the reader of a pilot's file wrote one byte behind its words; the end of the campaign drew from freed models. Address checks then found nothing
in a tour of every room of 62 levels before the last memory cuts, and after them in a tour of the 32 missions, the campaign walk, a fight in three levels and a flight without protection of 4000 pictures.

Still there: `render_gl_shared.c` frees the address of a pointer in the OpenGL 1 build (`free(&...)`), which debug builds only report. That is
the likely reason for the Makefile's remark that a build without debug "would probably crash anyway"; our renderer does not have it.
`file.c` and `util.c` put every path in lower case into one static buffer. Structures are read as they are from files and hold no `long` or pointer except
in save files: a save of one build crashes another (issue #333). The vertex list is shared, 8192 now and 32,767 before, with no check;
the most seen is 869 for moving things. Unaligned reads happen while loading (1.1 million in level 1); the processor does them in hardware.

## Licence

- Facts: the original is by Probe Entertainment for Acclaim (1998). The project says that it got the source on 22 August 2007 and that it is "considered Abandonware". No
  release under a free licence by its owners was found. The original code is commit 9fa7de8 of the project.
- **GPL-2-only: all 78 engine files that the app compiles** (`host/sources.txt`). None has a licence of its own; the project's `LICENSE` is the text of version 2,
  and no "or later" is said for them. Files that say "version 2 or later" are only `net_tracker.*` and `net_enet.c`, which are not compiled
  (`net.h` is included and says the same).
- GPL-3 may not be linked with that, and nothing under GPL-3 is linked now. Five files came from the badge owner's GPL-3 ports and are under MIT here, by the owner's standing rule for their own files:
  `port/app/f_app.c`, `f_input.c`, `f_refresh.c`, `main/main.c` and `tools/data_image_cc.py` (which only runs at build time). The history of each, and of the files
  that it names as its source, has one author. The copies in the other ports keep their licence. `tools/raster/` stays GPL-3: it is a test on the PC and is not in the app.
- The other linked parts, by their own licence files: badge-bsp, hid-host, the port kit and Nicolai Electronics' drivers are MIT, the BMI270 driver holds Bosch's BSD-3-Clause code, and Espressif's components and most of ESP-IDF are
  Apache-2.0. In ESP-IDF 6.0.2 the GPL is only one of two choices (mbedTLS: Apache-2.0 or GPL-2.0-or-later; the code from hostap: GPL-2 or BSD); the port kit and the managed components do not name it. Apache-2.0 with GPL-2-only is the known sore point: README.md says so, as the OpenTTD port does.
- Game data stays out of the app and of this repository. The README will send people to GOG.

## Decided

1. All 32 missions stay in; seven of the nine without a reachable end are repaired, `ramqan` and `blackhole` are not (NOTES.md). Stand-in enemies are a later step.
2. 400x240. No sharper mode now.
3. The rasteriser is in the port kit under MIT; Forsaken is its first user.
