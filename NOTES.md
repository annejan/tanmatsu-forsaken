# Notes: Forsaken on the Tanmatsu

State on 2026-12-30: 0.1.1 is released and in the store. 0.1.2 is prepared (next section): port kit 0.3.0. It ran on the badge by script (end of the next section), and nobody has played it by hand. 0.1.1 by script on the badge (test build of 118628b, 2026-12-29): the three missions start in 2.6, 4.5 and 4.6 s, load a save in 3.1, 2.2 and 2.5 s (10.5, 8.5 and 13.0 before), 0 of 5,883 refreshes late, 0 gaps in the music, and the old and new tables are the same there too: the old one takes 6.3 s in stableizers and 10.6 s in ramqan, the new one 0.05 s.

## 0.1.2: a start and a game that hang leave a report

- **The start.** `main/main.c` names its steps for `tpk_start.h`: settings, badge, card (each try), report, screen, input, files, engine, panel, sound, title. Each has 20 s, "title" 60 s, a message for the player 60 s. On the badge (0.1.1) the first picture
  came 5 s after the reset, of which 1 s is after "sound". The first picture ends the limits (`f_start_over()`), and so does the way out to the launcher.
- **The game.** The stall detector needs `CONFIG_FREERTOS_USE_TRACE_FACILITY`, which the release settings of 0.1.0 and 0.1.1 had off: it did nothing there. It is on now. `f_host_progress()` feeds it at each picture and at each piece of a file that is
  read or written; 60 s without either is a stall.
- **What could stand still without a hang.** Each round of the engine's main loop shows a picture, also in every menu, in the question for a new key, in the lists and between two missions (`RenderLoop()`, `render_flip()`); the engine waits for a player
  nowhere else, and there are no films in the port. A load shows no picture but reads files. The step that did neither, for up to 11 s, was the enemies' table, gone since 0.1.1. The longest time without a picture or a file is in `run-result.txt` now.
- **The report** is `/sd/forsaken/crash.txt`, in every build, with the version and the ELF. Only the ELF of the same build can read its addresses: the CI keeps it (`symbols-tanmatsu`). The engine's code in PSRAM is named to the kit without its constants (`_f_code_text_end`).
- **The kit's repair of picolibc** (`CONFIG_TPK_PICOLIBC_FIX`) in place of the port's own copy, which is the same code.
- **The panel has two buffers** (`num_fbs = 2`). With one, tpk_display of 0.1.1 drew into a third block of the same size and copied it; the kit now draws into the one that shows, where a picture can have a seam. Two buffers take the memory that 0.1.1 took.
- `CONFIG_TPK_START_ENTRY` is off: this port had no entry point of its own, so nothing had to be replaced.
- **Tested on the PC, 2026-12-30** (32 bits): all 32 missions with save, load and rooms under address checks, only the six known reports, at most 46 ms without a picture or a file; 32 saves of 0.1.0, one of each mission, load through the menu; 14 cases with a folder or a part
  of the data missing, none crashes; 12 runs of 300 random steps in the menus, by keys and by pad, of the title and in flight, no crash.
- **An old fault that those steps found, not repaired:** the line "MENU COLOUR" can be set to "disabled", which is -1, and the menus' text then takes its colour from three bytes in front of the table (`Print4x5Text()`). It only reads, and the colour is some other one.
- `run.txt` has two new words: `menu 75` (seconds in the first menu) and, in the build for tests, `hang` (the game stands still after the last mission: a report must follow after 60 s).
- **On the badge by script, 2026-12-30** (commit 2da1180), 75 s in the menu, then ramqan with save, load and all rooms. All passed, no `crash.txt` from runs 1 and 3:

  | | Test build | Release build |
  |---|---|---|
  | Start of the mission, save, load | 2177, 709, 2551 ms | 2201, 721, 2511 ms |
  | Pictures a second: start place, rooms, slowest tenth of the rooms | 32.5, 51.9, 38.1 | 32.5, 50.6, 38.1 |
  | Late refreshes, gaps in the music | 0 of 6668, 0 | 0 of 5949, 0 |
  | Longest without a picture or a file: up to the end of the menu, in the mission | 2565, 10703 ms | 2374, 214 ms |
  | Least PSRAM free | 10973 kB | 10998 kB |

  The 10.7 s are the old enemies' table, which only the test build still computes, to compare.
- **The report works in this app** (run 2, test build with `hang`): after 60 s the badge restarted by itself into the launcher, and `crash.txt` says "The previous run stalled for 60 s", with `f-game` in the list of tasks. A crash and a start that hangs were not tried with this app.
- **The 2.4 to 2.6 s before the end of the menu are the start, not a stop in the menu.** The first gap counts from the reset, because `progress_ms` begins at 0, and ends at the first piece of `data.fpk` that is read: settings, badge, card and log. In the menu itself the log of the test build has 57.3 to
  60.3 pictures a second in each of its 74 lines, one a second. Read from the code and the log, not timed apart: the log of 0.1.1 has `data.fpk` open at 3.15 s on the log's clock, which starts earlier than the timer. The player sees the launcher's screen and then "Forsaken is starting..." in that time.


## All missions on the badge

