# Up to eight players

## Verdict (30 Dec 2026): option A is valid
**Halo 3 plays with eight people on one screen.** Players 5 to 8 are real players: own body, controls, camera, arms, HUD,
zoom, deaths and respawns, and a line in MCC's results at the end. It's a working experiment, not a finished feature.

![Eight players on High Ground](eight/eight-players.jpg)
![Player 5 driving](eight/player-five-driving.jpg)

(A name is covered in the first picture.)

### Try it on the TV
The build to try is installed: `eight-7ad0a76ab46f`. It plays like the normal one until you use these buttons, and only in Halo 3
multiplayer.

1. For all eight, get four players in first: Start + left stick click at MCC's menus, then A on each spare controller.
   With your saved two players you get up to six.
2. Start a **Halo 3 custom game** (not matchmaking).
3. In the match, hold **LB + RB and press D-pad up**. Each press adds a player, up to four extra.
4. Hold **LB + RB and press D-pad right** to move your controller on to the next player. One controller can visit them all.
5. Things worth judging: is a ninth of the TV big enough to play in, is the text readable, does it feel smooth?

Start only pauses while your controller is on one of players 1 to 4. Extra players stay until the match ends.

If anything misbehaves, go back to the normal build with the game closed:
```sh
cd ~/dev/alpharing-fork
cp build/installed/normal-909327986275.dll "$HOME/.local/share/Steam/steamapps/common/Halo The Master Chief Collection/MCC/Binaries/Win64/WTSAPI32.dll"
```

### What worked
| Step | Result |
| --- | --- |
| 1. A fifth view | Yes, and up to nine in one frame at 4K |
| 2. A fifth body on a fifth controller | Yes: walks, looks, jumps, shoots, throws grenades |
| 3. Own arms and HUD | Yes: ammo, shield, damage flash, scope, names, button prompts, death camera, driving |
| 4. Six to eight | Yes, on Construct and High Ground |

A 9-minute match with players 5 to 8 fighting each other (14 deaths) ran to its results screen. Leaving mid-match and
starting another match on another map works.

### Frame rate, at 4K on the RTX 3080 and 5800X3D
| Views | 4 | 5 | 6 | 7 | 8 |
| --- | --- | --- | --- | --- | --- |
| Construct | 60 | 60 | 60 | 58 | 50 to 60 |
| High Ground | 60 | 60 | 60 | 60 | 57 to 60 |

60 is the TV's limit. The graphics card is only about 60% busy with eight; the game's single drawing thread is what runs
out. Lowering the resolution would therefore not help much. Video memory stays around 5.5 GB.

### What broke
- **Fixed:** the game froze when an extra player died, and crashed when a second match began. Both came from drawing or
  updating with data from the wrong moment. The same situations pass now.
- **Fixed after Robert's first try on the TV (30 Dec, afternoon):**
  - *Objects blinking for players 1 and 2.* The game skips wall pieces and lights that were hidden in a player's last
    frames, and remembers that for four players only. Extra players were drawn under the first four's numbers, so what was
    hidden from player 3 of 6 went missing for player 1. They have their own memory of it now. Measured in the same scene
    with the fix off and on: 226 of 359 frames with something blinking in player 1's view, then none.
  - *Player 2 not answering.* With one controller and two seats, player 2 has no controller, and the game only listens to
    seats that have one. A seat your controller moves to counts as having one now.
  - *Some players' pictures too bright.* The game measures each view's brightness through 16 small textures shared in turn,
    enough for four views and not for six. Each view keeps its own now.
  - *For one frame, players 3 to 6 all showing player 1's picture* (once in his recording). If the extra players' data is
    missing for a frame, their last picture stays. Why it goes missing isn't known; it didn't happen by itself in tests.
  - *A view left at its old size* when a player was added (seen once in tests).
- **Still open:**
  - **Controllers 5 to 8 aren't connected to the game yet.** The button trick above stands in for them. Reading eight
    works in a test program (below), but not yet inside MCC.
  - The Players screen can't seat more than four. Extra players are named "Player 5" to "Player 8", share player 2's
    armour and use the button layout of players 1 to 4 in order.
  - They can't open the pause menu or leave, and nothing was done for their rumble.
