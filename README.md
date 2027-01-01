# KvC Moonglass

Records video on a Nintendo 3DS with a microphone plugged into the **audio jack**, in its own app or
**over games and the HOME Menu**. Made for the RØDE Wireless GO II, and usable with any mic that has a
phone-style 3.5 mm plug.

<img src="docs/recording.png" width="300" alt="Moonglass while recording: camera picture on the top screen, level meter and timer on the bottom screen">

> **Status of 2.9.1:** the app works on a real 3DS, and so did recording with a half-plugged 2-ring plug (2.5). The gallery, the dates
> inside videos, sending to a phone, photo mode, 9:16 and reading the 3DS's internal memory are so far only tested in
> an emulator. **Recording outside the app is
> experimental:** the parts that touch the real console (starting through Luma3DS, reading a game's
> screens and the mic chip) have not been confirmed on hardware. It can freeze the console. Save your
> game first; if it happens, hold POWER to switch off. Nothing starts by itself after that.

## Install with FBI

You need a 3DS with [Luma3DS](https://github.com/LumaTeam/Luma3DS) and [FBI](https://github.com/Steveice10/FBI).

<img src="docs/qr.png" width="260" alt="QR code that links to moonglass.cia">

1. Connect the 3DS to Wi-Fi and open FBI.
2. Choose **Remote Install**, then **Scan QR Code**.
3. Point the camera at the code and press **A** to install.

It replaces JackCam 1.0.0, the first version of this program. Old clips stay in `/JackCam`.

## Connecting the mic

The 3DS jack takes a 4-pole (TRRS) plug, like a phone headset. The Wireless GO II receiver has a
3-pole (TRS) output, so the cable that comes with it does not fit electrically. The reliable way:

    transmitter  ~~~  receiver [3.5 mm out]  ---  TRS-to-TRRS cable  ---  3DS audio jack

- Use one TRS-to-TRRS cable (such as the RØDE SC7), or the supplied SC5 cable plus a
  TRS-to-TRRS adapter (such as the RØDE SC4).
- Set the receiver's output to its lowest level first (-24 dB), then raise it if needed.

### With a 2-ring (TRS) plug

Pushed all the way in, the sleeve of a 2-ring plug connects the console's mic contact to ground (a contact
[measured there](https://problemkaputt.de/gbatek-3ds-connector-pinouts.htm) is grounded when a plug is in),
and nothing can be heard. No program can change that. Pulled out by one contact, about 3 mm, the mic contact
gets the plug's sleeve and the ground contact gets its ring, so the RØDE's signal lies exactly between the two:

1. Turn the **3DS volume all the way down**, and do not charge the receiver or the 3DS meanwhile.
2. Put the plug in, then press **B** until the top line says **Jack, half plugged**.
3. Speak, and pull the plug out slowly until the screen says **Sound found**. Fix it there with tape.

This has worked on a real 3DS. A plug that is half in is easily moved, so check the meter before every clip.
An adapter costs little and does not have this problem. A headset splitter with its own mic socket works in
the same way: the RØDE's plug goes into the mic socket.

### Which mic is recorded

Left to itself, the 3DS only switches to the jack for sources that look like a phone headset, and it does
not notice every plug. Moonglass therefore sets the choice in the sound chip and does not ask whether
something is plugged in: with **audio jack** and **half plugged**, only the jack is recorded. While nothing is
heard and no recording runs, it makes that choice again every few seconds, in case the plug came later. Use
the 3DS's own mic (**B**) if nothing or only headphones are plugged in.

To check, scratch the 3DS next to its own mic hole, then speak into the RØDE: only the RØDE should move
the meter. If the meter stays empty, the sound does not reach the console: check the cable (4 poles, the
right way round), that the plug is all the way in, and that the transmitter is on and not muted. What
the console reported is in `/3ds/moonglass/app.log`.

## In the app

The bar at the bottom of every page leads to **Gallery**, **Video**, **Photo** and **Outside**. Tap it, or use
**L** and **R**. Every button on the screen shows the key that does the same.

| Video page | Does |
| --- | --- |
| **A** | start / stop recording |
| **B** | mic: audio jack / jack with a half-plugged 2-ring plug / the 3DS's own |
| **X** | back camera / selfie camera |
| **Y** | shape of the picture: wide / 9:16 / 9:16 with the 3DS turned |
| D-pad left / right | picture size and frame rate |
| D-pad up / down | mic level |
| **SELECT** | set the mic level for you: talk normally for 6 seconds |
| **START** | exit |

## 9:16 for phones

<img src="docs/turned.png" width="360" alt="The 3DS held like a book: a tall picture on the left screen, all buttons upright on the right screen">

Press **Y** on the Video or Photo page:

- **9:16, held normally:** the middle of the camera's picture is recorded, 272x480 (photos 270x480).
- **9:16, turned:** hold the 3DS like a book, with the top screen on the left or on the right. The picture is
  turned upright in the file, and the buttons on the touch screen turn with you. This uses nearly the whole
  camera: up to 368x640 (photos 360x640).

The files are really tall, not just marked as such, so every player shows them the right way up. The
selfie camera looks like a mirror on the 3DS, but is saved the way others see you, with readable text. Tall clips go to
`/Moonglass`, as the 3DS Camera only knows wide videos. In the gallery, **Y** turns a tall video or picture so
that it fills the top screen.

## Photos

<img src="docs/photo.png" width="360" alt="Photo page with the 3DS turned: picture on the left screen, a large button on the right screen">

**A** takes a photo of 640x480, the full size of the 3DS's cameras, or one in 9:16. **X** changes the camera
(back, selfie, or 3D with both back cameras), **Y** the shape, and the D-pad sets the self-timer to 3 or 10
seconds. **SELECT** opens the picture settings: choose one with the D-pad and change it with **Y** and **X**,
or tap its left or right half.

| Picture setting | |
|---|---|
| Scene | normal, portrait, landscape, night, text |
| Brightness, contrast, sharpness | in steps around 0 |
| White balance | automatic, or for five kinds of light |
| Filter | black and white, sepia, negative and others, made by the camera itself |
| Low light | longer exposure: brighter, but blurred if anything moves |
| Less noise, corners, quality | noise filter, correction of dark corners, JPEG quality |

Photos go into the 3DS Camera's own folder on the SD card, `.JPG` or, in 3D, `.MPO` (Multi-Picture Format),
with date and a small preview inside. If a 3D picture looks inside out, press the D-pad **up** to swap the two
eyes. 3D needs the console held normally.

## Gallery

<img src="docs/gallery.png" width="300" alt="The gallery: a grid of videos, pictures and sounds on the bottom screen, the chosen one on the top screen">

Everything in `/DCIM`, `/Moonglass`, `/JackCam` and `/Music`, newest first, and the photos that the 3DS Camera
saved to the console itself instead of the SD card (marked "3DS memory", only read, never changed). **X** switches between all,
videos, pictures and audio; swipe or use the D-pad for older files. While something is open: **A** pauses, the
D-pad jumps 5 seconds, **L** and **R** go to the next file, and the time bar can be touched.

It plays MJPEG videos (`.avi`: those of Moonglass and of the 3DS Camera), `.jpg` and `.mpo` pictures
(3D ones in 3D when opened), `.mp3` and `.wav`. Sound recordings of the Nintendo 3DS Sound program are not listed.
With the mic plugged in, the 3DS sends all sound to the jack: unplug it to listen.

### Send to a phone

<img src="docs/send.png" width="300" alt="A QR code on the top screen, and three steps on the bottom screen">

Open a file in the gallery and press **X**. The 3DS shows a QR code; scan it with the phone's camera and tap
**Save** on the page that opens. No app is needed, but the phone must be in the same Wi-Fi (guest networks
often keep devices apart). Without a router, connect the 3DS to a phone's hotspot, set to 2.4 GHz. Several
phones can scan the same code, also at the same time; they share the speed of the 3DS's Wi-Fi.

Phones often cannot play the 3DS's AVI files, so the page turns videos into MP4 (H.264 and AAC, with the date
of recording) on the phone, while the rest is still arriving. The original can be saved, too.

**How the link is protected.** The QR code holds a random 256-bit key in the part of the address behind the
`#`, which browsers never send. The 3DS encrypts and signs the file and its name with it (ChaCha20-Poly1305);
the page checks and decrypts every piece on the phone. So others in the Wi-Fi can neither read nor change the
file, and nothing goes through the internet. Address and key are new each time, only that one file can be
fetched, nothing can be sent to the 3DS, and going back ends the link. Two limits: whoever sees the code can
use it while it is shown, and the page itself comes over plain HTTP, so an attacker who *controls* the network
(not just listens) could replace the page. Do not send private files in a Wi-Fi that you do not trust.

## Outside the app

One-time preparation: hold **SELECT** while switching the 3DS on, turn on **Enable loading external
FIRMs and modules** in the Luma menu, and save with **START**. Luma3DS 13.2 or newer is needed.

1. In Moonglass, set the mic level, open **Outside**, choose what to record and press **A** to turn it on.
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
- In the HOME Menu, which uses the mic itself, the sound quality is lower.
- A game that uses the mic keeps it; the clip then has the game's mic signal or silence.
- Do not run it together with 3DS Recorder: both use the mic chip.

For screen recordings **with game sound**, use
[3DS Recorder](https://github.com/BolgarMaxym97/3ds-recorder). It is tested on real consoles and can
record the mic as well.

To remove it, delete the app and `/luma/sysmodules/0004013000F4B502.cxi`.

## Recordings

Videos are saved next to your photos, as `DCIM/1xxNIN03/HNI_nnnn.AVI`, in the format of the 3DS Camera's
own videos: 480x240, MJPEG, 16 kHz mono sound. Open them in the **Nintendo 3DS Camera** program. A new
file starts before 10 minutes.

The date is stored the way the 3DS does it, as Exif data in the pictures (with an `ICRD` entry for
players on a PC). Clips made before 2.4 have none, and the 3DS Camera lists them under 1900. **Open the
gallery once** and it writes the date on which each was recorded into them; picture and sound stay as
they are.

Some clips do not fit that program and go to `/Moonglass` instead: 640x480, 9:16, and both screens. VLC plays all of them. To get an `.mp4` for phones and social media:

    ffmpeg -i clip.avi -c:v libx264 -crf 18 -pix_fmt yuv420p -c:a aac -b:a 160k clip.mp4

Clips from version 2.0 are in `/Moonglass` too. This makes one readable for the 3DS Camera:

    ffmpeg -i clip.avi -vf "scale=480:240:force_original_aspect_ratio=decrease,pad=480:240:-1:-1" -r 20 -t 598 -c:v mjpeg -q:v 3 -pix_fmt yuvj420p -c:a adpcm_ima_wav -ar 16000 -ac 1 HNI_0500.AVI

| Mode | Old 3DS / 2DS | New 3DS / 2DS |
| --- | --- | --- |
| App, 480x240 | 20 or 30 fps | 20 or 30 fps |
| App, 640x480 | 10 fps | 20 fps |
| App, 9:16 (272x480) | 20 fps | 20 fps |
| App, 9:16 turned (240x432) | 20 or 30 fps | 20 or 30 fps |
| App, 9:16 turned (368x640) | 10 fps | 20 fps |
| Outside, top screen or camera | 20 fps | 20 fps |
| Outside, both screens (400x480) | 10 fps | 20 fps |

These are target rates. When the console cannot keep up, a picture is repeated so that sound and
picture stay together.

## Building

With [devkitPro](https://devkitpro.org/wiki/Getting_Started) (`3ds-dev`), plus
[makerom](https://github.com/3DSGuy/Project_CTR) and, for the `.cia`,
[bannertool](https://github.com/carstene1ns/3ds-bannertool):

    make cia                            # moonglass.cia, with the outside module in it
    make -C tests && tests/host_test    # encoder and file format, on a PC
    make -C sysmod TEST=1               # the outside module with made-up screens, for an emulator

| Folder | Contents |
| --- | --- |
| `web/` | the page for the phone and its MP4 converter; `build.sh` makes `data/phone.bin` |
| `source/` | the app; `send.c` is the web server, `seal.c` its encryption; `photo.c` and `mpo.c` take the photos; `view.c` cuts, turns and unmirrors pictures; `gallery.c`, `media.c` and `jpegdec.c` are the player; `jpeg.c`, `avi.c`, `recorder.c` and `camera.c` are shared with the module |
| `sysmod/` | the module that records outside the app |
| `data/`, `meta/` | backdrop, icon, banner and CIA manifest |
| `tools/` | scripts that draw the artwork and fonts |

## Licence

MIT, see [LICENSE](LICENSE). Third-party parts are listed in [THIRD_PARTY.md](THIRD_PARTY.md).
KvC Moonglass is not affiliated with Nintendo or RØDE.
