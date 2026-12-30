# Progress: testable build (29 Dec 2026)

The new menus work in Halo 3 multiplayer.

**Installed now (30 Dec, evening): `nine-8021fda5de2d`**, the new menus plus the experiment with up to nine players for Halo 3 multiplayer. How to try
it, what works and how to go back to the normal build: [`docs/EIGHT_PLAYERS.md`](docs/EIGHT_PLAYERS.md).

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

## Tested in the real game (Halo 3 custom game, 2 to 4 virtual controllers)
- Any controller opens the menu, and MCC no longer reacts behind it. A plain Start still pauses.
- Joining, switching team and leaving, at the menus and mid-match. The match carries on.
- Two players in their settings at once while the others play. Look speed and buttons changed mid-match take effect.
- The warning before emptying a team.
- Drop-in, a lost controller, and a spare controller taking over that player.
- Settings survive a restart. The D-pad spawn menu and the advanced menu still open.

## Not tested
- **Campaign, and every game except Halo 3.** I kept away from campaign so as not to touch checkpoints.
- Real controllers. Mine were virtual ones going through Steam.
- Side by side, keyboard and mouse for player 1, HUD changes, and Elite, from the new menus.

## Good to know
- **Drop-in is on by default**, so a solo game now also starts through AlphaRing's split screen when a controller is
  connected. If you play alone on keyboard and mouse with a controller plugged in, turn on "Player 1 on keyboard and
  mouse" (Screen blade), or turn drop-in off. In Halo CE and Halo 2 it relies on the project's experimental hot join.
- Start reaches the game when you let go of it (or after a quarter second), so it can tell a tap from the menu combo.
- If a middle player leaves mid-match, the players after them move up a seat and take over that seat's Spartan. The game
  only lets the last one go.
- Armour pieces and player names are still in the advanced menu (F1).

## For whoever continues
- Build: `tools/build-linux.sh` (podman image already on this machine; seconds). Output: `build/xwin/WTSAPI32.dll`.
- The released v1.4.0 DLL came from upstream's `feature/MenuChange`, not the `1.4.0` tag, so that's merged in.
- New settings sit after everything else in `alpha_ring_menu.bin`, so v1.4.0 can still read the file.
- Eight players: option A works in Halo 3 ([`docs/EIGHT_PLAYERS.md`](docs/EIGHT_PLAYERS.md)). Next is reading controllers
  5 to 8 in MCC, then more than four on the Players screen. A plain `tools/build-linux.sh` leaves the experiment out.