- **Not tested:** the settings blades while the grid is up (they're drawn for at most four views), real controllers (all tests here used virtual ones; Robert has played with one real one), objective modes, Forge, other maps, bots or many
  vehicles, sound for the extra players. Campaign is switched off for this on purpose.

### What it would take from here
Halo 3 multiplayer: controllers 5 to 8, then the Players screen and settings, then a long play test. The hard, uncertain
part is behind us. Every other game needs its own version of the Halo 3 work, starting from finding the same data again.

### How it works
Halo 3 keeps each local player's data in blocks of four. The mod keeps a second set of those blocks for players 5 to 8
and runs the game's own code a second time with that set swapped in, for input, camera, arms, HUD and drawing. Code:
`src/lab` (`Halo3Banks` for the players, `Halo3Views` for the picture), built only with `-DALPHARING_LAB=ON`:
`BUILD=build/lab-xwin CMAKE_ARGS=-DALPHARING_LAB=ON tools/build-linux.sh`.

---

# The study before it: what stands in the way (29 Dec 2026)

Studied in Halo 3 (`halo3.dll`, MCC 1.3528.0.0). The other games weren't looked at beyond their headers, which also say
four local players.

**In short:** controllers are solved, menus are ready, and the game engine is the hard part. Halo 3 can hold 16 players
in a match, but only four of them can be local, and that four is built into its memory layout rather than being a setting.

| Part | State | Evidence |
| --- | --- | --- |
| Eight controllers | **Works** in a test program | Under GE-Proton10-34, SDL 2.30.0 (already linked into the DLL) told presses from 8 virtual pads apart, in order. XInput stopped at 4 in the same run. |
| Menus, views in a 3x3 | Laid out for it, untested with more than 4 | `kMaxSeats`, `ViewRect` |
| MCC handing over players 5-8 | Not enough by itself | Halo 3 only asks MCC for players 0 to 3 (`get_xbox_user_id` in our logs) |
| Halo 3's own four | **The obstacle** | below |

## Controllers
What works is SDL with `SDL_JOYSTICK_HIDAPI=0`, `SDL_JOYSTICK_RAWINPUT=0`, `SDL_XINPUT_ENABLED=0`: it then reads Steam's
virtual gamepads through DirectInput or Windows.Gaming.Input. With SDL's default drivers all pads were listed but no
press arrived. The physical pads are listed beside Steam's, so keep only `28de:11ff` (their paths end `IG_00` to `IG_07`).
Not tested: real controllers, inside MCC, sticks and rumble.

## Halo 3's four
- `0x2E0928` (views to draw) cuts the count to 4 (`cmp eax, 4; cmovl`).
- The view objects are at `0x2D2F680`, 0x2820 bytes each. A fifth would start at `0x2D39700`, where other data begins.
  86 functions refer directly to this block.
- Each user's settings are at `0x2D3ED70`, 0xD78 bytes each. A fifth would start at `0x2D42350`, where 187 other
  functions' data begins. 207 functions compute with that size.
- Cameras, look control, HUD, arms and the player-to-controller map have four entries each too, in the game state.
- The split-screen table has four layouts of four views.

So raising a number overwrites something else. That fits the project's own six-player try, which failed the same way
(`docs/REVERSE_ENGINEERING.md`, "Player-count boundary").

## Ways to do it
**A. Four local players, plus up to four run by the mod.** Players 5-8 join the match as if from another machine. The mod
feeds them their controllers and draws their views in a second pass, swapping their camera, arms and HUD into the four
slots meanwhile. One game, one 3x3 screen, and these menus. Hard: every piece of per-player state has to be found and
swapped, once per game, and drawing the scene twice costs frame rate.

**B. Two copies of the game, linked, four players each.** The engines stay as they are. The README's "8 Players Campaign"
picture shows eight Spartans but four views, which fits two linked games. Side by side it would be 4x2, not 3x3. Open
questions: whether a second copy starts on the same PC, whether it needs a second account that owns the game, whether the
two can link offline, how to show both on one TV, and whether 10 GB of video memory is enough.

**C. Enlarge every table in the engine.** Not worth trying: hundreds of functions per game, and again after MCC updates.

## Suggested next step
A, in Halo 3 only, stopping at the first step that fails:
1. **A fifth view**: draw an extra camera in a second pass. Decides whether 3x3 is possible at all, and shows the cost.
2. **A fifth body**: add a player to a custom game who isn't one of the local four, and move them with a fifth controller.
3. Their own arms and HUD in that view.
4. Then six to eight players, then the Players screen.
