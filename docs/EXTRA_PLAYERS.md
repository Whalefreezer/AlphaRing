# Up to nine players in Halo 3

Halo 3 multiplayer plays with up to nine people on one screen, each with their own controller. Players 5 to 9 are real
players: own body, controls, look settings, arms, HUD, hearing, rumble, score. The first four are the game's own.

![Nine views](extra/nine-views.jpg)

## Playing
- Join as anyone does: at MCC's menus, or during a match, a spare controller shows "press A to drop in".
- **Start + left stick click** opens your own settings, in your part of the screen; hold X there to leave.
- Controllers must go through Steam (Steam Input on for MCC), as for the first four. Steam numbers them in the order they
  are first used, not plugged in. If *several* drop out at once, each player may come back as somebody else: wake them in
  player order.

### Limits
- Halo 3 multiplayer only. In a campaign or another game, players 5 to 9 wait; the first four play.
- Players 8 and 9 see their own muzzle flash slightly beside the gun (the eighth bit below).
- Players 5 to 9 can't pause with Start, and join again after each start of MCC. Their settings are kept.
- Wind and other background sound follows players 1 to 4.
- When somebody in the middle leaves, everyone after them moves up a seat and takes over that seat's Spartan and score.
- Not tested: real controllers beyond the first four, objective modes, Forge, bots, many vehicles.

### Frame rate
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
| `src/mcc/module/entry/halo3/extra/` | the Halo 3 part, a file per job. **Start with the comment on top of `Extra.h`** |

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

On 30 Dec 2026 all 128 Halo 3 addresses were found again in a faked update, except the one it broke on purpose.

## Another game
The seats, menus, controllers and settings are ready; a game's part is what `extra/` is for Halo 3. In this order, each
step showing whether to go on:
1. Find the game state and the per-user blocks: control, player mapping, camera, arms, HUD.
2. Draw a fifth view, with any camera, after the game's four (`Views.cpp`).
3. Add a body with the game's own "new player", and feed it a controller (`Players.cpp`, `Control.cpp`).
4. Arms, HUD, then effects, sound, rumble.

Tell the seats that the game hosts them with `Extra::Host()` each frame, and they open up to nine. ODST is closest to
Halo 3, then Reach. None has been looked at beyond its headers, which also say four local players.

## Testing without nine people
`-DALPHARING_TEST=ON` builds a DLL that takes controllers from a file (`src/input/TestPads.h`) and reports where each
player looks and which motors run:
`BUILD=build/test-xwin CMAKE_ARGS=-DALPHARING_TEST=ON tools/build-linux.sh`. The normal build has none of it.

Checked that way, and with nine virtual controllers through Steam: every controller moves and rumbles for its own player
only; joining, leaving and coming back during a match; unplugging all and plugging them in again; team, look speed,
inversion and buttons changed during a match; a second match on another map; the fight above.