By script, with nobody at the keys: 30 missions with build 4ba67e5 on 2026-12-29, in two runs of 7 and 23 (`run.txt`: `save 3`, `still 6`, `rooms 8`), Volcano and Tloloc Catacombs with 9032019 the day before, without a save. No
crash, 0 late of 34,932 and 10,884 refreshes, no gap in the music, lowest free PSRAM 6.66 MB. Pictures a second, the middle one / the slowest tenth; seconds for a save and for loading it.

| Mission | Start place | All rooms | Save | Load |
|---|---|---|---|---|
| Volcano (`vol2`), release build 68bcdc5 | 46 / 45 | 53 / 41 | 0.6 | 1.8 |
| Abandoned Subway (`asubchb`) | 48 / 47 | 49 / 40 | 0.6 | 1.9 |
| Nuclear power station (`nps-sp01`) | 38 / 37 | 44 / 35 | 0.9 | 2.6 |
| Thermal power station (`thermal`) | 48 / 45 | 52 / 39 | 0.9 | 2.7 |
| Federal bank vault (`fedbankv`) | 34 / 34 | 35 / 29 | 1.3 | 4.5 |
| Abandoned Mines (`defend2`) | 34 / 33 | 37 / 29 | 0.7 | 2.9 |
| Prison ship (`pship`) | 32 / 30 | 47 / 35 | 1.1 | 3.6 |
| Tolchok Foundry (`stableizers`) | 42 / 41 | 46 / 37 | 0.6 | 8.5 |
| Old Power Station (`powerdown`) | 30 / 29 | 37 / 32 | 0.8 | 10.5 |
| Asteroid base (`spc-sp01`) | 34 / 33 | 37 / 30 | 0.7 | 2.8 |
| Star Ship (`starship`) | 43 / 40 | 48 / 35 | 0.4 | 1.8 |
| Bio-Sphere (`bio-sphere`) | 41 / 40 | 45 / 36 | 0.8 | 2.7 |
| Subterranean complex (`nukerf`) | 52 / 51 | 58 / 40 | 0.9 | 2.9 |
| Battle Base (`battlebase`) | 60 / 58 | 46 / 34 | 0.5 | 2.1 |
| Capsized ship (`capship`) | 42 / 41 | 53 / 40 | 0.8 | 2.4 |
| Orbital space station (`space`) | 41 / 40 | 44 / 36 | 1.0 | 3.4 |
| Shuttle bay (`high`) | 40 / 40 | 40 / 32 | 0.7 | 2.6 |
| Military base (`military`) | 44 / 43 | 41 / 34 | 1.1 | 4.3 |
| Munitions Facility (`munitions`) | 40 / 40 | 58 / 46 | 0.4 | 2.8 |
| Bio-Lab (`biolab`) | 23 / 22 | 26 / 21 | 0.7 | 3.3 |
| Ramqan's Lair (`ramqan`) | 31 / 30 | 48 / 37 | 0.6 | 13.0 |
| Tloloc Catacombs (`temple`), release build 68bcdc5 | 29 / 28 | 40 / 33 | 0.8 | 5.7 |
| Tloloc Temple (`azt-sp01`) | 33 / 32 | 30 / 23 | 1.0 | 4.8 |
| Ancient temple (`azchb`) | 58 / 56 | 58 / 42 | 0.7 | 2.9 |
| Nuke 64 (`nuken64`) | 55 / 53 | 56 / 47 | 0.4 | 2.7 |
| Ship 64 (`shipn64`) | 40 / 39 | 58 / 45 | 0.4 | 1.8 |
| Aztec 64 (`aztec64`) | 45 / 43 | 60 / 46 | 0.4 | 1.6 |
| Blackhole (`blackhole`) | 70 / 68 | 62 / 38 | 0.4 | 1.9 |
| Power Core Station (`genstation`) | 39 / 37 | 55 / 45 | 0.5 | 3.6 |
| Tube 64 (`tuben64`) | 34 / 32 | 35 / 21 | 0.4 | 2.1 |
| Fishy (`fishy`) | 32 / 32 | 29 / 22 | 1.0 | 4.1 |
| The Pit (`final`) | 49 / 48 | 60 / 35 | 0.3 | 1.9 |

**Why three missions loaded slowly in 0.1.0** (`powerdown`, `stableizers`, `ramqan`). It was not the card: the log had one step of 6.6 s in `stableizers` and 11.0 s in `ramqan` without a picture, after the files, and the start of the mission had the
same step as the load of a save. `SetNetworkDistance()` in `node.c` makes a table of the shortest ways between all places where enemies go. It walked every way again and again (`NodeRecurse()`), which grows steeply where the ways have many loops.

**Repaired in 0.1.1**: Dijkstra's way from each place, with the same function for the length of a link. The old one stays in the source for the comparison only (`FORSAKEN_NODE_CHECK`: `NODECHECK=1 host/port/build.sh`, and `make build TEST=1` on the badge).
Measured on the PC on 2026-12-29, 32 bits, one core, all 32 missions: 0 of 1,917,059 distances differ, bit for bit. Milliseconds for the table, one run:

