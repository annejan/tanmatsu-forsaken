# Changelog

## 0.1.3

- With a Stadia controller each trigger also did what the other one does: the first and the second weapon fired together. Now the right trigger fires the first weapon and the left one the second. Other controllers did not have this fault.
- tanmatsu-port-kit 0.4.3.

Tested on a PC with the reports of a real Stadia controller, in the port kit's own test. Not played by hand.

## 0.1.2

- When the app hangs or crashes, it restarts into the launcher and leaves a report in `/sd/forsaken/crash.txt`: which step of the start did not end, or where each task stood. In 0.1.0 and 0.1.1 the detector for a game that stands
  still did nothing in the released app, and a start that hung would have stayed on a blue screen.
- A start that fails shows its message in more cases, in place of a crash.
- Each picture is made ready off the screen, and shown whole at the panel's refresh.
- USB gamepads with twelve buttons (such as a Logitech F310 in its D mode) have the right button names.
- Saved games, settings and the game's files of 0.1.0 and 0.1.1 work as they are.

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
