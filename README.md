# KvC Driftblade

A Nintendo 3DS homebrew game with real stereoscopic 3D: drift through five neon cities, then slice the boss waiting at the end. You are Kai, a noodle courier with a katana. Order 67 has to be delivered. Between races and fights the story is a visual novel with choices, 8 bad ends and 4 finales. Dark humour, for adults.

![Rust Harbor](docs/race.png) ![Boss fight](docs/fight.png) ![Story](docs/story.png)

## Install
Needs a 3DS with custom firmware. In FBI choose **Remote Install**, then **Scan QR Code**, or download [`d.cia`](d.cia), copy it to the SD card and install it from there.

<img src="docs/qr.png" width="320" alt="QR code for FBI">

## Controls
| | Driving | Fighting |
| --- | --- | --- |
| Circle Pad | steer | move |
| A | gas | parry (yellow flash) |
| B | brake | dodge (red flash) |
| R | hold + steer: drift | ninja run |
| L | nitro | Blade Mode |
| X | slash bikers and vans | slash, combo, cut in Blade Mode |
| Y | | heavy slash |
| D-Pad | up: lag switch, the rival freezes; down: rollback, undo the last 2.5 seconds | LAG PACK: up PING 2000 (the hit lands 2 seconds later), right PACKET BURST, left LAG SPIKE, down ROLLBACK |
| Touch screen | like posts for energy, lag buttons | draw cuts in Blade Mode |
| START | pause | pause |

Longer drifts give a bigger boost and more blade energy. Perfect parries and combos break a boss's guard: press L and cut. After the last hit, cut through the glowing core for a full heal and bonus aura.

314 memes hide in the feed, on billboards, on trucks and in the boss attacks. How many jump at you is set in the options (OFF to NO LIMIT).

The city has a day and a night, twelve minutes long.

The game saves by itself every few seconds, also in the middle of a race or a fight, and CONTINUE goes back to that moment.

## Your own music
Put MP3 or WAV files (16 to 32 bit) into `3ds/driftblade/music` on the SD card and restart the game. They replace the built-in loops. A song with `[race]`, `[boss]` or `[title]` in its file name only plays there. Pick songs under PHONE, Kumozo FM.

## Files
The save file is `sdmc:/3ds/driftblade/save.bin`. If the graphics chip ever stops answering, the game writes `freeze-<version>.txt` next to it, restarts the console and draws its models in a simpler way from then on; delete that file to go back. The game never goes online and collects nothing.

## Build
devkitARM with libctru and citro3d, plus `makerom` and `bannertool`:

    make assets   # models, pictures, music, voices: python3 with numpy, scipy, pillow, lz4, cairocffi, etcpak, fast-simplification, meshoptimizer; espeak-ng; Noto Color Emoji and Noto Sans CJK
    make cia

The story is written in `story/story.txt`, `tools/gen_story.py` checks it (every line reachable, every path ends) and turns it into commands. All characters are drawn in code by `tools/anime.py`.

`host/` builds the same game for Linux with a small software renderer and a bot that plays the story (`./driftblade_host demo`).

The characters, cars and scenery are modelled in code (`tools/modelkit.py`, `tools/gen_models.py`): 21 smooth models in two detail levels with shading baked in, moved by bones and lit by a material picture that the graphics chip can look up quickly.

`tools/check_shader.py` runs with every build and stops it when a shader breaks a rule that freezes a real console (emulators do not mind). `CHECK=1 REC=1 ./driftblade_host demo` checks every frame for bad numbers, unflushed memory, wrong indices and too much work for the graphics chip.