| Mission | Places | Links | 0.1.0 | 0.1.1 |
|---|---|---|---|---|
| `ramqan` | 246 | 936 | 218.8 | 1.4 |
| `powerdown` | 244 | 724 | 152.2 | 0.9 |
| `stableizers` | 225 | 1041 | 137.9 | 1.8 |
| `temple` | 278 | 704 | 70.1 | 1.0 |
| `genstation` | 153 | 452 | 30.9 | 0.5 |
| `nuken64` | 122 | 420 | 28.3 | 0.7 |
| `munitions` | 144 | 439 | 27.5 | 0.4 |
| `fishy` | 373 | 880 | 15.9 | 1.4 |
| `fedbankv` | 352 | 866 | 13.6 | 2.2 |
| `azt-sp01` | 412 | 902 | 12.5 | 2.5 |

The other 22 took at most 12 ms before and at most 2.5 now. Two runs differ by up to a fifth in the old way's time. The time on the badge is in the log, "the ways between ... nodes".

The two versions also play the same: 32 missions, 20 seconds of flight with nobody at the keys, then a save, with 0.1.0 and with 0.1.1 on the PC (addresses not random). All pairs have the same size, and the only bytes that differ are
addresses of objects and bytes that also differ between two runs of 0.1.0 (values that were never set). The format of a save did not change: 0.1.1 loaded the 32 saves of 0.1.0 through the menu.

The program for the PC stopped with a wrong address when `configs` or another folder was not there: the engine's clean-up released models that were never loaded. Repaired in 0.1.2 (`ReleaseModels()`, `ReleaseTitleModels()`), for a missing `data` and a `data` without its
models, offsets or `bgobjects` as well: a message and exit code 1. On the badge the app makes the folders and looks for five files first, so a player met it only with an incomplete folder `data`.

## The build for the badge

- `make build TEST=1` is for scripts: `run.txt`, the logs, saves and settings are in `/sd/forsaken/test`, and nothing else on the card is written. The data and the music are the player's; it needs `data.fpk`.
- `tools/get_engine.sh`, `git submodule update --init`, `make build` (ESP-IDF 6.0.2, two compiler jobs).
- The port kit is at commit 01adb95, which is on GitHub.
- `python3 tools/mkcard.py <the game's folder, or GOG's installer for Linux>` makes the folder for the card with the three tools below. From an empty folder it gives the data that the tests used, less two
  files that the engine and an older converter had left there (compared; all 32 missions run with it on the PC). With backslashes in the names, as on Windows, the file is the same.
- `make build RELEASE=1`: `sdkconfigs/release`, no log and no console. `run.txt` works there too, and `run-result.txt` then is the only record of a run.
- The game's folder on the card is `/forsaken`, with `data.fpk`: `python3 tools/mkpack.py <folder of tools/mkdata.py> data.fpk [levels...]`, 144 MB for all missions. With that file the
  folder `data` is not read at all. Without it, `data` from `tools/mkdata.py` works as before, only slowly. The app makes `configs`, `pilots`, `savegame`, `scripts` and `logs`.
- Without the game's files the app says what is missing, where it goes and where the game is on sale (`port/app/f_app.c`, files_there()).
- `run.txt` in that folder starts missions by itself (`port/run.c`). The log is `forsaken-log.txt`: every second the pictures a second with the time of
  the game, the triangles, the bands on each core, the wait and the panel; every 10 s the free memory and the panel's late refreshes.
- Music: `python3 tools/mkmusic.py <folder with the .ogg files> <mapInfo.txt> music` makes 16 tracks at 22,050 Hz and `levels.txt`, 27.5 MB. The folder goes beside `data.fpk`. It is off until "music" in the
  sound options is above 0 (Enter, left and right, Enter), and needs no memory then. Without the folder the line says "no files".
- Sound starts at the launcher's volume, one for the speaker and one for headphones; the volume keys change it by 5 for this run only. On the speaker both sides are mixed to one.
- The code of a flight and the rasteriser run from PSRAM (`main/psram_code`). A function there must not run before the app's first constructor; menus, files and `port/app` stay in flash.
- The game's task must not read or write the flash chip (NVS, `esp_partition_*`, `esp_flash_*`): its stack is in PSRAM. `tools/check-flash-calls.py` follows the calls from `game_main`
  after every link and stops the build at such a way. It does not see calls through tables of pointers.
- The free memory is never asked by a walk through the heap: that made blue flashes in Descent 3.

## The badge's files on the PC

`KIT=port-kit ENGINE=work/engine OUT=<folder> host/port/build.sh` builds `components/forsaken/port` with `host/port/host.c` for the app. `PORT_SCRIPT` plays keys, a pad and a
mouse, also taps shorter than a picture, and writes pictures. Tried in this way on 2026-12-28, with the pad alone and with keys alone:

- from the title to flight, the menu in flight and back; also with a pilot's file from the run before;
- a changed setting in the menus, and the same pilot's file after a second start;
- save, end, start, load;
- save, load and save again in all 32 missions, half of them by keys and half by a pad, with address checks;
- 290 random walks of 200 to 400 steps through the menus, by arrows, Enter and Escape alone or by the pad alone: 38 menus, the same lines reached by keys and by pad (the last ten of "Visuals" with the pad in a run of their own), no crash, and Escape or B always led
  out to the title or to the flight. `menus` in `run.txt` writes each menu and line in the log;
- all rooms of the 32 missions with address checks: no address error; three places take the address of element -1 of a table and do not use it.

