# Local profiles

**Built** (1 Jan 2027). What was tried, and what wasn't: [below](#tested).

![Profile, settings and the letter grid on the Players screen](guide/profiles.jpg)
![Choosing a profile in the middle of a match](guide/profile-in-game.jpg)

Settings used to belong to a seat: "player 2's look speed". People don't stay on seats, though: they pick up whichever
controller is nearest. A **profile** is a person, and their settings go where they go.

**Profiles are optional.** Picking up a controller and pressing A plays, as a guest, exactly as before. Nothing asks for a
profile first. Anyone can choose or make one later, also in the middle of a match.

## What a profile is

| | |
|---|---|
| Name | Up to 12 letters and digits. Shown wherever it said "Player 2", and in the games |
| Tag | 1 to 4 letters and digits, like a service tag. Their marker in votes and results, and their service tag in the games that have one |
| Controls | Look speed, inverted look, button layout |
| Look | Three colours, Spartan or Elite, armour for each game that has it |
| HUD | Size, area, colour, and each element's place |
| Usual team | Red, blue or either |

Not in it, because they belong to the evening and not to the person: the controller, the seat, the team of this match, and
everything on the Screen blade. Button layouts stay one shared list; a profile names the one it uses.

A **guest** has the same settings, without a name to keep them under. They stay with the seat, as they always did.

## In the code

- `Person`: everything in the table, as one object.
- `Seat`: a controller, a team, a guest `Person`, and the profile sitting there, if any. `person()` is the profile's
  or else the guest's. There's one copy of each profile, so an edit anywhere is an edit to the profile.
- `Dress(seat, CUserProfile&)` lays a person over a copy of MCC's profile. It's the only place that does.

This replaces ten arrays by seat number in three files (look speed, layout, colours, armour, species, HUD, names...), each
with its own code for moving up when someone leaves. Now the seats move, and everything about a person goes along.

What the code called "controller profiles" are button layouts, and are now called that. The advanced menu's "characters"
stay: they're outfits for one game, which anyone can put on.

## Choosing one, with a controller

On the Players screen **X** opens your profile on your own seat. In a game it's the **profile** blade, left of settings,
in your own view. Both work the same, for everyone at once:

- **As a guest:** the profiles, those nobody is using first, and "New profile". Up/down and A.
- **New profile:** a letter grid for the name, then one for the tag, which suggests itself from the name. Start is
  done, B goes back, X deletes a letter. The profile starts with the settings you have now.
- **With a profile:** name, tag, usual team, change profile, play as a guest, delete (asks twice).

Settings changed while a profile sits there are kept in it. There's no save button.

**One person, one seat.** If the profile you pick is sitting elsewhere, you're asked once more, and the two of you swap
places. That covers two people who picked up each other's controllers.

**Joining** makes a guest of whoever joins. A controller isn't remembered as somebody's: any person can have any
controller. **Leaving** frees the profile, and its settings are already kept. A controller that dies and is taken over by
another keeps its person. After a restart, those who sat in the first four seats are still sitting there, as the player
count already was.

## Through a game

- Choosing in a game changes look speed, buttons, colours, armour, tag and HUD straight away, where that game already
  takes such a change. Spartan or Elite, and the name over your head, may wait for the next game.
- **The team doesn't change in a running game.** The usual team counts when you choose a profile at the menus or change
  it there, once the match is over if you chose in one, and when Halo starts.
- Players five to nine get theirs through the same `Dress`, in every game that has them.
- "Everyone the same as player 1" becomes "Guests the same as player 1". Someone with a profile chose their own.
  A guest's tag stays their own too.
- **Votes** show tags on the markers, seat numbers for guests. **Results** keep each player's name, tag and colour as
  they were when the match ended, so someone leaving or swapping afterwards doesn't rename a row.

## MCC's own profile and gamertag

Player 1 is the one signed in to MCC. That stays.

- MCC's profile is only read. A person is laid over a copy, so nothing of ours is ever written into it. Everything a
  profile doesn't have (subtitles, field of view, sound) comes from MCC's, for everyone, as now.
- Player 1 as a guest plays with the gamertag, as now.
- Player 1 with a profile: the games are given the profile's name instead. The account's id stays the real one.
- MCC's own menus always show the gamertag. AlphaRing's screens never do.

## Where it's kept

One small text file for each profile: `<MCC>/alpha_ring/profiles/<name>.json`, beside the games. Copy it to take it to
another machine; delete it and the profile is gone. It has names in it ("colours": "Cyan"), not numbers, except for armour
pieces. A layout is stored with its buttons, so it comes along.

- Written beside itself and moved into place, and only when something changed.
- A file that can't be read is left alone and listed in the log. It costs one profile, not all of them.
- Read once, as Halo starts.

`alpha_ring_menu.bin` keeps the seats, guests, layouts and outfits, in the format it had. Only a list of who sits where is added
at the end. AlphaRing v1.4.0 can still open it, and sees the guests.

## Moving over

Nothing to do, and nothing changes by itself. What each seat has today becomes that seat's guest, player 1's included.
Making a profile from there copies those settings into it and leaves the guest's as they were. No profile is made
for anyone.

## Tested
With 2 to 9 virtual controllers, on 1 Jan 2027:

- Making, renaming, deleting and leaving a profile, at the menus; making and choosing one in a match; a name that's taken.
- Two people swapping in a running match, at the menus, and between seats five and seven of nine.
- Someone leaving from the middle: everyone after them keeps their own profile.
- A lost controller taken over by another, which gets the person too.
- Names and tags in Halo 3, Reach, Halo 2 Anniversary, Halo 2 and CE; the tag in Halo 4. Results and votes.
- Colours for player five in Reach and Halo 2 Anniversary. An Elite in Halo 3.
- Seats, guests and profiles after a restart. A broken profile file: skipped, left alone, named in the log.

Not tested: ODST and campaigns, typing on a real keyboard, armour pieces and HUD settings following a person into a
game, v1.4.0 opening the new settings file, real controllers.

## Good to know
- Halo CE, 2 and 3 show the first three characters of a tag.
- In a running Halo 3 match the scoreboard takes a new name at once, but the name over your head can stay the old one.
- With five or more playing, the game's own "quit" message names its last player, not the one who left.
- White looks brown on Halo 2 Anniversary's vehicles and scoreboard. It comes from the colour table, which is as it was.
