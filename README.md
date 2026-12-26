# Gunn Co.

A loot shooter for the CHGame handheld (Rev0), for one player, or two over LoRa
radio. You're a product tester for a weapons company with no safety department.
The guns roll at random, and they're ridiculous.

| | | |
|---|---|---|
| ![Firing a legendary launcher](gifs/launcher.gif) | ![Fighting the Regional Manager and his interns](gifs/boss.gif) | ![Picking up two legendary shotguns](gifs/loot.gif) |
| ![A legendary shotgun with horns in Cold Storage](gifs/shotgun.gif) | ![A legendary rifle on the Night Shift](gifs/nightshift.gif) | ![Choosing an employee benefit, then a new site](gifs/benefits.gif) |


*Recorded from version 0.3 in the simulator. The guns have more parts now.*

**Version 0.6.** Solo has been played on a real CHGame. Two players works in the
simulator, with a pretend radio; it hasn't been confirmed on real radios yet.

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
- If you go down, your coworker can get you up by standing next to you for
  three seconds. Clearing the wave does it too. If you're both down, it's over.
- Pausing pauses both. If the radio is lost for five seconds, you each carry on
  alone.

## The guns

There are 2,664 gun shapes, in six body colours, with five rarities and four
elements on top. Here are twelve of them.

![Twelve guns, side on](guns.png)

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

1. Refine the solo game from play-testing.
2. Test two players on real radios.
3. More sites, textures and monsters, from a file on the SD card.
