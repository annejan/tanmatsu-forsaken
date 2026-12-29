# Changelog

## 0.1.1

- Old Power Station, Tolchok Foundry and Ramqan's Lair start faster, and so do their saved games: the engine's search for the enemies' ways took up to 11 seconds there, without a picture. The ways that it finds are the same.
- Saved games of 0.1.0 work.
- For tests: `make build TEST=1` writes only in `/sd/forsaken/test`.

## 0.1.0

The first version.

- Single player: the 32 missions of Forsaken Remastered (GOG), saved games, sound effects, music (off at first).
- 400x240, drawn by both cores in software and shown twice as large.
- The badge's keyboard, a USB keyboard, mouse and gamepad. All menus work with keys alone and with a gamepad alone.
- Three kinds of enemy of the Nintendo 64 game that the engine did not have: the Ghost, the shield turret and the boss Ramqan. Five more are missing (README.md).
- An end for nine missions that could not be ended in this engine.
- `tools/mkcard.py` makes the folder for the SD card from your own copy of the game.
- Repairs of the engine, in `patches/engine.patch`: among others, crashes after the last mission, at a save in Blackhole after another mission, and in saved games
  of another build; messages that jumped sideways; triggers that got lost in a full queue.
