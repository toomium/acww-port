<h1 align="center">acww-port</h1>

<p align="center">
  <strong>Animal Crossing: Wild World, running natively on the Nintendo 3DS and Nintendo Switch.</strong>
</p>

<p align="center">
  <a href="https://github.com/toomium/acww-port/actions/workflows/build.yml"><img src="https://img.shields.io/github/actions/workflow/status/toomium/acww-port/build.yml?branch=main&amp;style=for-the-badge&amp;label=Build&amp;logo=github" alt="Build status"></a>
  <a href="https://github.com/toomium/acww-port/releases/latest"><img src="https://img.shields.io/github/v/release/toomium/acww-port?style=for-the-badge&amp;label=Release" alt="Latest release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPL--3.0-4B5563?style=for-the-badge" alt="GPL-3.0 licence"></a>
</p>

<p align="center">
  <a href="#features">Features</a> ·
  <a href="#installation">Installation</a> ·
  <a href="#controls">Controls</a> ·
  <a href="docs/options.md">Options</a> ·
  <a href="#visiting-another-town">Multiplayer</a> ·
  <a href="#troubleshooting">Troubleshooting</a> ·
  <a href="docs/building.md">Building</a>
</p>

---

acww-port is a port of the game built from the
[acww-decomp](https://github.com/7ucina/acww-decomp) decompilation. It is **not
an emulator**: the game's own code is compiled for the console and runs there
directly. The DS hardware the game expects is rebuilt with the console's own
graphics, sound and SD card.

> [!IMPORTANT]
> **No game files are included.** You need your own copy of the game. The
> [web builder](https://toomium.github.io/acww-port/) turns it into the files
> the port needs. This runs in your browser, and your ROM is never uploaded.
> Don't share the files it makes, because they contain the game's data.

## Features

- **Widescreen.** The town fills the 3DS's full 400×240 screen, or 16:9 on the
  Switch, and the interface moves to the edges.
- **60 fps.** The port draws extra frames between the game's own, which run at
  20 fps.
- **Analog movement.** Walk in any direction and at any speed with the Circle
  Pad or the left stick.
- **In-game options menu.** A new tab in the pause menu. See the
  [list of options](docs/options.md).
- **Switch: one-screen layout.** The town fills the TV in 720p, and the touch
  screen appears as a panel when it's needed. Six other layouts are available.
- **3DS: town on the top screen.** Optional. You can play on the top screen
  instead of the bottom one.
- **Optional extras, all off by default:**
  - New Leaf–style controls
  - stacking fruit and Bell bags
  - shaking trees with tools
  - furniture outdoors
  - donating several items to Blathers at once
  - the monkey villagers
  - changing your look
  - transparent pattern colours
  - no Mr. Resetti

  Most of these are adapted from [AC:WW+](https://github.com/migueliranzo/acww-plus).
- **Multiplayer.** You can visit another town over Wi-Fi, even between a 3DS and
  a Switch.
- **Other languages.** English, French, German, Italian and Spanish text are
  available from a European copy of the game.

## Status

| Platform | State |
| :--- | :--- |
| **New 3DS / New 2DS XL** | ✅ Fully playable, 60 fps in most places |
| **Old 3DS / 2DS** | 🟡 Playable, but below full speed (about 43–49 of 60 fps). Work in progress |
| **Switch** (Atmosphère) | ✅ Fully playable at 60 fps, docked or handheld |
| **Emulators** (Azahar, Eden) | ✅ Work, but don't judge performance by them |

Work in progress: Old 3DS speed, and testing the languages other than German.
On the wishlist: stereoscopic 3D. Nintendo Wi-Fi Connection is not supported,
because its servers are gone.

## Installation

### What you need

- **A console with custom firmware:**
  - 3DS with Luma3DS and the Homebrew Launcher ([guide](https://3ds.hacks.guide))
  - Switch with Atmosphère and the Homebrew Menu ([guide](https://switch.hacks.guide))
- **Your own dump of Animal Crossing: Wild World (USA, Rev 1).** Game code
  `ADME`, SHA-1 `77fde3e30e1e6068395d1f96ea63be569b61c351`. The web builder
  checks the dump for you.
- **3DS only, for sound:** your console's DSP firmware at
  `sd:/3ds/dspfirm.cdc`. Dump it with
  [DSP1](https://github.com/zoogie/DSP1). Without it, the game runs silently.

### Steps

1. Open the **[web builder](https://toomium.github.io/acww-port/)**.
2. Pick your ROM and your console, then press **Build**. You get a ZIP file.
3. Unpack the ZIP onto the root of your SD card.
4. Start the game:
   - **3DS:** open **acww** in the Homebrew Launcher. You can also install the
     optional `cias/acww.cia` with FBI to get an icon on the HOME Menu. Its
     banner is still a placeholder.
   - **Switch:** open **acww** in the Homebrew Menu.

Your SD card should then look like this (the Switch uses `sdmc:/switch/acww/`
and `acww.nro`):

```
sdmc:/3ds/acww/
├── acww.3dsx   the program
├── game.pak    your game's data, made by the web builder
├── game.sav    your save, created on first start
├── acww.cfg    your settings, created by the options menu
└── log.txt     a log for bug reports (the previous one is kept as log.prev.txt)
```

**Updating:** replace only `acww.3dsx` or `acww.nro` with the one from the
[latest release](https://github.com/toomium/acww-port/releases/latest). Keep
your save, settings and `game.pak`. The HOME Menu icon doesn't need to be
installed again.

## Controls

The buttons and the touch screen work as on the DS. The Circle Pad or the left
stick lets you walk at any angle. The Switch has a few extra buttons:

| Switch | Action |
| :--- | :--- |
| Left stick click (L3) | Switch to the next screen layout |
| Right stick click (R3) | Show or hide the touch screen (one-screen layout) |
| Right stick + ZR | Move a pointer and tap with it (for docked play) |
| Touch screen | Handheld: tap where the DS's touch screen is shown |

**Options menu:** pause, then press **L** from the pockets or tap the options
tab. Settings are saved to `acww.cfg`. That file also has a few settings that
aren't in the menu. See **[docs/options.md](docs/options.md)**.

## Visiting another town

The DS's local wireless play now runs over Wi-Fi. This includes the gate,
where you invite a friend or visit their town.

1. Connect both consoles to the **same network**.
2. Make sure both run the **same version** of the port.
3. Use the gate as on the DS. Like on the DS, it only opens after you finish
   Nook's part-time job.

The consoles find each other by themselves. A 3DS and a Switch can play
together. For playing across different networks, see the
[network options](docs/options.md#multiplayer).

If the connection drops, the game resets as on the DS. Here that closes the
program, and your save is written first.

## Troubleshooting

| Problem | What to do |
| :--- | :--- |
| No sound on 3DS | `sd:/3ds/dspfirm.cdc` is missing. See [What you need](#what-you-need). |
| Slow on an Old 3DS | This is expected for now. 60 fps is already off by default there. |
| The web builder rejects the ROM | Only the USA Rev 1 dump (`ADME`) works. Check the SHA-1 above. |
| Something else | [Open an issue](https://github.com/toomium/acww-port/issues), say which console or emulator you use, and attach `log.txt` from the game's folder. |

## For developers

- **[docs/building.md](docs/building.md)** explains how the port works, how to
  build it and how the repository is laid out.
- **[CONTRIBUTING.md](CONTRIBUTING.md)** explains how changes are made and
  tested.
- **[AI_DISCLOSURE.md](AI_DISCLOSURE.md)** explains how AI assistance is used.

## Credits and legal

- [acww-decomp](https://github.com/7ucina/acww-decomp) by Lucina and
  contributors: the decompilation and the PC port this is built on.
- [AC:WW+](https://github.com/migueliranzo/acww-plus): the enhancements
  offered as options.
- [pokeplatinum-3ds](https://github.com/GabeSud0/pokeplatinum-3ds): the model
  for this repository's layout.
- devkitPro's libctru and citro3d (3DS), and libnx, SDL2 and Mesa (Switch).

This project's own code is licensed under the [GPL-3.0](LICENSE). That covers
neither the game nor the decompilation. See [NOTICE.md](NOTICE.md).

This is an unofficial fan project, not affiliated with or endorsed by Nintendo.
Animal Crossing is a trademark of Nintendo.
