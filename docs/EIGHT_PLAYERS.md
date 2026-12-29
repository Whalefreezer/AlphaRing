# Up to eight players: what stands in the way (29 Dec 2026)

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
