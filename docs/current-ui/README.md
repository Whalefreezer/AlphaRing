# How the current UI works, and what's confusing

Captured 29 Dec 2026 on the Bazzite box: installed AlphaRing v1.4.0, GE-Proton10-34, 1080p, anti-cheat off.
Matches were Halo 3 custom games. Button presses were injected into Steam's two virtual controllers, so nobody
had to be at the TV. The game DLL wasn't touched and the AlphaRing settings file was restored afterwards.

The linked screenshots show the player's gamertag, so they're git-ignored and exist only on the Bazzite box
(`~/dev/alpharing-fork/docs/current-ui/`); the links don't work on GitHub.

## The main finding

**The hard part already works; the UI hides it.** In a running Halo 3 multiplayer match, all of these worked:

| Action | Result | Shot |
|---|---|---|
| Free controller presses A | Screen splits, "Player 2 joined the game" | [before](23-hot-join-before.jpg), [after](24-hot-join-after.jpg) |
| Remove a player | "Player 3 quit", screen re-flows, match continues | [27](27-player-3-left-match-continues.jpg) |
| Add them back | "Player 3 rejoined the game" | [28](28-player-3-readded.jpg) |
| Swap teams | "You joined the Blue Team", respawn on the new side | [29](29-team-swap-midmatch.jpg) |

But press-A-to-join is a checkbox called "Hot join (experimental)", off by default, forgotten when MCC closes, in a
window that needs a mouse. The Blades menu never mentions it.

## What's confusing, worst first

### 1. The good player screen is in the wrong menu
The [Players window](11-players-window.jpg) is what you'd want: a card each, A to join, B to leave, every controller
live. It's in the advanced menu. Opened by controller, that menu showed [no cursor](10-advanced-by-controller-no-cursor.jpg),
and moving the right stick highlighted nothing. I needed a mouse to reach it. (In the code, only the F1 key turns the
cursor on.)

### 2. Only controller 1 can use the Blades menu
Controller 2 pressing Start + Left Stick [does nothing](21-controller-2-combo-does-nothing.jpg). Player 1 has to set up
everyone else.

### 3. Opening the menu also presses Start in the game
At the menus, MCC's Options & Career [opens behind it](01-blades-opens-on-remove.jpg). In a match it's the pause menu,
[with LEAVE highlighted](20-midmatch-pause-menu-behind.jpg). (LEAVE does ask you to confirm, defaulting to No.) Getting
back to the game takes three B presses: Blades, chat box, pause menu.

### 4. It opens on "Remove player"
The [first highlighted button](01-blades-opens-on-remove.jpg) is "−". Open the menu, press A, and you've dropped someone.
Right goes to ["+"](02-right-goes-to-plus-not-next-blade.jpg), not to the next blade; you must press Down first.

### 5. You manage slot numbers, not people
- "+" adds a slot, then you guess who "Controller 3" is from [a list](04-controller-picker.jpg). It doesn't show which
  controllers are on.
- Two players can have the [same](05a-duplicate-controller-p1.jpg) [controller](05b-duplicate-controller-p2.jpg) with no
  warning. In a match, [one stick then turned both players](26-one-controller-drives-two-players.jpg).
- All four player blades always show, whether or not they're playing.

### 6. "Ghost" players
A slot with no controller stays in the lineup. When controller 2 left and rejoined, a
[disconnected ghost moved up to Player 2](12-players-window-ghost-after-leave.jpg). A ghost can't press B to leave, and
"−" always removes the *last* slot, so it [removed the real person](13-minus-removed-the-real-controller.jpg) and kept
the ghost.

### 7. Changes wait until you close the menu, and can end the match
Moving player 2 to Red left Blue empty, and [the match ended](22-team-change-ended-match.jpg) as the menu closed. Removing
the only Blue player did the same. Nothing warns you.

### 8. Few labels and no button hints
- The look sensitivity row is just ["− 3 +"](03-player-page.jpg), identical to the player count row.
- No blade shows which buttons do what. B closes the whole menu even from inside a [picker](06-colour-picker.jpg).
- The list scrolls with [no sign that there's more](07-player-page-scrolled.jpg).
- The menu covers under half the screen's width and height, and text is small for a couch.
- MCC's lobby [only ever shows player 1](30-mcc-lobby-shows-one-player.jpg), so nothing confirms the setup before you start.

### Cost in button presses
- Add a player mid-match: **6** (combo, Right, A, B, B, B), plus choosing the controller if the slot's is wrong.
- Change player 2's team mid-match: **12**, all by player 1.

## Other screens
[Advanced: Splitscreen](14-advanced-splitscreen-window.jpg) · [Advanced: Dev Tools](15-advanced-dev-tools.jpg) (side-by-side
layout lives here) · [Hot join checkbox](16-hot-join-checkbox.jpg) · [Players window in a match](25-players-window-in-match.jpg)

## Not tested
- Campaign, so I couldn't overwrite a mission checkpoint. That includes the per-player D-pad Down spawn menu. The project
  README says leaving mid-*mission* only works in Halo CE; other games end the mission.
- Join, leave and team swap in any game except Halo 3 multiplayer.
- More than two real controllers. "Player 3" here was a slot sharing controller 2.
- Version note: the released v1.4.0 DLL was built from upstream's `feature/MenuChange` branch, not from the `1.4.0` tag.
