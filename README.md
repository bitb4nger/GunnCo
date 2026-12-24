# Gunn Co.

A co-op loot shooter for the CHGame handheld, in early development. You and
your friends are product testers for a weapons company with no safety
department. The guns roll at random, and they're ridiculous.

## What's here

| Folder | What |
|---|---|
| `mockup/` | A playable mockup in one web page. Download `index.html` and open it in a browser. It's still called Gunfall, the old working title. |
| `GunnCo/` | **The game**, solo for now, for a CHGame Rev0. `GUNNCO.CHG` is ready for the SD card; `GunnCo.chgame` is the shareable cart. |
| `GunfallTest/` | A speed test for a real CHGame (Rev0): six guns drawn live in 3D, a room to walk round, and three monsters. |

## Playing it

Copy `GunnCo/GUNNCO.CHG` to the `GAMES` folder of your SD card.

| Button | Does |
|---|---|
| D-pad | Move and turn |
| A | Fire (hold for automatic) |
| B | Take the gun you're looking at; hold with left/right to strafe |
| SELECT | Swap between your two guns |
| START | Pause. There, SELECT shows the frame rate and B quits. |

Monsters come in waves, with a big one every third wave that always drops an
epic or better. Your shield refills when nothing has hit you for about three
seconds; health comes back a little after each wave, and fully when you're
promoted. A gun is one 32-bit number and a level: its name, stats and 3D
model are worked out from those, so the same number is the same gun on every
CHGame. Nothing is saved yet.

## The speed test

Copy `GunfallTest/GUNFALL.CHG` to the `GAMES` folder of your SD card. It
shows up as GUNFALL SPEED TEST.

| Button | Does |
|---|---|
| D-pad | Move and turn |
| A | Fire (hold for automatic) |
| B + left/right | Strafe |
| SELECT | Next gun |
| START | Gun off, then monsters off, then everything back on |

The numbers at the bottom are the frame rate and what each part of a frame
costs, in milliseconds. On a Rev0 it stays above 30 frames a second; single
frames dip to 40 ms with the launcher.

To build the game (or `GunfallTest`), with the CHGame tools installed:

```bash
chgame --board rev0 --sketch GunnCo build
```

## Plan

1. A solo version: random guns, loot, health and waves. **Playable, being tuned.**
2. Two players over LoRa.
3. A third player, more monsters, rooms and bosses.
