# Community custom games with one button

**Built** (1 Jan 2027), as option A below: the Games blade. To add a game: [`games/README.md`](../games/README.md).

![The Games blade](guide/games.jpg)

## Using it
Start + left stick click, then RB to **Games**. In a match: the same buttons, *All players*, then RB.

- **A** starts the game. In a running match it asks once more, because that match ends.
- **X** lets everyone vote now: up to four games, each player with their own controller. It ends when all have voted or after
  30 seconds. A tie is drawn by lot.
- **Y** turns on a vote after every game. It's off at first, and remembered.
- After a match our **results** appear by themselves: places, scores, kills, assists, deaths, teams. From there A goes
  on to the next game (or the vote), X plays the same again.

![The vote](guide/vote.jpg)
![Results](guide/results.jpg)

## The twelve it comes with
All are files MCC has on disk already; only the small `.json` files in [`games/`](../games) are ours.

| Halo | Games | Players |
| --- | --- | --- |
| Reach | Jump Rope, Speed Halo, Crash-Up Derby, RUN, Hockey | up to nine |
| Halo 3 | Grifball, Dodgeball, Sumo, Zombies on Ice | up to nine |
| Halo 2 Anniversary | Jurassic Race | up to nine |
| Halo: CE | Blood Gulch Race | up to four |
| Halo 2 | Rocketball | up to four |

Zombie Maze isn't there: it isn't in MCC's files.

**Files in MCC's folder:** only `alpha_ring/games/`. Delete that folder to remove them all.

## For whoever continues
- `src/mcc/games`: `Catalog.cpp` the folder, `Launch.cpp` the start, `Results.cpp` the results. The menu is
  `src/mcc/guide/GamesPage.cpp`.
- **When to start.** After a match MCC loads all its games again, one by one. A match started before the last is ready
  runs with a black picture. That a DLL is loaded doesn't mean it's ready; MCC's own answer does (`0x1E4C90` on the list at
  `0x4000BC0`: is anything still queued or being worked on).
- **Results.** Every game hands MCC's host object the same block as a match ends (slot `0x30`): 16 players of `0x1C8` bytes from
  `+0x20` (`+0` there is one, `+8` id, `+0x2C` team, `+0x30` place, `+0x34` score), then statistics of `0x5448` bytes from `+0x1CA0`
  (`+0x64` kills, `+0x68` assists, `+0x6C` deaths). Halo 2 gives everyone their own number as a team in matches without teams.
  Halo: CE leaves out players without an Xbox id, so they get their stand-in id while it writes
  (`src/mcc/module/entry/halo1/results.cpp`).
- **After an MCC update** the functions are looked up by pattern. If one isn't found, the blade says this version isn't known
  yet and the rest of AlphaRing goes on.
- **Local only:** it doesn't start when someone else is in the party. EAC stays off, as for all of AlphaRing.

---

# The options it was chosen from

31 Dec 2026, from an experiment on the branch `lab/games`.

**Recommended: option A.** It works in all six multiplayer games, from the main menu or from inside another match.

![Jump Rope, started from the main menu](games/jump-rope.jpg)

## The options

| | A. The mod starts the match | B. The mod swaps files as a lobby match starts | C. The mod installs, you pick |
| --- | --- | --- | --- |
| Presses | one, in our menu | open the game's lobby, start any match | find and pick map and mode in Halo's lists |
| Sets map, mode, all rules inside the mode | yes | yes | yes, if you pick right |
| From inside another match | yes | no | no |
| Files added to MCC's folders | none | none | two per game |
| Halo's results screen after the match | no (ours instead) | probably | yes |
| Tried | yes | once, Jump Rope | no |
| Work left | the menu, the list, checks | the same, and it's a worse result | the same minus the start |

A contains B: the same few lines put the files in. B is what's left if an MCC update breaks A's start, and C if it breaks both.

