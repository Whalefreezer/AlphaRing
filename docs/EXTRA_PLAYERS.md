# Up to nine players

Up to nine people on one screen, each with their own controller. Players 5 to 9 are real players: own body, controls,
look settings, arms, HUD, hearing, rumble, score. The first four are the game's own.

| Multiplayer of | Players | |
| --- | --- | --- |
| Halo 3 | 9 | |
| Halo: Reach | 9 | |
| Halo 4 | 9 | player 9 has no ears of their own: the game's sound engine takes eight |
| Halo 2 Anniversary | 9 | as Halo 4 |
| Halo 3: ODST, Firefight | 9 | story missions are left alone. More under [limits](#limits) |
| Halo: CE | 4 | another engine, see [below](#halo-ce-past-four-players). The last player can leave during a match |
| Halo 2 (classic) | 4 | the same. Nobody can leave during a match, only join |

![Nine views](extra/nine-views.jpg)

## Playing
- Join as anyone does: at MCC's menus, or during a match, a spare controller shows "press A to drop in".
- **Start + left stick click** opens your own settings, in your part of the screen; hold X there to leave.
- Controllers must go through Steam (Steam Input on for MCC), as for the first four. Steam numbers them in the order they
  are first used, not plugged in. If *several* drop out at once, each player may come back as somebody else: wake them in
  player order.

### Limits
- Multiplayer of the first four games above, and ODST's Firefight. In a campaign or another game, players 5 to 9 wait; the first four play.
- Halo 3: players 8 and 9 see their own muzzle flash slightly beside the gun (the eighth bit below).
- Players 5 to 9 can't pause with Start, and join again after each start of MCC. Their settings are kept.
- Halo 3: wind and other background sound follows players 1 to 4.
- When somebody in the middle leaves, everyone after them moves up a seat and takes over that seat's Spartan and score.
- Halo 2 Anniversary: the grenade counter is cut off at the top of small views. So it is with the game's own four.
- Halo 2 Anniversary asks a player killed by a teammate whether to boot them. The X that says yes takes everybody on
  this machine along, by its own words; press B.
- ODST: Firefight has eight starting places. The ninth player comes in once somebody has stepped away from theirs.
- ODST: MCC's report after the game has eight rows, so one of nine players is missing from it. Their points are on their
  own HUD.
- ODST: players 5 to 9 see their own muzzle flash the way others see it, and new armour shows with their next body.
- ODST: the team's lives are shared as always. Joining doesn't use one up; leaving and coming back doesn't win one.
- Not tested: real controllers beyond the first four, objective modes, Forge, loadouts, bots, many vehicles; Firefight
  outside ODST; in ODST a whole round or set, and the types other than Classic, Fiestafight and Floodfight.

### Frame rate
With nine players in a fight, 31 Dec 2026, 4K: Reach and Halo 4 hold 60, Halo 2 Anniversary 50 to 60, Halo 3 90 to 100
(no vsync). ODST, which stops at 60: 57 to 60 in Floodfight, but 40 to 46 in Fiestafight on Lost Platoon and at times on
Crater by day. Halo 3 by number of players, a day earlier on another map:

High Ground, 4K, RTX 3080 and 5800X3D, no frame limit, measured on 30 Dec 2026 before the code was tidied. The game's own
vsync caps it at the TV's 60, which nine players held through a 200 second fight afterwards.

| Players | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Frames a second | 120 | 120 | 108 | 90 | 80 | 73 | 68 |

The game's drawing thread is the limit, not the graphics card.

## How it works
Halo 3 keeps what belongs to a local player ("user" 0 to 3) in blocks of four, built into its memory layout; hundreds of
functions compute with that, so it can't be raised. Instead there are **banks**: more copies of those blocks. For each
bank the mod puts the copy in place of the game's own blocks, runs the game's own functions, and swaps back.

The game's state exists twice, for the thread that runs the game and the thread that draws. Each has its own copy to
swap, and a tag handed along with the state says which bank data belongs to the frame being drawn.

| Code | What it does |
| --- | --- |
| `src/mcc/splitscreen/Seats.h`, `Join.cpp` | who sits where, on which controller; nothing about any game |
| `src/mcc/splitscreen/Extra.*` | the bridge: seats 5 to 9 as a game module sees them (controller, settings, rumble) |
| `src/input/SteamPads.*` | controllers 5 and up; XInput stops at four |
| `src/mcc/module/entry/blam/extra/` | what the five games share, a file per job. **Start with the comment on top of `Extra.h`** |
| `src/mcc/module/entry/{halo3,halo3odst,haloreach}/extra/` | what differs in Halo 3, ODST and Reach, and their addresses |
| `src/mcc/module/entry/blam/extra4/` | the same for Halo 4 and Halo 2 Anniversary at once: `AT(X)` is the game's own `OFFSET_<GAME>_X` |
| `src/mcc/module/entry/{halo4,groundhog}/extra/Extra.h` | sizes and places in each of those two ("groundhog" is Halo 2 Anniversary MP) |

### Things that cost a day each
- **Don't hook small functions.** The game's compiler knows which registers they leave alone and keeps values there; a
  hook doesn't leave them alone. It crashes later, somewhere else. Hook a caller, or lend the values it reads.
- Some blocks exist only on one thread (rumble: the game's; exposure: the drawing one). A null slot is skipped.
- A leaving player goes through the game's own "player left" function, and comes back through its "player is back". Just
  clearing their machine leaves a body standing in the match.
- "For whose eyes" an effect is drawn is a **signed byte**, a bit per user. Users 0 to 3 and three extra players fit. The
  eighth bit also means "third person", so players 8 and 9 go without.
- The game skips what was hidden in a view's last frames, and measures its brightness, per view number. Extra views need
  memory of their own, or things blink for player 1.
- Proton reports a trigger that hasn't moved since its controller came back as INT_MIN. That's released, not pulled.

- The game tells its systems when an object is deleted. Banks have to be told too (`Gone.inl`), or a dead player's camera
  follows a body that's gone, and the game crashes in the next fight.
- A game's DLL is unloaded when a match ends. Whatever was kept that points into it goes then (`Forget` in `Views.inl`),
  or the *second* match crashes. Always test two in a row.
- And a *third*: the DLL may load again at the address it had. Don't remember "already done" by address; look at the data.
- Skipping a shader constant because its contents didn't change is only right if the buffer behind it is the same one too
  (`Constants.inl`). ODST's hands flickered.
- ODST scores players in a table of eight. The ninth's first death crashed the game (`halo3odst/extra/Score.cpp`).
- ODST marks who joined after the start and never gives them a body (`halo3odst/extra/Players.cpp`).

## When MCC is updated
1. Start it. An unknown build makes AlphaRing look its addresses up by pattern. If one of the extra players' isn't found,
   all of `extra/` stays off and the first four play as before. The log (`alpha_ring_info.log`) says what's missing.
2. For a proper update: put the new values in a new `lib/game/inc/<version>/offset_halo3.h`, then
   ```sh
   python tools/offsets/gen_patterns.py --module halo3   # writes patterns_halo3.inc; don't edit that by hand
   python tools/offsets/check_gates.py                   # every offset used is in its file's EntryFeature
   python tools/offsets/perturb.py --module halo3        # fakes an update: found where it moved, or not at all
   ```
   (`perturb.py` runs `offset_test.exe`: build it with `TARGET=offset_test tools/build-linux.sh`, run it with Wine.)
3. **Patterns only find addresses.** Block sizes and positions inside them (the `k...` constants and `Slot...` in
   `Extra.h` and on top of each file) can change without being noticed. If the game's functions moved but players 5 to 9
   misbehave, look there first.

On 31 Dec 2026 every address of all five games was found again in a faked update, except the few it broke on purpose.

## Halo: CE past four players
Looked into on 31 Dec 2026, nothing built. Verdict: **possible in classic graphics, but a project like Halo 3 was the first
time, not a port like ODST.** Anniversary graphics should stay at four.

Four play today, joining like anywhere else: the game sets up all four but counts one, so its count is held at the number
of players (`halo1/hotjoin.cpp`).

**In its favour**
- A match has room for 16 players (the table made at `0xACF1F0`), so extra bodies need no more room.
- The function that divides the screen (`0xAC4108`) works out a grid for any number; nine gives 3 by 3.
- All views go through one function (`0xAC47C0`), so there's one place to run again for more views.
- Four players on this machine left the processor mostly idle: the two busiest threads were at 12% each.

**In the way**
1. *Four of everything, in fixed memory.* The local players' record (`0x2EA2D90`, used by 178 functions), directors,
   cameras, windows, fields of view, first-person weapon, arms and the bones of both are arrays of four, with other data
   right behind. Those are the known ones; HUD, controls, rumble, sound and effects have more, still to be found. Halo 3
   keeps such data in named parts of one game state; here each array is a plain global variable without a name.
2. *One copy, two threads.* One thread runs the game, another draws. Halo 3 has a copy of its state for each; CE has one,
   and hands over to the drawing one. In a 12 second measurement both ran at once 0.7% of the time (1.7% by chance), so
   something mostly keeps them apart, but not wholly. Swapping in a bank while the other thread reads would crash or flicker
   now and then. What guards what has to be settled first.
3. *Two renderers.* The classic one draws a list of views. Anniversary's (Saber's) is built for exactly two; four works
   by drawing two players on one frame and two on the next (`halo1/anniversary.cpp`). Nine would leave each player a new
   picture every fifth frame.

**Route:** (1) list every array of four and which thread uses it; (2) settle the hand-over between the threads;
(3) five to nine views, all of player 1, classic only: go on or stop here; (4) bodies and controls; (5) arms, HUD, sound,
rumble, effects; (6) leaving, second and third match, long fights. Multiplayer only, as elsewhere.

**Size:** Halo 3's part and the shared code come to some 1,800 lines, ODST's to 800. CE needs its own version of nearly
all of it, and steps 1 and 2 before the first visible result. The biggest unknown is step 2.

**What the tools give:** seats, menus, controllers, settings, the idea of banks, `game.py` (reads CE's code), the pattern
and gate checks, the test build and its virtual controllers. What they don't: `state.py` and `kin.py`, which made ODST
quick, compare a game with a finished relative, and CE has none here. A search for arrays of four would have to be written.

## Halo 2 (classic)
Also an older engine with its players in global variables. Four play. Not looked into further.

## Another game
The seats, menus, controllers and settings are ready; a game's part is what `extra/` is for the five. ODST was done this
way from Halo 3, whose engine it has:

1. `python tools/re/state.py halo3 odst` names each part of both games' state side by side: the per-user blocks.
2. `python tools/re/kin.py halo3 odst --named` says where each known address of Halo 3 is in the other, and how sure it is.
   `align.py` finds the places inside functions, and `align.py ... --changed-all` the sizes that changed. `game.py` shows a
   function with everything known written beside it. They guess; look at both before using one.
3. Copy the nearest game's `extra/`, put in the new numbers, and tell the seats the game hosts them (`Extra::Host()`).
   Views first, then bodies and control, arms, HUD, effects, sound, rumble; each shows whether to go on.
4. Add the game to `SignsIn` (`src/mcc/splitscreen/Splitscreen.cpp`), or nobody can drop in during a match.

## Testing without nine people
`-DALPHARING_TEST=ON` builds a DLL that takes controllers from a file (`src/input/TestPads.h`) and reports where each
player looks and which motors run:
`BUILD=build/test-xwin CMAKE_ARGS=-DALPHARING_TEST=ON tools/build-linux.sh`. The normal build has none of it.

Checked that way, in the first four games: every controller turns, walks and rumbles its own player only; a fight, leaving the
match and a second one with a fight; a player in the middle and the last one leaving and coming back during a match (Halo 3
the day before); in Reach, Halo 4 and Halo 2 Anniversary also seven players dropping in one by one. And
ten minutes of fighting in Halo 3: 95 frames a second on average, 72 in the slowest two seconds.

In Halo 3 also with nine virtual controllers through Steam, unplugging all and plugging them in again, and changing team,
look speed, inversion and buttons during a match.

In ODST: nine controllers, each its own player only; five dropping in during a match; leaving and coming back; lives going
down to game over; several matches in a row; and 26 minutes of Floodfight with some 70 deaths.

In Halo: CE and Halo 2, four players: each controller turns its own view, a minute and a half of running about and shooting,
dropping in, a second match, and in CE leaving and coming back.