`PORT_SUMS=<file>` writes a sum of each picture: a run is the same twice, so a change that must not be seen can be proven on all missions (`run.txt` with `level all`). `PORT_WAV=<file>`
keeps the sound. `OUT=<folder> tests/run.sh` tests the mixer and `data.fpk` without the game.

## What a line of code costs

Fitted on the log of the first run (`SCOUT.md`, "On the badge"): with both cores at work, 1872 cycles for a line of 128 bytes of code from flash and 379 for a line of data from PSRAM.

## Missions without a reachable end

Computed on 2026-12-28 from each mission's triggers, doors, teleporters, enemies, pickups and the ways between its rooms (all 32 missions; everything that is there counts as reachable for a player, nobody has played
them to the end). 28 missions have an end that sets LEVEL_END, and with teleporters as ways the rooms that lead there can be reached; `nuken64`, `shipn64`, `aztec64` and `tuben64` end with the last enemy. Nine missions had no end at first.
**All nine are repaired:**

| Mission | What was missing | Now |
|---|---|---|
| `powerdown`, `temple` | the wrong enemies woke | every enemy has its place in the list; all of them wake, all rooms can be reached |
| `nuken64`, `shipn64`, `aztec64`, `tuben64` | nothing sets LEVEL_END; a variable NME_COUNT is set in the start room | **inferred:** the mission ends when all enemies are dead |
| `genstation` | event 28, when four cores are done, had no action | **inferred:** event 28 ends the mission |
| `ramqan` | the boss Ramqan (102, his death moves object 19) and four shield turrets (103, their death gives pickup 10) | they are there, see "Three enemies of the N64 game" |
| `blackhole` | nine Ghosts (108) that count among the kills that bring out the parts of the gun; the last part ends the mission. The parts (102 to 105) are there as ammunition and keep their triggers | the Ghosts are there |

- **Places.** The engine left an unknown enemy out, and each later one moved up a place. Events and formations name enemies by place, so they woke a wrong one or none (98 of 105 such events in `biolab`, 118 of 134 in
  `powerdown`). `KeepMissingEnemy()` in `enemies.c` takes the place off the free list and marks it; it is never used nor alive. Checked in the engine: in all 32 missions every enemy stands in the place that its file
  gives. Asleep for ever by the computation, before and after: `biolab` 43 and 6, `powerdown` 24 and 0, `temple` 43 and 0, `genstation` 18 and 0.
- **What is inferred for the four "64" missions.** Facts: NME_COUNT is a name in Remastered's program beside LEVEL_END; only these four missions have it; an area in the start room sets it to 1; nothing sets LEVEL_END; the
  texts say "Kill all the drones and get out of there", "Clear out the threat", "Wipe them all out". `tuben64` says "Fight your way out of these tunnels and get to safety", which fits less well. Inferred from that: all enemies
  dead is the end. Our own choices: three seconds between the last death and the end, and an enemy that the engine does not have is dead as soon as it would appear. It counts as killed, and what its death sets off still
  comes, because in `shipn64`, `aztec64` and `tuben64` others wait for it. This holds in these four missions only (`ProcessMissingEnemies()`).
