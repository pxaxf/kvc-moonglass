# Third-party parts

| Part | Used for | Licence |
| --- | --- | --- |
| [3DS Recorder](https://github.com/BolgarMaxym97/3ds-recorder) | the outside module: `sysmod/source/mic_hw.c` is reduced from its mic code; `hw.c`, `main.c`, `moonglass.rsf` and `source/outside.c` follow its methods | MIT, text below |
| [minimp3](https://github.com/lieff/minimp3) | `source/minimp3.h`, unmodified: MP3 decoder | CC0 1.0 |
| [QR Code generator](https://github.com/nayuki/QR-Code-generator) | `source/qrcodegen.*`, unmodified | MIT |
| [minih264](https://github.com/lieff/minih264), [minimp4](https://github.com/lieff/minimp4) | in `data/phone.bin`: H.264 encoder and MP4 writer | CC0 1.0 |
| [vo-aacenc](https://github.com/mstorsjo/vo-aacenc) | in `data/phone.bin`: AAC encoder | Apache 2.0, see `web/LICENSE-vo-aacenc` and `web/NOTICE-vo-aacenc` |
| [Luma3DS](https://github.com/LumaTeam/Luma3DS) | `csvc.s`, unmodified | zlib-style, text in the file |
| [libctru](https://github.com/devkitPro/libctru) | 3DS system library, linked in | zlib |
| [newlib](https://github.com/devkitPro/newlib) (devkitPro branch) | C library, linked in | BSD-style, see its COPYING.NEWLIB |
| [devkitarm-crtls](https://github.com/devkitPro/devkitarm-crtls) | start-up code, linked in | MPL 2.0 |
| [Steveice10/buildtools](https://github.com/Steveice10/buildtools) | `meta/moonglass.rsf` is based on its template | MIT, © 2016-2020 Steveice10 |
| [IBM Plex Sans Condensed](https://github.com/IBM/plex) | the glyphs in `source/font_data.h` and the banner | SIL Open Font License 1.1, © IBM Corp. |

The meaning of the codec's mic selection bits comes from the documentation in
[libn3ds](https://github.com/profi200/libn3ds) (no code used).

Build tools, not part of the app: [makerom](https://github.com/3DSGuy/Project_CTR),
[3ds-bannertool](https://github.com/carstene1ns/3ds-bannertool).

## 3DS Recorder

MIT License

Copyright (c) 2026 BolgarMaxym97

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
