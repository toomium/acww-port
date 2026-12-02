# Options

Most settings are in the game's **options menu**. Open the pause menu, then
press **L** from the pockets or tap the options tab. Changes are saved to
`acww.cfg` in the game's folder:

- 3DS: `sdmc:/3ds/acww/acww.cfg`
- Switch: `sdmc:/switch/acww/acww.cfg`

You can also edit `acww.cfg` by hand on a PC. It holds one `NAME=value` per
line, and lines starting with `#` are ignored. Some settings exist **only** in
the file. They are marked *file only* below.

```ini
# example acww.cfg
ACWW_NL_CONTROLS=1
ACWW_STACK_FRUIT=1
ACWW_NO_RESETTI=1
```

On/off settings use `1` for on and `0` for off. A setting marked *restart*
takes effect the next time you start the game. All others apply at once.

## Screen

| Setting | Name in `acww.cfg` | Default | What it does |
| :--- | :--- | :--- | :--- |
| 60 fps | `ACWW_PICA_INTERP` | on (Old 3DS: off) | Draws a frame between each two of the game's own, so it runs at 60 instead of 20 fps. |
| Wide screen | `ACWW_WIDE` | on | Draws the town out to the screen's sides. *Restart.* |
| Main screen on top | `ACWW_MAIN_TOP` | off | **3DS only.** The town stays on the top screen, and the pause menu opens on the bottom one. |
| Screen layout | `ACWW_LAYOUT` | `0` | **Switch only.** How the two screens share the display, `0` to `6`. `0` is one screen. You can also press L3 to switch. |
| Resolution | `ACWW_SWITCH_SCALE` | `3` | **Switch only.** `1` to `4` times the 3DS's resolution. `3` is 720p. *Restart.* |

## Play

| Setting | Name in `acww.cfg` | Default | What it does |
| :--- | :--- | :--- | :--- |
| New Leaf controls | `ACWW_NL_CONTROLS` | off | **Y** picks up items and pulls weeds, **B** only runs, and **X** opens the pockets instead of the map. **D-pad right** takes out the next tool from your pockets. **D-pad left** puts the tool away, or takes the last one out again. |
| Stacked fruit | `ACWW_STACK_FRUIT` | off | Up to 9 of a fruit fit in one pocket slot. Villagers can buy or swap fruit from a stack. |
| Bell bags stack | `ACWW_BELL_STACK` | off | A Bell bag you pick up joins one in your pockets, from 100 to 900 Bells, then in thousands up to 99,000. |
| Shake trees with tools | `ACWW_TOOL_SHAKE` | off | Pressing A with the fishing rod, or with the net when no bug is near, shakes the tree in front of you. |

> [!WARNING]
> Stacked fruit uses item codes the original game doesn't know. A save with
> fruit stacks in it should only be played with this port.

## Style

| Setting | Name in `acww.cfg` | Default | What it does |
| :--- | :--- | :--- | :--- |
| Change my look | `ACWW_LOOK` | off | The phone upstairs in your house lets you change your skin tone, shoes and socks. |
| Transparent patterns | `ACWW_PATTERN_ALPHA` | off | Pressing L and R in the pattern editor reaches a see-through colour. |

## Town

| Setting | Name in `acww.cfg` | Default | What it does |
| :--- | :--- | :--- | :--- |
| Several items for Blathers | `ACWW_MUSEUM_BULK` | off | In Blathers' item list, press **X** to mark several items, and he takes them one after another. |
| Nook's without multiplayer | `ACWW_NOOK_SOLO` | off | Lets Nookington's open without a visitor's purchase. Also gives Nook's sale days, evening sales and spotlight items with only one resident. |
| Monkeys move in | `ACWW_MONKEYS` | off | Champ, Nana, Simon, Tammi, Monty and Elise can move in. |
| Furniture outdoors | `ACWW_OUTDOOR_FTR` | off | Furniture you drop in town stands there as itself. *Restart on 3DS.* |
| — | `ACWW_NO_RESETTI` | off | *File only.* Mr. Resetti doesn't come after you quit without saving, and the reset isn't counted. |

## Controls and sound

| Name in `acww.cfg` | Default | What it does |
| :--- | :--- | :--- |
| `ACWW_ANALOG` | `1` | `1`: walk at any angle and speed with the Circle Pad or stick. `0`: only the D-pad's eight directions. *File only.* |
| `ACWW_VOLUME` | `100` | **3DS only.** Sound volume in percent. Lower it if the speakers distort deep notes. *File only.* |
| `ACWW_MUTE` | not set | **3DS only.** Set to `1` to turn off the sound. *File only.* |

## Language

The port can show the game's text in another language. The text comes from
your own copy of the **European** version (game code `ADMP`). Only German has
been tested so far.

1. Put the European ROM in the game's folder as `lang.nds`, next to
   `game.pak`.
2. Add `ACWW_LANG=GER` to `acww.cfg`. You can use `ENG`, `FRN`, `GER`, `ITA` or
   `SPN`.

| Name in `acww.cfg` | Default | What it does |
| :--- | :--- | :--- |
| `ACWW_LANG` | not set | The language: `ENG`, `FRN`, `GER`, `ITA` or `SPN`. |
| `ACWW_LANG_ROM` | `lang.nds` in the game's folder | Where the European ROM is, if it isn't at the default path. |

## Multiplayer

You usually don't need these. Consoles on the same network find each other
by themselves. The traffic is UDP on ports 31470–31477.

| Name in `acww.cfg` | Default | What it does |
| :--- | :--- | :--- |
| `ACWW_NET_PEER` | not set | `host[:port]`: the address of the console hosting the town, if it isn't found by itself. Several addresses can be given, separated by commas. For another network, forward the host's port (31470 by default) to it. |
| `ACWW_NET_LAN` | `1` | `0`: don't search the local network, only use `ACWW_NET_PEER`. |
| `ACWW_NET_PORT` | first free | A fixed UDP port. For two emulators on one PC, set `31471` in one of them. |
| `ACWW_MAC` | from the console | `xx:xx:xx:xx:xx:xx`: how the game tells players apart. Set it in one of two emulator windows that share a console ID. |
| `ACWW_WM_LOG` | `0` | `1`: log the wireless traffic to `log.txt` once a second. `2`: log every packet. |

## Performance and debugging

These are for testing and bug reports. The defaults are the right choice for
normal play.

| Name in `acww.cfg` | Default | What it does |
| :--- | :--- | :--- |
| `ACWW_SHOW_FPS` | `0` | `1`: show the game's frames and the frames drawn per second in the top-left corner. |
| `ACWW_FRAMESKIP` | `0` | **3DS only.** `sync`: only draw when the game has a new frame (needs 60 fps off). `auto`: skip frames when the console can't keep up. |
| `ACWW_WIDE_RANGES` | `1` (Old 3DS: `0`) | With wide screen on: draw things farther out at the sides so they don't pop in. Costs an Old 3DS 2–4 fps. |
| `ACWW_3DS_SCALE` | not set | **3DS only.** `1.25`: scale the DS screens up to 320×240 when wide screen is off. |
| `ACWW_G3D_GPU` | `1` | **3DS only.** `0`: draw the game's 3D models in software instead of on the GPU, which is slower. Useful only to check a graphics bug. |
