# Gunn Co.

A loot shooter for the CHGame handheld (Rev0), for one player, or two over LoRa
radio. You're a product tester for a weapons company with no safety department.
The guns roll at random, and they're ridiculous.

| | | |
|---|---|---|
| ![Firing a legendary launcher](gifs/launcher.gif) | ![Fighting the Regional Manager and his interns with a dynamite shotgun](gifs/boss.gif) | ![Picking up two legendary shotguns](gifs/loot.gif) |
| ![A legendary shotgun with horns in Cold Storage](gifs/shotgun.gif) | ![A legendary rifle on the Night Shift](gifs/nightshift.gif) | ![Choosing an employee benefit, then a new site](gifs/benefits.gif) |


*Recorded from version 0.7 in the simulator.*

**Version 0.7.** Played on real CHGames, including two-player co-op over real
LoRa radios.

## Install it

Copy [`GunnCo/GUNNCO.CHG`](GunnCo/GUNNCO.CHG) to the `GAMES` folder of your SD
card. [`GunnCo/GunnCo.chgame`](GunnCo/GunnCo.chgame) is the same game as a cart
for sharing.

## How to play

On the title screen, A starts a solo game and B looks for a coworker.

| Button | Does |
|---|---|
| D-pad | Move and turn |
| A | Fire (hold for automatic) |
| B | Take the gun you're looking at; hold with left/right to strafe |
| SELECT | Swap between your two guns |
| START | Pause. There, SELECT shows the frame rate and B quits. |

### The job

- **Waves:** every third wave has a big monster that drops an epic or better.
  Every sixth has the Regional Manager, who drops a legendary and brings his
  interns.
- **Interns explode.** Shoot them while they're standing next to somebody else.
- **Sites:** after every third wave you pick one of three employee benefits and
  move to the next of four sites. Grab your loot first: you get about nine
  seconds.
- **Shield:** it refills when nothing has hit you for about three seconds.
- **Health:** it comes from coffee, a little after each wave, and fully when
  you're promoted.
- **Saving:** there isn't any yet. Your best wave lasts until you switch off.

## Two players

![Both players' screens in the same fight](gifs/coop.gif)

Each CHGame needs an Ebyte E220-900T22S or T22D on its expansion header, wired
as for [Vector Zone](https://github.com/bitb4nger/VectorZone):

| CHGame | E220 |
|---|---|
| TX (PA2) | RXD |
| RX (PA3) | TXD |
| GPIO1 (PC0) | M0 |
| GPIO2 (PC3) | M1 |
| GPIO3 (PA0) | AUX |
| 3V3, GND | VCC, GND |

Fit the antenna before switching on. Both need the same version of the game.
Press B on the title screen on both, and the game starts when they hear each
other.

- You each get your own guns, loot, coffee and benefits. Kills count for both.
- Monsters are half as tough again, and there are more of them.
- If you go down, your coworker gets you up by standing next to you for three
  seconds, or twice that while they're shooting. A bar on both screens shows how
  it's going. Walk off and it slips back. Clearing the wave gets you up too. If
  you're both down, it's over.

  ![One player getting the other back up, slower while shooting](gifs/revive.gif)

- Pausing pauses both. If the radio is lost for five seconds, you each carry on
  alone.

## The guns

Every name is a model of its own, with its own proportions and materials: a SNUB
is short, fat and ivory, and a LONG WORD is long, thin and black. There are 30 of
those. With all the barrels, sights, magazines and other parts, that's 13,320
gun shapes, before six body colours, five rarities and four elements.

![Eighteen guns, side on](guns.png)

A gun is one 32-bit number and a level. Its name, stats and 3D model are worked
out from those, so the same number is the same gun on every CHGame.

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

## What's in this repo

| Folder | What |
|---|---|
| `GunnCo/` | The game: the source, `GUNNCO.CHG` and `GunnCo.chgame`. |
| `GunfallTest/` | A speed test for a real CHGame, from before the game: six guns, a room and three monsters. |
| `mockup/` | The first playable mockup, in one web page. Download `index.html` and open it in a browser. |

Gunfall was the old working title.

### Building it

With the CHGame tools installed:

```bash
chgame --board rev0 --sketch GunnCo build
```

### The speed test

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

## Plan

1. Refinements from play-testing, solo and co-op.
2. More sites, textures and monsters, from a file on the SD card.
