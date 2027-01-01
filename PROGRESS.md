# Progress: testable build (1 Jan 2027)

**Installed now: `startup-78e75ca93e63`.** One screen, this many players in multiplayer (ODST: Firefight), joining like anyone else:

| Game | State |
| --- | --- |
| Halo 3, Halo: Reach, Halo 4, Halo 2 Anniversary | **works**, nine players |
| Halo 3: ODST Firefight | **works**, nine players. MCC's report after the game lists eight of them |
| Halo: CE | **partly**: four players. More looks possible in classic graphics, as a [project of its own](docs/EXTRA_PLAYERS.md#halo-ce-past-four-players) |
| Halo 2 (classic) | **partly**: four players, as before; the same |

**New: Halo starts at the main menu.** No logo videos, and no title screen waiting for a button: about 7 seconds after Halo
itself starts, where it took 22 or more; 17 from pressing Play. [Where the time goes](docs/STARTUP_TIME.md) *Start at the main menu* on the Screen blade turns it off. [What it does](docs/STARTUP.md)

**Local profiles, for whoever wants one.** A name, a tag and your settings, which come along to any seat and controller. Without
one you play as a guest, as before. On the Players screen press X; in a game it's the purple blade. [How it works, what was tested](docs/PROFILES.md)

![Profiles](docs/guide/profiles.jpg)

**The Games blade.** Twelve community custom games, each started with one button, with results after the match and, if
you like, a vote on the next one. [How it works](docs/CUSTOM_GAMES.md) · [adding games, no rebuild or restart](games/README.md)

![Games](docs/guide/games.jpg)

Fixed on the way: Halo crashed as a new round began in Halo 3 with five or more players.

Limits, how it works, and how to carry it to MCC updates and other games: [`docs/EXTRA_PLAYERS.md`](docs/EXTRA_PLAYERS.md).

## Try it
Start Halo. To install a newer build, with the game closed:
```sh
cd ~/dev/alpharing-fork
cp build/xwin/WTSAPI32.dll "$HOME/.local/share/Steam/steamapps/common/Halo The Master Chief Collection/MCC/Binaries/Win64/"
```
To go back to v1.4.0 and the settings from before: `build/original-backup/restore.sh`

- **At MCC's menus:** Start + left stick click on any controller (or F4) opens the Players screen.
- **In a game:** the same buttons open your own settings, in your part of the screen only.
- **To drop in:** press any button on a spare controller, then A.

![Players](docs/guide/players.jpg)
![Personal blades](docs/guide/personal-blades.jpg)

![Screen](docs/guide/screen.jpg)

## The look
Redrawn from captures of the 2005-2008 dashboard (versions 1888 and 5766, videos `tV2bh8AqsEo` and `1P5gTvXct30`):
blades run off the top and bottom of the screen instead of floating as a card, only the open one is coloured, names sit
in tabs cut out of the silver, edges bow in toward the page, and the title and buttons have darker bands. Turning sweeps
the blade across. It's all in `src/mcc/guide/Blades.cpp`. The font is still Segoe UI; the dashboard's was its own.

## Tested in the real game (Halo 3 custom game, 2 to 9 virtual controllers)
- Any controller opens the menu, and MCC no longer reacts behind it. A plain Start still pauses.
- Joining, switching team and leaving, at the menus and mid-match. The match carries on.
- Two players in their settings at once while the others play. Look speed and buttons changed mid-match take effect.
- The warning before emptying a team.
- Drop-in, a lost controller, and a spare controller taking over that player.
- Settings survive a restart. The D-pad spawn menu and the advanced menu still open.

## The Games blade, tested (2 to 9 virtual controllers)
- All twelve games started and looked at, most from inside another match. That takes 25 to 40 seconds.
- Results against what happened, in all six multiplayer games.
- A nine-player match left alone to its end, then results, then the vote.
- Games added, broken, repaired and removed while Halo ran. A map from the wrong Halo gives a message, no crash.
- Cancelling a start.

Not tested there: people playing whole matches, downloaded maps, keyboard only, the refusal when someone is in your party.

## Not tested
- **Campaign**, in every game. I kept away from it so as not to touch checkpoints. Halo: CE's hot join, which campaign
  uses too, changed on 31 Dec: it now counts the players the game set up instead of trusting the game's number.
- Real controllers. Mine were virtual ones going through Steam.
- Side by side, keyboard and mouse for player 1, HUD changes, and Elite, from the new menus.

## Good to know
- **Drop-in is on by default**, so a solo game now also starts through AlphaRing's split screen when a controller is
  connected. If you play alone on keyboard and mouse with a controller plugged in, turn on "Player 1 on keyboard and
  mouse" (Screen blade), or turn drop-in off. In Halo CE and Halo 2 it relies on the project's experimental hot join.
- Start reaches the game when you let go of it (or after a quarter second), so it can tell a tap from the menu combo.
- If a middle player leaves mid-match, the players after them move up a seat and take over that seat's Spartan. The game
  only lets the last one go.
- Armour pieces are still in the advanced menu (F1).

## For whoever continues
- Build: `tools/build-linux.sh` (podman image already on this machine; seconds). Output: `build/xwin/WTSAPI32.dll`.
- The released v1.4.0 DLL came from upstream's `feature/MenuChange`, not the `1.4.0` tag, so that's merged in.
- New settings sit after everything else in `alpha_ring_menu.bin`, so v1.4.0 can still read the file.
- Extra players: [`docs/EXTRA_PLAYERS.md`](docs/EXTRA_PLAYERS.md).
