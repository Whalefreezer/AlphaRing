# Starting at the main menu

Start Halo and the next thing to do is pick from MCC's main menu. Nothing needs pressing on the way.

| From Halo's start (Steam's own preparation comes before) | Before | Now |
| --- | --- | --- |
| Xbox Game Studios and 343 Industries logo videos | until about 17 s | not shown |
| Title screen, "press start" | from about 18 s, until someone presses a button | 3 s, answered by itself |
| Main menu | about 22 s with an immediate press, otherwise later | about 15 s, and **about 7 s** since [the start got faster](STARTUP_TIME.md) |

The times in between are from before that. What's left is MCC loading (a black screen for about 4 s) and signing in on the
title screen (3 s).

**To turn it off:** Start + left stick click at MCC's menus, the Screen blade, *Start at the main menu*. It counts from the
next start, which is then MCC's own again: logos, title screen, and it waits for you.

## What it changes
Nothing on disk, apart from that setting in AlphaRing's own file. No game file is changed or renamed, and Steam's launch
options stay as they are. Without `WTSAPI32.dll` MCC starts as it always did. Anti-cheat has to be off as for the rest of
AlphaRing, and playing online still means removing the DLL.

Left alone on purpose: news, unlocks and questions MCC shows at the main menu, and the small launcher window.

## How it works (`src/mcc/Startup.cpp`)
MCC's menus are a state machine; three of its states matter here: 7 logo videos, 4 title screen, 3 main menu.

1. Unreal's movie player shows the logos while MCC loads. Its set-up is skipped.
2. MCC then thinks they're still owed and plays them in a window of its own (state 7), 15 s more. The function MCC calls
   when the last one ends is called at once. It does nothing in any other state.
3. On the title screen (state 4) AlphaRing presses A on whatever controllers there are, or Enter if there are none. It
   repeats that every 0.2 s, as the screen doesn't listen at first, and stops as soon as MCC has begun signing in. After 3 s
   without an answer it gives up, and the title screen waits for a person as usual.

After an MCC update the places are looked up by pattern. If one isn't found, MCC just starts the normal way.

## Tested (1 Jan 2027)
- Eight starts in a row with the finished version, all at the main menu after 14.5 to 15.6 s: with 0, 1, 2 and 4 controllers, and with
  someone hammering A throughout. No press ended up in the main menu.
- A custom game with two players afterwards, to its results and back to the menu.
- Switched off: logos, and a title screen that waited until a button was pressed.

Not tested: starting without internet, the Windows Store version (there it does nothing), and a start where MCC shows a
question on the title screen.
