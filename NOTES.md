# Notes: Forsaken on the Tanmatsu

State on 2026-12-28: a scout on the PC (`SCOUT.md`). No app for the badge yet.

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

## Facts for the port

- Menus: arrows, Enter and Escape are enough. On "single player game" the cursor stands on the level: one Down, then Enter.
- The light cells of a level are read from the `.mxv` file's buffer in play (`lights.c`, XLight1Group): keep that buffer. The `.mx` buffers can go after loading.
- Some enemies use the models of the multiplayer bikers (`FindDuplicateModel`, `enemies.c`): leave out only the bikers that no enemy of the level wants.
- `HOST_TOUR` puts the ship in each room, so the first pictures of a room also load its sounds.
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
