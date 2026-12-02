# Building and development

## How it works

```
your ROM ──► web builder or `make pak` ──► game.pak on the SD card

7ucina/acww-decomp @ pinned commit ──► + patches/ ──► + ports/ ──► acww.3dsx / acww.nro
```

- The game's decompiled C and C++ code is compiled with GCC for the console's
  CPU. The decompilation is pinned in [`upstream.lock`](../upstream.lock). The
  port's changes to it are kept as patch files in
  [`patches/acww-decomp/`](../patches/acww-decomp).
- The decompilation comes with a runtime that rebuilds the DS's hardware in
  software. It is also a PC port. The console ports add their own parts beside
  it in [`ports/`](../ports): the screens are composited on the GPU, the DS's
  3D commands are handed to it, and sound, buttons, touch and the SD card are
  added.
- The code the consoles share is in `ports/common/`. That includes compositing
  the screens, the wide view, the 3D display lists, the in-between frames and
  the options menu. Each console has only its own backend in `ports/3ds/` or
  `ports/switch/`. The 3DS draws with citro3d, and the Switch with OpenGL ES.
- Over time, the ports replace the DS hardware model with code made for the
  console, and add what a DS can't do.

## Requirements

- [devkitPro](https://devkitpro.org/wiki/Getting_Started):
  - for the 3DS: the `3ds-dev` package group
  - for the Switch: `switch-dev`, `switch-sdl2` and `switch-mesa`
- Python 3.10+, Git, ninja and make
- Optional: [Azahar](https://azahar-emu.org) (3DS) or Eden (Switch) for
  testing on a PC. They don't show a console's real speed, so measure
  performance on hardware.

## Commands

```sh
python tools/bootstrap.py   # once: fetch the decompilation, apply patches/, link ports/*/overlay/ in
make game                   # 3DS:    build/upstream/build/host3ds_usa/acww.3dsx
make switch                 # Switch: build/upstream/build/hostswitch_usa/acww.nro
make pak ROM=game.nds       # the data pack from your ROM: build/game.pak (see pak-format.md)
make cia                    # HOME Menu forwarder: build/cia/acww.cia (opens the .3dsx, no game code)
make cia ROM=game.nds       # the same with the game's icon from your ROM (for you, not to share)
make pc                     # the same game code as a PC program
make test                   # tests for the tools and web builder, plus the PC build
make check ROM=game.nds     # regression test on the PC build (run make check-baseline first)
```

A build you made yourself goes on the SD card like a release: the program and
`game.pak` in `sdmc:/3ds/acww/` or `sdmc:/switch/acww/`. Without a `game.pak`,
the port reads the ROM itself from `game.nds` in the same folder.

`make game NINJAFLAGS=-j16` passes options to ninja.
`python tools/bootstrap.py --clean` builds `build/upstream` again from scratch.
The runtime and its debug options are described in
`build/upstream/docs/host.md`. The options for players are listed in
[options.md](options.md).

## Repository layout

```
ports/common/      code shared by the console ports (overlay/: at its path in the source tree)
ports/3ds/         3DS-only code (overlay/ as above; cia/: the HOME Menu forwarder)
ports/switch/      Switch-only code (overlay/ as above)
patches/           changes applied on top of the decompilation, numbered
tools/             bootstrap, data pack, site build, tests
web/               the web builder (GitHub Pages, built by tools/build_site.py)
docs/              player docs, the pak format, release notes
upstream.lock      the exact 7ucina/acww-decomp commit the port builds against
build/             everything fetched and built; never committed
```

CI builds and tests everything on every push. It uploads builds only as files
of a release.

> [!CAUTION]
> Never commit a ROM, an extracted asset, a save or a build of the game. The
> `.gitignore` blocks the common cases, but check `git status` before every
> commit.

See [CONTRIBUTING.md](../CONTRIBUTING.md) for how changes are made, patched and
tested.
