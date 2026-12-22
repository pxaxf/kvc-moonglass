# KvC Moonglass

Records video on a Nintendo 3DS with a microphone plugged into the **audio jack**, in its own app or
**over games and the HOME Menu**. Made for the RØDE Wireless GO II, and usable with any mic that has a
phone-style 3.5 mm plug.

<img src="docs/recording.png" width="300" alt="Moonglass while recording: camera picture on the top screen, level meter and timer on the bottom screen">

> **Status of 2.0.0:** the app was tested in an emulator, not yet on a real console. **Recording outside
> the app is experimental:** its recording code ran in the emulator with made-up screens and sound, but
> the parts that touch the real console (starting through Luma3DS, reading a game's screens and the mic
> chip) have never run on hardware. It can freeze the console. Save your game first; if it happens, hold
> POWER to switch off. Nothing starts by itself after that.

## Install with FBI

You need a 3DS with [Luma3DS](https://github.com/LumaTeam/Luma3DS) and [FBI](https://github.com/Steveice10/FBI).

<img src="docs/qr.png" width="260" alt="QR code that links to moonglass.cia">

1. Connect the 3DS to Wi-Fi and open FBI.
2. Choose **Remote Install**, then **Scan QR Code**.
3. Point the camera at the code and press **A** to install.

It replaces JackCam 1.0.0, the first version of this program. Old clips stay in `/JackCam`.

## Connecting the mic

The 3DS jack takes a 4-pole (TRRS) plug, like a phone headset. The Wireless GO II receiver has a
3-pole (TRS) output, so **the cable that comes with it will not work alone**:

    transmitter  ~~~  receiver [3.5 mm out]  ---  TRS-to-TRRS cable  ---  3DS audio jack

- Use one TRS-to-TRRS cable (such as the RØDE SC7), or the supplied SC5 cable plus a
  TRS-to-TRRS adapter (such as the RØDE SC4).
- Set the receiver's output to its lowest level first (-24 dB), then raise it if needed.

**Check that the external mic is really in use.** The console decides this in hardware; an app cannot
switch it. "Audio jack plugged in" only means that a plug is there. Scratch the 3DS next to its own mic
hole, then speak into the RØDE. The meter should only move for the RØDE.

## In the app

| Button | Does |
| --- | --- |
| **A** or **L** | start / stop recording |
| **Y** | set the gain for you: talk normally for 6 seconds |
| D-pad | gain up / down |
| **X** | back camera / selfie camera |
| **R** | change picture size and frame rate |
| **SELECT** | record outside the app |
| **START** | exit |

## Outside the app

One-time preparation: hold **SELECT** while switching the 3DS on, turn on **Enable loading external
FIRMs and modules** in the Luma menu, and save with **START**. Luma3DS 13.2 or newer is needed.

1. In Moonglass, set the mic gain, press **SELECT**, choose what to record and press **A** to turn it on.
2. Leave the app with **START** (not only with HOME: the app would keep the mic).
3. Press **L + SELECT** in a game or the HOME Menu to start, and again to stop. Two other
   combinations can be chosen.

What to record: the top screen, both screens, the back camera or the selfie camera, always with the
mic. **Game sound is not recorded.** The notification light is red while recording, blinks green when
the clip is saved, and blinks red three times if something went wrong; the reason is in
`/3ds/moonglass/outside.log`.

Limits:

- After each power-on, turn it on again in the app.
- Closing the lid, or opening Moonglass, saves and ends the clip.
- Old 3DS: not in games that use the extra memory mode (Smash Bros., Pokémon Sun / Moon, Monster
  Hunter and others). DS and GBA games cannot be recorded on any model.
- Sound is 16.4 kHz here (32.7 kHz in the app). In the HOME Menu, which uses the mic itself, it is lower.
- A game that uses the mic keeps it; the clip then has the game's mic signal or silence.
- Do not run it together with 3DS Recorder: both use the mic chip.

For screen recordings **with game sound**, use
[3DS Recorder](https://github.com/BolgarMaxym97/3ds-recorder). It is tested on real consoles and can
record the mic as well.

To remove it, delete the app and `/luma/sysmodules/0004013000F4B502.cxi`.

## Recordings

Clips are saved in `/Moonglass` on the SD card as `.avi` (MJPEG video, 16-bit mono sound). VLC plays
them. To get an `.mp4` for phones and social media:

    ffmpeg -i clip.avi -c:v libx264 -crf 18 -pix_fmt yuv420p -c:a aac -b:a 160k clip.mp4

| Mode | Old 3DS / 2DS | New 3DS / 2DS |
| --- | --- | --- |
| App, 400x240 | 20 or 30 fps | 20 or 30 fps |
| App, 640x480 | 10 fps | 20 fps |
| Outside, one screen or camera | 15 fps | 20 fps |
| Outside, both screens (400x480) | 10 fps | 20 fps |

These are target rates. When the console cannot keep up, a picture is repeated so that sound and
picture stay together. A new file starts before 2 GB.

## Building

With [devkitPro](https://devkitpro.org/wiki/Getting_Started) (`3ds-dev`), plus
[makerom](https://github.com/3DSGuy/Project_CTR) and, for the `.cia`,
[bannertool](https://github.com/carstene1ns/3ds-bannertool):

    make cia                            # moonglass.cia, with the outside module in it
    make -C tests && tests/host_test    # encoder and file format, on a PC
    make -C sysmod TEST=1               # the outside module with made-up screens, for an emulator

| Folder | Contents |
| --- | --- |
| `source/` | the app; `jpeg.c`, `avi.c`, `recorder.c` and `camera.c` are shared with the module |
| `sysmod/` | the module that records outside the app |
| `data/`, `meta/` | backdrop, icon, banner and CIA manifest |
| `tools/` | scripts that draw the artwork and fonts |

## Licence

MIT, see [LICENSE](LICENSE). Third-party parts are listed in [THIRD_PARTY.md](THIRD_PARTY.md).
KvC Moonglass is not affiliated with Nintendo or RØDE.
