# KvC Mooncast

Shows your Nintendo 3DS on a Windows PC over Wi-Fi, **both screens with the game's sound**, while you play.
Made with an older (not "New") 3DS in mind, where the usual streaming programs do not run or show one screen.

<img src="docs/pc.png" width="420" alt="The Windows program showing both screens of a 3DS"> <img src="docs/3ds.png" width="250" alt="The 3DS app: switch, code and address">

> **Status of 1.1.0.** Version 1.0.1 streamed from a real older 3DS, but lagged badly. 1.1.0 has a new connection and
> was measured with the 3DS part in an emulator behind a made-up bad Wi-Fi; it has not been confirmed on a console yet.
> It could still freeze the console: **save your game first**; if it happens, hold POWER to switch off.
> Nothing starts by itself after that.

**Updating from 1.0:** update both parts, the 3DS app and the Windows program. They only work with each other in the same
version. Open the app on the 3DS once after the update.

## Install

**3DS.** You need [Luma3DS](https://github.com/LumaTeam/Luma3DS) 13.2 or newer and [FBI](https://github.com/Steveice10/FBI).
In FBI choose **Remote Install**, then **Scan QR Code**:

<img src="docs/qr.png" width="260" alt="QR code that links to c.cia">

The first time, the app offers **A  Switch on in Luma3DS**. This sets "Enable loading external FIRMs and modules", which
streaming needs, and restarts the console; then open the app again. It changes one digit in `/luma/config.ini` and keeps
a copy of the file as `/luma/config_before_mooncast.ini`. If old firmware files or unknown modules are in `/luma`, which
this option would load as well, it changes nothing and names the file. By hand: hold **SELECT** while switching the
3DS on, choose the option, save with **START**.

**PC.** Download [KvC-Mooncast.exe](https://github.com/pxaxf/kvc-moonglass/raw/mooncast/download/KvC-Mooncast.exe) and start it.
There is nothing to install. Windows 10 or 11, 64 bit. Windows may say "unknown publisher", because the program is
not signed: **More info**, then **Run anyway**.

## Use

1. Open **KvC Mooncast** on the 3DS. It switches itself on and shows a four-digit code.
2. Start the program on the PC. It finds the 3DS by itself and asks for the code, the first time only.
3. Press **START** on the 3DS and play. The picture follows from game to game and through the HOME Menu.

After each power-on, open the app on the 3DS once. If the PC finds nothing, type in the IP address that the 3DS shows on both screens.
The notification light is blue while the PC is watching. From then on the 3DS app hides its address and code, so that they
do not end up in a stream or recording; they return when the PC disconnects.

| On the PC | |
| --- | --- |
| Move the mouse | the bar with layout, picture, screenshot, full screen, volume |
| **L** | next layout: both, side by side, big top screen, top only, bottom only |
| **P** | size of the picture: automatic, always sharp (full size), always fast (half size, more pictures a second) |
| **S** | screenshot, saved in *Pictures\KvC Mooncast* |
| **F**, double click | full screen, **Esc** ends it |
| **M**, **+**, **-**, mouse wheel | sound |
| **T** | always on top |
| Right click | everything, also quality, frame rate and background colour |

**For Twitch, YouTube or a recording:** in OBS add a **Window Capture** of "KvC Mooncast" and an **Application Audio
Capture** of the same program. The bar hides itself. The green background can be cut out with a Chroma Key filter.

## What to expect

- An older 3DS makes the picture with whatever time the game leaves over. Calm and 2D games look best. If a 3D game is
  not smooth enough, choose **always fast** or show one screen only. Parts of the picture that do not change cost nothing.
- **Not on an older 3DS:** games that restart the console into their own memory mode (Pokémon Sun / Moon / Ultra Sun / Ultra
  Moon, Smash Bros., Monster Hunter and some others). The restart ends the module.
- **Not on any 3DS:** DS and GBA games, also inside TWiLight Menu++. They run in a separate mode of the console.
- Local multiplayer and StreetPass share the antenna with the stream. Do not use both.
- Do not run it together with NTR streaming, and switch off 3DS Recorder.
- The 3DS only knows 2.4 GHz Wi-Fi. Close to the router is better; the PC is best connected by cable or on 5 GHz.
- The battery runs down faster.

**Privacy.** Everything stays in your own network. The code keeps others in it from simply looking, but the picture itself
is not encrypted. Use it at home, not in a public Wi-Fi.

**If it lags,** move the mouse: the bar at the top shows pictures a second, the delay of the connection and lost packets. The delay
counts what is on top of the fastest packet. Right click, **Show the log file** opens the folder with `log.txt`, which has a line
for every five seconds.

If something fails, `/3ds/mooncast/module.log` on the SD card says what happened. To remove it, delete the app and
`/luma/sysmodules/0004013000F4BC02.cxi`.

## How it works

The app puts a small module on the SD card, and Luma3DS runs it beside games. The module copies each screen, cuts it
into strips of 16 columns, and codes only strips that changed (the mathematics of JPEG, in ARM SIMD instructions).
Strips are shared between both processor cores at the lowest priority. The sound is what the DSP hands to the
speakers, as ADPCM. Picture and sound travel in UDP packets, and nothing waits for a confirmation. The PC reports 20 times a
second how long packets queue, how many are lost and which strips are damaged; the module sets detail, size and pictures
a second by that and sends only the damaged strips again. Parts that stop moving are sent once more in high quality.
If a firewall blocks UDP, everything goes through TCP.
`common/proto.h` describes the connection.

| Folder | Contents |
| --- | --- |
| `sysmod/` | the module: `cast.c` screens, `sound.c`, `net.c`, `hw.c` everything that touches the console |
| `source/` | the 3DS app |
| `pc/` | the Windows program: `client.cpp` connection, picture, sound; `mooncast.cpp` the window |
| `common/` | connection format, encoder and decoder |
| `tests/` | codec test, and a viewer without a window |

    make cia                  # 3DS: devkitPro (3ds-dev), makerom, bannertool
    make -C pc                # Windows: mingw-w64
    make -C sysmod TEST=1     # the module with made-up screens, for an emulator
    make -C tests && tests/codec_test tests/fight.rgb

## Licence

MIT, see [LICENSE](LICENSE). Third-party parts are listed in [THIRD_PARTY.md](THIRD_PARTY.md).
KvC Mooncast is not affiliated with Nintendo.
