# Splitscreen UI: three options

Based on the [current UI review](../current-ui/README.md). All keep the Xbox Blades look, and go further with it: curved,
coloured, glossy blades instead of flat grey. These are pictures, not working code. Open [`mockups.html`](mockups.html)
to see them all on one page.

**Recommendation: build A, and include B's "press A to drop in" prompt.** Add B's personal blade second.

## Fixes every option needs
1. Any controller can open the menu.
2. The opening combo never reaches the game, so no pause menu behind it.
3. Press-A-to-join is on by default and remembered.
4. You control only yourself. Nobody ever picks "Controller 3" from a list.
5. Changes apply straight away, with a warning if one would end the match.
6. A lost controller frees its seat for any free controller; no ghosts.
7. Button hints always on screen, and text readable from the couch.

## A. Seats
One shared screen with a seat per player. Pick up a controller, press A, you're in. Everyone works their own seat at the
same time: left/right for team, hold B to leave.

![Seats at the menu](png/A1.jpg)
![Seats mid-match](png/A2.jpg)

- **For:** explains itself. The same screen works at the menus, mid-match, in campaign and in team games. Shows who's in
  before you start. The least work, because the hidden Players window already has the join and leave logic.
- **Against:** covers everyone's view while open. Personal settings need a second step (Y).

## B. Personal blade
No shared screen. Each player opens a small blade in their own part of the screen while the others keep playing. A free
controller gets a prompt at the edge.

![Personal blade](png/B1.jpg)

- **For:** the least disruptive mid-match, and the most native-feeling. The D-pad spawn menu already draws per player
  this way.
- **Against:** no overview of who's in or on which team. Weak before a match, when there are no views to draw in. Small
  text with four players.

## C. Team board
The blades *are* the teams. Your marker sits on Red, Blue or the Bench, and you push left or right to move it. Joining,
leaving and switching are all the same move.

![Team board](png/C1.jpg)

- **For:** one thing to learn, and the best for shuffling teams between rounds.
- **Against:** campaign and free-for-all have no teams, so it shrinks to "Playing / Bench" there. Going Red to Blue passes
  through the Bench, so it must wait a moment before applying or you'd drop out on the way.

## Side by side

| | A. Seats | B. Personal blade | C. Team board |
|---|---|---|---|
| Obvious to a first-timer | Best | Good once playing | Good |
| Mid-match disruption | Covers the screen | Only your view | Covers the screen |
| Switching teams | Good | Good | Best |
| Campaign | Good | Good | Weak |
| Build effort | Lowest | Medium | Medium |
| At 8 players | Good | Tight | Best |

## Stretch goal: 3×3, up to 8 players

| A, 4×2 seats | B, in a 3×3 grid | C, just longer lists |
|---|---|---|
| ![](png/A8.jpg) | ![](png/B8.jpg) | ![](png/C8.jpg) |

Eight views in a 3×3 grid leave a ninth cell free for scores and the join prompt.

**The menu isn't the blocker; the game is.**
- The game's view tables have four slots. An earlier six-player attempt that just enlarged AlphaRing's arrays failed
  (`handoff.md`, `docs/REVERSE_ENGINEERING.md`).
- Windows' controller API (XInput) stops at four controllers, so 5 to 8 need another input route.

So 8 players needs its own feasibility test before anyone promises it. What we can do now is avoid building "4" into the
new menu.

## To check while building
- **Swallowing Start:** Start usually lands before the stick click, so AlphaRing would have to hold it back briefly. A
  different button may feel better.
- **Accidental joins:** with join always on, a bumped controller could split the screen. Hold A, or press it twice, would
  prevent that.
- **Leaving a campaign mission:** ends it in every game but Halo CE, per the project README. The menu should say so.
- **Halo 4 and Halo 2 Anniversary:** a team change in free-for-all drops the player (noted in `MenuSettings.h`), so hide
  team switching there.
- **Other games:** I only confirmed live join, leave and team swap in Halo 3 multiplayer.
