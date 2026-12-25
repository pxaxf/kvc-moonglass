# KvC Moonfix

One-button repair for a modded **Pokémon Ultra Moon** that crashes on a 3DS with
[Luma3DS](https://github.com/LumaTeam/Luma3DS). Not affiliated with Nintendo or Team Luma.

<img src="docs/qr.png" width="260" alt="QR code that links to moonfix.cia">

In FBI: **Remote Install**, **Scan QR Code**. Open Moonfix and press **A**.

## Mods

**L** installs mods for Ultra Moon and switches the Plugin Loader on. Luma3DS loads one plugin per game, so
**L** switches between two:

- **KvC Moon Mods** (`plugin/`, GPL-3.0): always shiny, always critical hits, eggs hatch at once, money always
  9,999,999. All on when the game starts; **SELECT** in the game opens the menu to switch them.
- [Alolan CTRPluginFramework](https://github.com/biometrix76/AlolanCTRPluginFramework) by biometrix76 (GPL-3.0),
  unmodified: about 80 mods to choose from.

They fit **version 1.2** of the game only. Moonfix checks this and refuses on other versions, because the
wrong one crashes. The mods change your save: back it up with Checkpoint first.

## What the repair does

1. Switches off Luma3DS's Plugin Loader.
2. Renames Ultra Moon's plugins and mods, so that they are not loaded (`_off` is added to the name):
   `/luma/plugins/00040000001B5100`, `/luma/plugins/default.3gx`, `/luma/plugins/user_param.bin`,
   `/luma/titles/00040000001B5100`.
3. Writes 32 MB to the SD card, reads them back and compares. This finds a card that is failing, not
   every bad spot: H2testw or F3 on a computer test all of it.
4. If Luma3DS is older than 13.5, installs the official 13.5. The file is checked before and after
   copying, and the old one stays on the card as `/boot_before_moonfix.firm`. Skipped if the SD card
   fails its test, or if `boot.firm` is another boot loader.
5. Restarts the 3DS, which also ends background tools such as recorders.

**X** and **Y** put plugins and mods back. Nothing of yours is deleted, and Moonfix itself does not touch saves.
A log is written to `/3ds/moonfix/log.txt`.

Everything here is MIT licensed, except for the parts in [THIRD_PARTY.md](THIRD_PARTY.md).