- **What is inferred for `genstation`.** Event 28 is in this mission only, and its one condition is "four cores done and checkend"; LEVEL_END is there and nobody sets it. Events 29 and 30 mark a core at work and done, and have no action.
- **Checked in the engine** (`host/port/kill.c`: enemies die one by one by the engine's own way): the four "64" missions end after the last enemy, also after a save and a load (`aztec64`, `tuben64`). `shipn64` needs the player to fly
  into the shaft beside the start room, which wakes the last enemy. `powerdown`, `temple` and `genstation` end with a test player who is in every room at once; that a way leads there is computed, not flown.
- **A full queue.** An area with a delay ("15 seconds after the player is in it") asked again for each picture. In the start room of `genstation` that filled the queue of 210 places, and as long as the ship stood there every other
  delayed trigger was lost, the four cores too. A fault of the original; `temple` and `azt-sp01` have such areas too, and three missions have one that only leads to the end. Now a half of the queue is kept for triggers that do not wait yet (`AddTriggerModQue()`).
- **Events 25 to 30** other than 28 do nothing in this engine and are harmless. 27 changes how an enemy behaves, 25 and 26 switch something on and off (not known what).

### Three enemies of the N64 game

`EnemyTypeOfN64()` in `enemies.c` turns the file's numbers 102, 103 and 108 into three new types of the engine: `ENEMY_Boss_Ramqan`, `ENEMY_ShieldTurret`, `ENEMY_Ghost`. They hold in every mission, so 64 enemies that were
missing are there: the Ghosts of `nuken64`, `shipn64`, `aztec64`, `tuben64`, `genstation` and `blackhole`, the shield turrets of `powerdown`, `biolab` and `ramqan`, and the boss.

- **From the data:** their own models (`models/n64/ghost.mx`, `bgobjects/n64/shieldturret.cob`, `ramqan.cob`) load as they are, with the texture `nme3`. Strength, radius, speeds, ranges, rates of fire, guns, where a gun sits
  and what its shots leave from are Remastered's (`defs/n64Enemies.txt`, `enemyGuns.txt`, `firePos.txt`; there z is up and y is forward).
- **Different from Remastered:** its boss jumps along its path; no enemy of this engine jumps, so it flies, level, as the Avatar does. In the test it stays in its room (Cube.000) and shoots from there into the arena below.
  Shots are the nearest that the engine has: the red enemy pulsar for the blue one; for the boss 10 shots of 32 where Remastered has 20 of 15 in the same time; the engine's own solaris and scatter rockets.
  A hidden Ghost is its own model drawn see-through (Remastered has a shader). Chances to avoid a shot are converted (0.6 is 2.5 here). No sounds of their own.
- **Checked on the PC** (`host/port/kill.c`): all three shoot at a player before them; every kill counts; `shieldT` comes to 4, `RamqanDed` to 1, `death1` to 20, `death3` to 10; both missions end; so do the other missions with
  these types. Save, load and save under address checks in `ramqan`, `blackhole`, `genstation`, `nuken64`, `powerdown` and `biolab`: nothing new. Not checked: how hard they are for a player. The boss has 15000, the engine's
  strongest boss 4096.
- **Still missing** (they block no mission's end): Manmech (`starship`), CargoDrone (`defend2`), Maldroid (`temple`), DreadNaught (`munitions`), Enforcer (`biolab` 12, `genstation` 6, `nuken64` 4). In `nuken64` they count as dead
  when they would appear.

## Saved games

The file has a version (`LOADSAVE_VERSION_NUMBER`, now 7). A save of another version is not loaded: its line says "too old to load", on the title's screen and in flight, and Enter does nothing. The slot counts as used and can be saved over.
The original warned of a crash and loaded it. Raise the number whenever places in lists or the order of fields change.

## A run that nobody plays

`run.txt` in the game's folder; the words stand at the top of `components/forsaken/port/run.c`. With `watchdog <seconds>` a run gets by without anybody:

- Each mission writes a line into `run-result.txt`: how it ended, the times of the save and the load and whether the ship was in its place after it, pictures a second in the middle one and in the slowest tenth, late refreshes,
  gaps in the music, the lowest PSRAM.
- `run-at.txt` names the mission in work. After a crash, or a minute without a picture (`TPK_CRASHLOG_STALL_SECONDS`), the badge starts the app again, and the app writes the report into its log and goes on with the next mission.
  After twelve such stops it stays in the launcher. A start by hand goes on too; delete `run-at.txt` to begin anew.
- A mission in flight that takes longer than the watchdog's time is left; one that hangs while it loads ends the app on purpose, and the run goes on as after a crash.

On the PC all 32 missions in one run start, save, load, show their rooms and make room for the next one, also with address checks (only the six known reports). Tried too: the app killed in the second of three missions,
and a watchdog that is too short. The run found a crash of the original: a save in `blackhole`, the only mission without trigger areas, after another mission.

## Known warts

- A mission is chosen by its place in the list of those that are on the card, so a card with a few missions has other numbers.
- A saved game is 0.25 to 1.3 MB, 80 to 90% of it zeros (runs of them could be left out). Saving stops the game for 0.3 to 1.3 s (30 missions, measured on the badge).
- Music goes down together with everything else when the limiter works.
- A new gamma setting only shows in textures that are loaded after it: from the next mission on.
- Most walls with a few black dots go through the slower path for textures with holes (SCOUT.md, "Speed").

## How to run it on the PC

1. A checkout of ForsakenX/forsaken at 5b24870 as `work/engine`; `git apply patches/engine.patch` in it.
2. `python3 -I tools/mkdata.py <unpacked kpf> work/run`: the data of Forsaken Remastered (GOG, 1.4.1) for this engine. Run the program in that folder.
3. `ENGINE=work/engine OUT=<folder> host/build.sh`. `ASAN=1` builds with address checks. `D3=<checkout of tanmatsu-descent3>
   DEFS=-DD3RAS` draws with its rasteriser.
4. Settings go in the environment (or in `host.env` for the simulator): `HOST_LEVEL=n`, `HOST_FRAMES=n`, `HOST_TOUR=n` (n pictures in each room),
   `HOST_SHOTS=n` (a picture on the disk), `HOST_LOG=n` (counts), `HOST_KEYS=<file>`, `HOST_GOD=1`, `HOST_CAMPAIGN=n` (each level ends after n pictures),
   `HOST_SAVE=n`, `HOST_HEAP=1`, `HOST_SNDLOG=1`, `HOST_ENDS=1` (how far each loader read).
5. `tools/rvbuild.sh`: the same with the badge's compiler, for the simulator of tanmatsu-lba2. `DEFS=-DFLOAT_MATH` maps the mathematics to single precision.
   `tools/rvsum.py` prices the result.

## The messages at the top

Seen by the badge's owner: the text jumps sideways now and then and has odd letters at its ends. The cause is in the original: `strncpy()` puts no end behind a line that fills its 25 places, so whatever
stood on the stack was printed after it, and the centring counted it. An interrupt writes below the stack pointer, so the letters changed from picture to picture. Shown with the old code: of 187 messages of the
game 65 moved, by up to 137 pixels, among them all 53 that are longer than a line. The new code moves none, also with four on the screen. The badge's compiler with imitated interrupts gives the same: the old code moves in 6 of 150 pictures, the new one in none. The same end was missing in `PlayerMessageQuePrint`, `MessageQuePrintAll`
and `DrawTextItem`; the other uses of `strncpy` end their text or do not reach the screen.

A second fault, which hid text but moved nothing: the two small views (to the rear, and of what a message is about) are drawn over the ends of long lines. The port sets messages between them, breaks lines
at words and keeps a message where it is as long as it lives; the original puts new ones on top and pushes the others down.

## Facts for the port

- Menus: arrows, Enter and Escape are enough. On "single player game" the cursor stands on the level: one Down, then Enter.
- The light cells of a level are read from the `.mxv` file's buffer in play (`lights.c`, XLight1Group): keep that buffer. The `.mx` buffers can go after loading.
- Some enemies use the models of the multiplayer bikers (`FindDuplicateModel`, `enemies.c`): leave out only the bikers that no enemy of the level wants.
- `HOST_TOUR` puts the ship in each room, so the first pictures of a room also load its sounds.
- Keys and the pad: `config.c`, PORT_KEYS and ConfigurePad(). Left stick slides and moves, right stick turns, up is nose up. R2 or A fires, L2 or B the second weapon, X turbo, Y mine,
  the shoulders roll, the d-pad slides, a press on a stick takes the next weapon.
- GodMode gives all weapons, whose orbs stand before the picture; `run.c` turns that gift off for its measurements.
- What the badge has not is out of the menus (`FORSAKEN_PORT` in `title.c`): "death match" is an empty disc that the cursor skips; the screen modes, full screen, vertical sync, 3D glasses, the list of joysticks, and the developers' save and debug menus are gone.
- The menus' letters are drawn by `tools/mkdata.py`, because Remastered has no such font. The engine wants their lower edge: the font carries that offset. (An earlier note here gave Remastered the blame; the fault was the converter's.)
- A sound's number has up to 16 variants, but the engine kept one sample for each number: the first variant that was loaded played for all. The port keeps samples by file.
- `textures\dummy` is a helper of the level editor and in no edition's data: harmless. `mushroom` is there as `sprites/MUSHROOM.png`; the ring of a large explosion (`shockwave.mx`) asks for it, and the converter now gives it that page. If its
  part of the page is the right one has not been looked at. `Enemies.txt` is there as `defs/enemies.txt`, in Remastered's own form, which this engine cannot read; the engine has its values built in, and they were not compared.
- Not compared: the course of a game with single precision against the original one.

## Lessons for the skill

- An engine that is not ported yet can be priced whole in the simulator: a null SDL, its own renderer interface filled by a small software renderer, and the badge's compiler. It gives the
  game and the drawing apart, by function. Source: `tools/rvbuild.sh`, `host/render.c`, `tools/rvsum.py`. Badge: no. Belongs: choosing.md.
- Before you choose a sibling's rasteriser, compile it from its own checkout behind the new engine's drawing calls and price both. The shim was 80 lines, and it showed that the tuned
  file cost the same as a plain one (31 against 34 ms) because most walls went through the path for textures with holes. Source: `host/d3ras.cpp`, SCOUT.md "Speed". Badge: no. Belongs: choosing.md, display.md.
- `sqrt`, `sin` and `pow` on floats call software `double`. Mapping them to `sqrtf`, `sinf` and `powf` by a forced header cut the game part of one level from 51 to 11 ms in the simulator.
  Source: `tools/rvinc/badge_compat.h`. Badge: no. Belongs: symptoms/6-slow.md.
- Walk the whole campaign in one run and print the heap at each level's start. One level looked fine at 21 MB; after 32 levels the heap was 125 MB, one missing `free` in three loaders. Source: `HOST_CAMPAIGN` in `host/drive.c`, `patches/engine.patch`. Badge: no. Belongs: storage-memory.md.
- Single player may load all models of multiplayer. 150 models of bikers that nobody rides were about 8 MB of heap. Look for a function that already switches models off by game mode. Source: `models.c`, EnableRelavantModels. Badge: no. Belongs: storage-memory.md.
- A remaster can hold the original's files. All 63 levels of Forsaken Remastered (Nightdive, KEX engine) are read to their end by the 1998 loaders; what is new is enemy and pickup types without code, and those index tables out of range. Test each level with address checks. Source: SCOUT.md "Data". Badge: no. Belongs: choosing.md.
- `free(&pointer)` in an engine's renderer is why only its debug build runs: the debug allocator reports it, a release build crashes. Source: `render_gl_shared.c`, FSReleaseRenderObject with `render_gl1.c`'s `delete_buffer` (5b24870). Badge: no. Belongs: symptoms.md.
- newlib of ESP-IDF 6.0.2 lacks `u_int8_t` and its family, `GLOB_ABORTED`, `ftime`, `access` and `glob`, as seen with the bare toolchain; not tried with the IDF's own headers. Source: `tools/rvinc/badge_compat.h`, `host/badge_libc.c`. Badge: no. Belongs: scaffold.md.
- Names of keys must be one to one. A pilot's file keeps keys by name; the port's SDL_GetKeyName() also named codes 65 to 90, so "w" came back as "W" and forward was dead at the second start only. Test every menu
  and the flight with a pilot from the run before. Source: `components/forsaken/port/sdl12.c`, SDL_GetKeyName. Badge: no. Belongs: input.md.
- A font scaled by a rounded-down `width / 512` has no size at 400 pixels: the menus were there without text. Look at every kind of menu at the badge's size. Source: `patches/engine.patch`, `2dtextures.c`. Badge: no. Belongs: display.md.
- A list of triangles copied from a sibling can be too short: 2600 were enough for Descent 3, a view here gives up to 9200. Count what is lost and print it. Source: `components/forsaken/port/draw.c`, `run.c`. Badge: no. Belongs: display.md.
- A tour that puts the player in the middle of each room must ask the engine if that point is inside the walls. A bike outside sees every room: 6479 triangles instead of 3187, and a slowest tenth of 4 pictures a second instead of 19. Source: `components/forsaken/port/run.c`, views(); SCOUT.md "Speed". Badge: no. Belongs: choosing.md.
- Price larger textures before you cut them: 256x256 against 128x128 cost 1% of a picture and 2.1 to 2.5 MB. Source: `tools/rvport.sh` with `DEFS=-DTEX_HALF`. Badge: no. Belongs: display.md.
- When a box, a bar and a cursor all stand one line off the text, the text is wrong and not the three others. Look first at what your own converter made: here it drew the font with an offset of 0. Source: `tools/mkdata.py`, font(). Badge: no. Belongs: display.md.
- Fit the simulator's prices to the first log of the badge: the same tour in both, one line a second, least squares on lines of data and lines of code. It gave 379 and 1872 cycles where 187 was assumed for both, and named code in flash as 5 to 8 ms of a picture. Source: `work/slot-result` log of 2026-12-28, SCOUT.md "On the badge". Badge: yes, the log. Belongs: diagnostics.md, choosing.md.
- An engine that sends whole rooms through each door spends its time on corners outside the view. Cut each object in pieces of 16 triangles with a box, made once when nobody moves its vertices, and project a corner only when a triangle needs it: 15.5 to 7.9 ms in the simulator, all pictures the same. Source: `components/forsaken/port/render.c`, make_boxes(), draw_piece(). Badge: no. Belongs: symptoms/6-slow.md.
- Prove an optimisation of a renderer on all levels: a sum of every picture of a scripted walk, before and after. 13,154 pictures take 10 s on the PC. Source: `host/port/host.c`, PORT_SUMS. Badge: no. Belongs: scaffold.md.
- A stop-gap for a slow load is to look at what is opened twice: 940 opens for 412 files in two levels. Source: SCOUT.md "On the badge"; `components/forsaken/port/f_pack.c`. Badge: no. Belongs: storage-memory.md.
- An engine may ask for 1500 file names at each level start only to count variants of sounds. Answer from a list in memory. Source: `components/forsaken/port/f_sound.c`, f_sound_there(). Badge: no. Belongs: audio.md, storage-memory.md.
- ESP-IDF 6 declares `funopen()` of its picolibc with `int (*)(void*, char*, int)`, not as picolibc's own header has it. Source: `components/forsaken/port/f_pack.c`. Badge: no, build only. Belongs: scaffold/toolchain.md.
- An address checker at the end of a test can swallow the test's own last line on stdout: write failures to stderr. Source: `tests/`. Badge: no. Belongs: diagnostics.md.
- AddressSanitizer stops at its first error by default. With `halt_on_error=0` and `-fsanitize=undefined` beside it, the write to ship 255 came out. Source: `host/port/build.sh`, `patches/engine.patch` (`primary.c`). Badge: no. Belongs: scaffold.md.
- A task with its stack in PSRAM must not call NVS, nor anything else that sends a command to the flash chip: the cache is off in that time, and ESP-IDF stops with an assert in `cache_utils.c`
  ("Illegal instruction" in the crash record, SP at 0x48...). Plain reads of constants in flash are no such command. The PC build cannot show it. Read the launcher's volume in `app_main`, right after `nvs_flash_init()` and before the display starts, and hand it on. Source: `work/slot-result` crash record of build fded8fe,
  `components/forsaken/port/app/f_app.c`, f_launcher_volumes(). Badge: yes, the crash and the repair. Belongs: storage-memory.md, audio.md, scaffold.
- Such calls can be found on the PC in half a second: read `objdump -d` as a graph of calls, start at the task's function, look for `nvs_*`, `esp_partition_*` and `esp_flash_*`. On the build that crashed it prints
  `game_main > forsaken_main > InitView > InitializeSound > sound_init > f_host_sound > nvs_open`. As a step after the link it stops the build. The same graph shows if IRAM code uses code or static data in PSRAM. Calls through tables of pointers stay unseen.
  Source: `tools/check-flash-calls.py`, `CMakeLists.txt`. Badge: no. Belongs: scaffold, storage-memory.md.
- `strncpy()` into a stack buffer, then a print that centres by `strlen`: text that jumps sideways with odd letters, only now and then. x86 hid it (a zero stood behind); the badge's compiler in the simulator with
  an imitated interrupt (a frame of registers written below the stack pointer about every 100,000 instructions) showed it. Quick way on the PC: wrap the print function, fill the stack before each call, and compare the places of the text over
  a film of all messages. Source: `patches/engine.patch`, `text.c`; NOTES.md "The messages at the top". Badge: the fault was seen there, the repair has not run. Belongs: symptoms.md, diagnostics.md.
- Variables that are read before they are set: build once with `-ftrivial-auto-var-init=zero` and once with `=pattern` and compare the sums of all pictures. It found a texture path that was never written (139 of
  13,154 pictures). Source: `patches/engine.patch`, `tload.c`, GetLevelTexturePath. Badge: no. Belongs: diagnostics.md.
- Test menus with random walks: only the keys (or only the pad's buttons) that the player has, then Escape ten times. Log menu and line; compare what keys and pad reach. 290 walks took minutes.
  Source: `host/port/host.c`, `menus` in `port/run.c`. Badge: no. Belongs: input.md.
- The buffer of a file from `fopen()` in ESP-IDF 6.0.2 (picolibc 1.8.10) is `st_blksize` of the file, on FAT `CONFIG_FATFS_VFS_FSTAT_BLKSIZE`: 8192 in this app. 128 bytes (`BUFSIZ`) only when that option is 0. An earlier
  version of this bullet said 128 for every file and "3100 writes became 25"; it was about 50. A file from `funopen()` always has 128 bytes, inside the FILE itself (`calloc(208)`, buffer from byte 80 to the end of the block).
  So picolibc's fault with a full buffer (a byte behind it by the next `fputc()`/`fputs()`/`fprintf()`) hits a `funopen()` file far more often, and writes into the head of the next heap block. An own file layer over
  `funopen()` needs the repair at link time. Source: disassembly of `funopen` and `__bufio_buffer_allocate_locked` in this app's ELF; `components/forsaken/port/f_pack.c`, disk_open(); the kit's `tpk_picolibc_fix`. Badge: no. Belongs: storage-memory.md.
- When an engine leaves out things that it does not know, keep their place in the table: files name things by number. It mended seven missions out of nine together with two small rules. Source: NOTES.md "Missions without a reachable end", `enemies.c` KeepMissingEnemy(). Badge: no. Belongs: choosing.md.
- Whether a mission can end is a question of data: dump triggers, doors and rooms after loading and compute what can be reached. The levels that are surely good are the test of the method.
  Source: NOTES.md, the same. Badge: no. Belongs: choosing.md.
- Let the engine itself play its triggers: a test that kills each enemy by the game's own function and sends a player through every trigger area found a queue that a waiting player fills, which no reading of the data showed.
  Source: `host/port/kill.c`, `triggers.c` AddTriggerModQue(). Badge: no. Belongs: diagnostics.md.
- A warning is not a refusal: this engine said "you will most likely crash" and loaded the old save. Raise the save version with every change of what a number means, and refuse in the list, before the mission starts.
  Source: `loadsave.c`, SaveGameIsOld(). Badge: no. Belongs: storage-memory.md.
- Where a whole picture is synced with the cache: in the panel driver's `draw_bitmap` (panel buffer to memory, up to 768 kB in one call) and in the PPA driver for its input. `CONFIG_ESP_MM_CACHE_MSYNC_C2M_CHUNKED_OPS` cuts both in pieces.
  It does not cut the other direction: the PPA driver drops its whole output window from the cache in one critical section for each picture. With the setting on, each sync also takes a mutex, and a call with M2C and UNALIGNED together
  returns with the mutex held; no caller in ESP-IDF 6.0.2, the BSP or the kit does that. Source: ESP-IDF `esp_cache_msync.c`, `ppa_srm.c:263-269`, `esp_lcd_panel_dpi.c:620`. Badge: no. Belongs: display.md.
- Run all missions in one go, with a save and a load in each: a mission alone hides what the one before leaves behind. `blackhole` has no file of trigger areas; the count of the last mission stayed, and a save read from
  address 0. Source: `patches/engine.patch`, `trigarea.c`; `components/forsaken/port/run.c`. Badge: no. Belongs: diagnostics.md.
- A long unattended run needs three things: the step in work on the card before it begins, a start after a crash that goes on with the next step, and a limit for how often. Source: `components/forsaken/port/run_at.c`,
  `main/main.c`. Badge: no. Belongs: diagnostics.md, scaffold.
- Give a converter for players one command, and run it once from an empty folder with the shop's own file. That found a font at a path of one PC, and names cut at "/" that would have left out every file on Windows. A test
  without Windows: the same program with `os.sep` and `os.path.relpath()` giving backslashes, and the same bytes come out. Source: `tools/mkcard.py`, `tools/mkdata.py`. Badge: no. Belongs: release.md.
- A step that takes seconds on the badge and nothing on the PC: time the same function in a slow and a quick mission, not against a feeling. 0.26 s against 0.003 s on the PC showed an all-pairs search that was 11 s on the
  badge. Source: `work/engine/node.c`, `SetNetworkDistance()`; this file, "All missions on the badge". Badge: yes (the 11 s). Belongs: diagnostics.md.
- One long step without a picture at a load that is not the card: look for a table over all pairs of places (ways, visibility) that the engine makes at the load. A search that walks every way took 11 s on the badge for 246 places and 219 ms on
  the PC, so a PC's time says little about it; Dijkstra took 1.4 ms on the PC and gave the same table bit for bit. Source: `node.c`, `NODECHECK=1 host/port/build.sh`. Badge: only the old time. Belongs: storage-memory.md
- To prove that a repair changes nothing in play, let both versions fly by themselves for 20 s on the PC with addresses that are not random, save, and compare the saves. Compare the old version with itself under other addresses first: values that were
  never set differ there too. Source: the section "Repaired in 0.1.1". Badge: no. Belongs: release.md
