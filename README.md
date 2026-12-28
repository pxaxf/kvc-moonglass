# KvC Driftblade

A Nintendo 3DS homebrew game with real stereoscopic 3D: drift through five neon cities, then slice the boss waiting at the end. You are Kai, a noodle courier with a katana. Order 67 has to be delivered.

![Rust Harbor](docs/race.png) ![Boss fight](docs/fight.png)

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
| Touch screen | like posts for energy | draw cuts in Blade Mode |
| START | pause | pause |

Longer drifts give a bigger boost and more blade energy. Perfect parries and combos break a boss's guard: press L and cut. After the last hit, cut through the glowing core for a full heal and bonus aura.

186 memes hide in the feed, on billboards, on trucks and in the boss attacks. How many jump at you is set in the options (OFF to NO LIMIT).

The save file is `sdmc:/3ds/driftblade/save.bin`. If the graphics chip ever stops answering, the game writes `freeze-<version>.txt` next to it, restarts the console and draws its models in a simpler way from then on; delete that file to go back. The game never goes online and collects nothing.

## Build
devkitARM with libctru and citro3d, plus `makerom` and `bannertool`:

    make assets   # models, pictures, music, voices: python3 with numpy, scipy, pillow, lz4, fast-simplification, meshoptimizer; espeak-ng; Noto Color Emoji and Noto Sans CJK
    make cia

`host/` builds the same game for Linux with a small software renderer and a bot that plays the story (`./driftblade_host demo`).

The characters, cars and scenery are modelled in code (`tools/modelkit.py`, `tools/gen_models.py`): 21 smooth models in two detail levels with shading baked in, moved by bones and lit by a material picture that the graphics chip can look up quickly.

`tools/check_shader.py` runs with every build and stops it when a shader breaks a rule that freezes a real console (emulators do not mind). `CHECK=1 REC=1 ./driftblade_host demo` checks every frame for bad numbers, unflushed memory, wrong indices and too much work for the graphics chip.
