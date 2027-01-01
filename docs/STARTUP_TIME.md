# What takes the time when Halo starts

Measured on 1 January 2027 on the Bazzite machine (Ryzen 7 5800X3D, RTX 3080, NVMe disk, GE-Proton10-34),
from asking Steam to start the game to MCC's main menu, with plain builds.

| | Before | Now |
| --- | --- | --- |
| Usual start (3 each) | 24.6 s | **16.7 s** |
| Files not in memory yet, as after a reboot (2 each) | 26.5 s | **18.9 s** |
| When Steam has shaders to process | 1.5 to 3.5 minutes more, once 7 | the same: see below |

## Where it goes now
| Step | Time | Whose |
| --- | --- | --- |
| Steam gets ready | 1.4 s | Steam |
| "Install script": starts Proton once just to see that the redistributables are installed, and stops it | 4.2 s | Steam, every start, also for other games |
| Cloud saves, controller settings | 1.1 s | Steam |
| Container, Proton and Wine start | 3 to 4 s | Proton |
| Graphics, Unreal Engine | 3.0 s | Halo |
| The seven games' DLLs, and the title screen | 0.8 s (was 8.5 s) | Halo, AlphaRing |
| Title screen answered | 0.4 s (was 0.6 s) | AlphaRing |
| Signing in and loading the player's data | 2.9 s | Halo |

## What was wrong, and is fixed
**AlphaRing itself cost about 7 seconds.** MCC loads all seven games' DLLs at the start, and AlphaRing hooks functions in each.
It switched the hooks on one by one, and for each one the hooking library lists every thread on the system, then stops and
resumes all of MCC's. Under Wine every one of those steps is a round trip to its server. Now a game's hooks are made first
and switched on, or off, together (`src/hook/Hook.cpp`, `EntrySet` in `src/mcc/module/entry/entry.cpp`).

**Halo CE's DLL cost about 1 second.** As it loads it has Windows look up debug symbols for the whole process, for its own
crash reports. Wine's version then reads and checksums Steam's Linux libraries. Under Wine, AlphaRing now answers that one
request with "done" (`src/mcc/Startup.cpp`). MCC's own crash reports don't go through it. The cost: a crash inside Halo CE
may leave a less detailed report of Halo CE's own.

**The title screen** is pressed every 0.2 s instead of 0.4 s.

## Shader processing: the long wait that comes and goes
Steam keeps a 2.5 GB collection of other players' shaders for MCC and downloads a new version often. After each new version
the next start waits while all of it is processed: eight times from 29 December to 1 January, 66 to 443 seconds, usually
around 110. It isn't the mod, and there is no setting for one game only.

| Option | Gain | Risk |
| --- | --- | --- |
| Press **Skip** on that screen | the wait, that time | the odd stutter when something appears for the first time |
| Steam: *Allow background processing of Vulkan shaders* | most of those waits, if Steam has been idle since the download | fans and power while idle; for all games |
| Steam: turn *shader pre-caching* off | all of those waits, and the downloads | more first-time stutter, in all games |

They apply to all of Steam. **The second is on since 1 January 2027, at Robert's request; pre-caching itself stays on.** To turn
it off: Steam's Settings, Downloads, *Allow background processing of Vulkan shaders*. No restart needed.

## Looked at, and left alone
| Idea | Gain | Why not |
| --- | --- | --- |
| Without Steam's shader recorder | none measured | |
| Without Wine's accessibility helper (`PROTON_USE_XALIA=0`) | none measured | |
| Without the Steam overlay | about 0.5 s (one run) | loses the overlay |
| Without the install script step | 4.2 s | only by changing Steam's own files, which it repairs |
| Another Proton version | unknown | everything here is tested with this one |
| Faster disk | 2 s at the very most, after a reboot | |
| Hurrying the sign-in | up to 2.9 s | it's MCC's own; not worth a broken sign-in |

## Undoing it
Put an older build back (`build/installed/startup-0d112c47544f.dll` is the one before, as `WTSAPI32.dll`). Nothing else was
changed for this: no game file, launch option, Proton or system setting, and in Steam only the shader setting above.

## Tested
Custom games with two players in Halo 3, Reach, Halo CE, Halo 2 Anniversary and Halo 2, one after the other in one session,
each to its results and back. ODST and Halo 4 load with their hooks, but weren't played. About 20 starts.

Seen on the way, and the same in the build before: after Halo CE the results list only one of two players, and after Halo 2
they list four.
