# Third-party parts

| Part | Used for | Licence |
| --- | --- | --- |
| [3DS Recorder](https://github.com/BolgarMaxym97/3ds-recorder) | the method for reading screens and sound in `sysmod/source/hw.c` and `sound.c`; start-up and shutdown in `main.c`; `mooncast.rsf` and `source/service.c`; how lost sound is filled in `pc/client.cpp` | MIT, text below |
| [Luma3DS](https://github.com/LumaTeam/Luma3DS) | `csvc.s`, unmodified | zlib-style, text in the file |
| [libctru](https://github.com/devkitPro/libctru) | 3DS system library, linked in | zlib |
| [newlib](https://github.com/devkitPro/newlib) (devkitPro branch) | C library, linked in | BSD-style, see its COPYING.NEWLIB |
| [devkitarm-crtls](https://github.com/devkitPro/devkitarm-crtls) | start-up code, linked in | MPL 2.0 |
| [Steveice10/buildtools](https://github.com/Steveice10/buildtools) | `meta/mooncast.rsf` is based on its template | MIT, © 2016-2020 Steveice10 |
| [IBM Plex Sans Condensed](https://github.com/IBM/plex) | the glyphs in `source/font_data.h` and the banner | SIL Open Font License 1.1, © IBM Corp. |
| [mingw-w64](https://www.mingw-w64.org) and GCC runtime | linked into the Windows program | ZPL 2.1 and others; GPL 3 with the GCC Runtime Library Exception |

The interface, artwork and `source/service.c` come from KvC Moonglass (same author, MIT).

Build tools, not part of the programs: [makerom](https://github.com/3DSGuy/Project_CTR),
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
