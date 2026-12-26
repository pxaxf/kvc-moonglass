# Third-party parts

| Part | Used for | Licence |
| --- | --- | --- |
| [Luma3DS 13.5](https://github.com/LumaTeam/Luma3DS/tree/v13.5) | the official `boot.firm`, unmodified, carried inside the .cia and copied to the SD card | GPL-3.0 (with extra terms, see its LICENSE.txt); source at the link |
| [nds-bootstrap 2.9.1](https://github.com/DS-Homebrew/nds-bootstrap/tree/v2.9.1) by ahezard, RocketRobz and others | **changed**: a "Mods" page was added to the in-game menu on 26 December 2026; carried as `nds-bootstrap-nightly.nds`, installed on request | GPL-3.0; source at the link, the change in [`dsmenu/bootstrap/mods-page.patch`](https://github.com/pxaxf/kvc-moonglass/blob/moonfix/dsmenu/bootstrap/mods-page.patch) |
| [Alolan CTRPluginFramework 0.1.2](https://github.com/biometrix76/AlolanCTRPluginFramework/tree/v0.1.2) by biometrix76 | mod menu, unmodified release files, installed on request | GPL-3.0; source at the link |
| [Multi-Pokemon Framework 1.0.4](https://github.com/semaj14/Multi-PokemonFramework) by semaj14 | another mod menu, unmodified release file, installed on request; addresses in KvC Moon Mods | GPL-3.0; source at the link |
| [CTRPF-AR-CHEAT-CODES](https://github.com/JourneyOver/CTRPF-AR-CHEAT-CODES) | addresses and replacement code in KvC Moon Mods | community codes |
| [CTRPluginFramework 0.8](https://gitlab.com/thepixellizeross/ctrpluginframework) by The Pixellizer Group | linked into KvC Moon Mods | see its LICENSE |
| [libctru](https://github.com/devkitPro/libctru) | 3DS system library, linked in | zlib |
| [newlib](https://github.com/devkitPro/newlib) (devkitPro branch) | C library, linked in | BSD-style, see its COPYING.NEWLIB |
| [devkitarm-crtls](https://github.com/devkitPro/devkitarm-crtls) | start-up code, linked in | MPL 2.0 |
| [Steveice10/buildtools](https://github.com/Steveice10/buildtools) | `meta/moonfix.rsf` is based on its template | MIT, (C) 2016-2020 Steveice10 |
| [IBM Plex Sans Condensed](https://github.com/IBM/plex) | the glyphs in `source/font_data.h` and the banner | SIL Open Font License 1.1, (C) IBM Corp. |

Build tools, not part of the app: [makerom](https://github.com/3DSGuy/Project_CTR),
[3ds-bannertool](https://github.com/carstene1ns/3ds-bannertool).

- **PokeAPI** data in `plugin/dex.h`: Copyright (c) 2013-2023 Paul Hallett and PokeAPI contributors, BSD 3-clause, see `LICENSES/PokeAPI.txt`.
