# Gunn Co.

A loot shooter for the CHGame handheld (Rev0). You're a product tester for a
weapons company with no safety department. The guns roll at random, and
they're ridiculous.

| | | |
|---|---|---|
| ![Firing a legendary launcher](gifs/launcher.gif) | ![Fighting the Regional Manager and his interns](gifs/boss.gif) | ![Picking up two legendary shotguns](gifs/loot.gif) |
| ![A legendary shotgun with horns in Cold Storage](gifs/shotgun.gif) | ![A legendary rifle on the Night Shift](gifs/nightshift.gif) | ![Choosing an employee benefit, then a new site](gifs/benefits.gif) |

*Recorded from version 0.3 in the simulator.*

This is version 0.4, a solo demo.

## What's here

| Folder | What |
|---|---|
| `mockup/` | A playable mockup in one web page. Download `index.html` and open it in a browser. It's still called Gunfall, the old working title. |
| `GunnCo/` | **The game.** `GUNNCO.CHG` is ready for the SD card; `GunnCo.chgame` is the shareable cart. |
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

Monsters come in waves. Every third wave has a big one that drops an epic or
better, and every sixth has the Regional Manager, who drops a legendary and
brings his interns. Interns explode, so shoot them while they're standing next
to somebody else.

After every third wave you pick one of three employee benefits and move to the
next of four sites. Grab your loot first: you get about nine seconds.

Your shield refills when nothing has hit you for about three seconds. Health
comes from coffee, a little after each wave, and fully when you're promoted. A gun is one 32-bit number and a level: its name, stats and 3D
model are worked out from those, so the same number is the same gun on every
CHGame.

Your best wave lasts until you switch off;
nothing is saved to the console or the card yet.

### Guns

There are 1,060 gun shapes, in six body colours, with five rarities and four
elements on top. Here are twelve of them.

![Snipers, launchers, pistols and shotguns, side on](guns.png)

### Legendaries

About one gun in 40 is legendary, and each of the six kinds has its own part, so
you can tell what it does on sight.

![TWINS, THIRSTY, GOSSIP, TANTRUM, REFUND and BULLY](legendaries.png)

| Name starts with | It has | It does |
|---|---|---|
| TWINS | A second barrel | Splits every shot in two |
| THIRSTY | A red flask | Kills heal you |
| GOSSIP | An ear trumpet | Hits spread to others |
| TANTRUM | Dynamite | Kills explode |
| REFUND | A wad of cash | Kills refill the magazine |
| BULLY | Horns | Double damage to anything unhurt |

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

1. A solo game. **Playable, being tuned.**
2. More monsters, guns and sites.
3. Co-op over LoRa. **On hold for now.**
