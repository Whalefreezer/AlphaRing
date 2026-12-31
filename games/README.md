# Adding a game

Each game in the Games blade is one small `.json` file in Halo's folder:

`Halo The Master Chief Collection/alpha_ring/games/`

(on Robert's machine: `~/.local/share/Steam/steamapps/common/Halo The Master Chief Collection/alpha_ring/games/`)

The folder is looked at every second, also in the middle of a match. **Nothing has to be rebuilt or restarted**: save a
file and the game is in the list; delete it and it's gone. Subfolders are fine.

## The file
```json
{
  "name": "Jump Rope",
  "by": "Darth Human",
  "game": "reach",
  "map": "hr_forgeWorld_miniGame_jumpRope.mvar",
  "mode": "hr_ffa_miniGame_jumpRope.bin",
  "players": [8, 16],
  "how": "Humans balance on the rope and jump. Zombies drive at them."
}
```

| | |
| --- | --- |
| `game` | needed. `reach`, `halo3`, `halo4`, `halo2a`, `halo1` or `halo2` |
| `map` | needed. A `.mvar` file. For `halo1` and `halo2`: the map's name, like `"Blood Gulch"` |
| `mode` | needed. A `.bin` file |
| `name` | up to 60 characters; without it, the `.json`'s own name |
| `by` | who made it |
| `players` | `[fewest, most]`. A hint: it still starts with other numbers, but the vote offers games that fit first |
| `how` | one or two short sentences, shown before the match |

Anything else in it is ignored, so a source or a note can go in too.

## Where the map and mode go
Next to the `.json`, for downloaded ones. The best way is a folder for each game:

```
games/zombie-maze/zombie-maze.json
games/zombie-maze/maze.mvar
games/zombie-maze/maze.bin
```

Files that come with Halo need no copying: a name that isn't next to the `.json` is looked up in that Halo's own
`hopper_map_variants`, `map_variants`, `hopper_game_variants` and `game_variants`.

## Did it work?
Within about two seconds the mod writes `_status.json` in the same folder:

```json
{ "games": [ { "file": "jump-rope.json", "name": "Jump Rope", "ok": true },
             { "file": "maze/maze.json", "name": "Maze", "ok": false, "problem": "The map file maze.mvar isn't there" } ] }
```

`ok` means the files are there and look like a map and a mode. Whether that Halo can read them only shows when the game
is started; if it can't, `ok` turns false then, until a file in the folder changes. Halo has to be running for any of
this. The Games blade shows the same problem under the game's name.

## For a bot
- Put the map and mode there first and the `.json` last. (The other way round works too: it's just marked as not working
  until they're there.)
- File names that start with `_` are skipped.
- One bad file never affects the others.
- Don't put other people's maps in this repository; it's public. Only the `.json`.
