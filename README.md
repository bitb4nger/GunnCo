# Gunn Co.

A co-op loot shooter for the CHGame handheld, in early development. You and
your friends are product testers for a weapons company with no safety
department. The guns roll at random, and they're ridiculous.

## What's here

| Folder | What |
|---|---|
| `mockup/` | A playable mockup in one web page. Download `index.html` and open it in a browser. It's still called Gunfall, the old working title. |
| `GunfallTest/` | A speed test for a real CHGame (Rev0): six guns drawn live in 3D, a room to walk round, and three monsters. |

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

To build it, with the CHGame tools installed:

```bash
chgame --board rev0 --sketch GunfallTest build
```

## Plan

1. A solo version: random guns, loot, health and waves.
2. Two players over LoRa.
3. A third player, more monsters, rooms and bosses.
