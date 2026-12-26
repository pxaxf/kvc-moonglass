# KvC Moonfix

One-button repair for a modded **Pokémon Ultra Moon** that crashes on a 3DS with
[Luma3DS](https://github.com/LumaTeam/Luma3DS). Not affiliated with Nintendo or Team Luma.

<img src="docs/qr.png" width="260" alt="QR code that links to moonfix.cia">

In FBI: **Remote Install**, **Scan QR Code**. Open Moonfix and press **A**.

## Mods

**L** opens the list of mods and plugins. **A** ticks a line, **START** saves, installs and switches the Plugin
Loader on. Luma3DS loads one plugin per game, so choose one of:

- **KvC Moon Mods** (`plugin/`, GPL-3.0): 43 mods, ticked in the list and on as soon as the game starts
  (`/3ds/moonfix/mods.txt`). **SELECT** in the game opens a menu to switch them.
- [Alolan CTRPluginFramework](https://github.com/biometrix76/AlolanCTRPluginFramework) by biometrix76 (GPL-3.0)
- [Multi-Pokemon Framework](https://github.com/semaj14/Multi-PokemonFramework) by semaj14 (GPL-3.0)

A red mark warns when ticked mods interfere: they change the same place in the game, react to the same button, or
one spoils the other. Your own `code.ips` in `/luma/titles` is compared too. The mods are described in
`plugin/mods.py`, which also compares them with the published codes.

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

## HeartGold

Moonfix finds HeartGold (`.nds`) on the SD card, unpacks its code in memory, looks for the places the chosen mods change and writes
a fitting Action Replay code to `/_nds/TWiLightMenu/extras/usrcheat.dat`, in a folder "KvC Moonfix". Codes for other games, and other codes
for HeartGold, stay. The first time, the old file is kept as `usrcheat_before_moonfix.dat`. The game file itself is never changed.
The same file is read by icons on the HOME Menu (nds-bootstrap forwarders). Because the places are searched for, no addresses per language are needed; a mod whose place is not found stays off.

### Switching while you play

All mods are one code, "Mod menu": a table with the original and the changed instructions of each mod, and a small program (`dsmenu/menu7.c`)
that nds-bootstrap's cheat engine runs once per picture. It writes the one or the other, so every mod can be switched at any time. Two ways:

- **Mods menu**: L + Down + SELECT, then "Mods...". nds-bootstrap has no such page, so Moonfix carries nds-bootstrap 2.9.1 with one more page
  (`dsmenu/bootstrap/mods-page.patch`, built by `.github/workflows/bootstrap.yml`). It is installed as `nds-bootstrap-nightly.nds`, and only
  HeartGold is set to use it. The normal release stays. Unticking it in Moonfix puts everything back.
- **Buttons**: hold L + R and press for half a second: Up no wild Pokemon, Down walls, Left shiny, Right catch, A one-hit knockout, B HP, X EXP, Y items,
  SELECT everything.

What is switched in the game lasts until the game is closed; the ticks in Moonfix decide how it starts.

`heartgold/mods.py` makes `heartgold/mods.h`. `tests/heartgold` runs every mod through the cheat engine of nds-bootstrap and then
the changed functions in an ARM emulator. What the functions do was learned from [pret/pokeheartgold](https://github.com/pret/pokeheartgold).

## Fast level-ups

Ultra Moon: with an EXP mod, battles give their normal experience. Three seconds after the battle the plugin gives the rest, all levels in
one step, and lists the moves of the levels passed (`plugin/levels.h`, tested by `tests/levels_test.cpp`). It writes only if everything it
reads about a Pokemon fits together. A Pokemon that evolves by level-up stops one point before the next level, because the game lets it
evolve only after a level-up in battle. The list of new moves shows type, power, accuracy, PP
and effect of the marked move on the top screen (`plugin/moves.py` makes `moves.h`, values of Ultra Sun and Ultra Moon). Species and move data: [PokeAPI](https://github.com/PokeAPI/pokeapi) (BSD 3-clause).

HeartGold: the game's own level-up routine raises all levels first and then offers the moves of each.