## How A works
- Every game's DLL has `CreateDataAccess`. What it returns unpacks a `.mvar` (slot 1) or a mode's `.bin` (slot 4), and
  that object writes itself into the block a match is started with (its own slot 7). The slots are the same in Halo 2, 3,
  ODST, Reach, 4 and Halo 2 Anniversary; Halo: CE's modes went through slot 4 too. So nothing has to be known about the
  file formats.
- MCC starts every game with one function, `0x1EF2B8` (`this` is `CGameGlobal`), taking a block of `0x2BF58` bytes: the
  game's number, `+0x14` the kind (2: custom game) and the match data at `+0x18`. `0x1E6330` empties one, `0x46BCC4` fills in
  who is playing. The rest is a handful of fields; see `src/mcc/module/entry/lab_games.cpp` on the branch.
- Halo: CE and Halo 2 have no map files. Their maps go by number (`0x207DA44` turns a number into a name).
- It has to run in MCC's own tick (`0x1F95F8`), and after a match only once MCC has loaded *all* the games' DLLs again,
  Reach last. Started earlier, Halo 3 and Halo 2 Anniversary ran with a black screen.

## What was tried
All with virtual controllers, at 4K.

| | |
| --- | --- |
| Reach | Jump Rope, Speed Halo, Run. Humans and zombies shared out by the mode |
| Halo 3, Halo 4 | Grifball. Two teams, hammers and swords, the ball marked |
| Halo 2 Anniversary | quad-bike race, two teams, a driver and a gunner each |
| Halo: CE | Race on Blood Gulch |
| Halo 2 | Rocketball on Coagulation |
| Six in a row, straight from one into the next | right each time. About 9 s from the main menu, 25 to 28 s from another match |
| Nine players | Speed Halo 32 fps at its crowded start, Grifball 75 fps |
| A whole match of Jump Rope, left alone | rounds turned over, sides swapped, and it ended at the main menu by itself |
| Halo's own pause menu | shows the game's name and description (Reach, CE, Halo 2 looked at) |
| Something wrong (game not loaded yet) | Halo says "Missing content"; cancel, and all goes on |

![Grifball with nine](games/grifball-nine.jpg)

**Not tried:** files downloaded from elsewhere (these came with MCC, though most were made by the community), real
controllers, people actually playing them. No files were added to MCC's folders.

## What can be set
- **By the files:** the Forge map on its base map, and the mode with its rules: traits, weapons, scores, rounds, time.
- **By the mod already:** who plays, on which team.
- **Not found out:** changing one rule on top of a mode. It would need each game's own layout. Better: a mode file that has
  it right. So the combination file needs no list of rules.
- **For people:** house rules and number of players. The menu shows those.

## Where the games come from
- **MCC's own files.** Jump Rope, Speed Halo, Crash-Up Derby, Run (Reach), 78 Grifball maps across four games, races, dodgeball,
  sumo, hockey, HaloBall, Pinball Machine, infection maps. `Data/careerdb/findgamehopperdb-v4.xml` lists 1,865 map and
  mode pairs put together by the makers of MCC. Names and authors are in the files.
- **HaloCache** for the rest. Its terms (read 31 Dec 2026): personal use; no bots without permission; no passing files on; the
  makers own their work. It has an API for apps, with a key for each signed-in user. So: a key of Robert's own, or
  downloads by hand into a folder.
- **Zombie Maze** isn't in MCC's files, and a web search didn't find that exact one.
- This repo holds only the list (names, makers, links, fingerprints), never other people's maps.

## Risks
- **MCC updates.** Three functions and a few fields of MCC's exe, to be found by pattern like the rest. If one is missing, the
  button is off and B or C remains.
- **Playing online.** Local only: refused when anyone else is in the party. EAC stays off, as for all of AlphaRing.
- **Halo's results screen** doesn't appear. The game's own scoreboard still does.
- **Heavy maps** with nine players.
- **Wrong versions** of well-known games: the fingerprint fixes one.
