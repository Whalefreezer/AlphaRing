# AlphaRing UI Redesign Brief

This file provides raw context only: Robert's intent, the Bazzite environment, prior history, current controls, deliverables, and guardrails. It deliberately does not prescribe a UI design or implementation approach.

## Robert's Intent

### Today's ask (29 Dec 2026, 4:38 PM NZDT)
> "back to the master chief collection... it works... the start stick-in thing, I managed to use two controllers. The interface is not very intuitive... set Opus up... it'll make sense to fork this repository, because it does most of the things what we want... get it to take some screenshots of how it currently works, the menu that pops up, how you add and remove players, etc. And then I wanted to have a think on how we can do this better, more intuitively. I do note the theme is the old Xbox Blades interface, and I love that. I want to keep that. But otherwise, I'm happy for a complete UI redo on how people manage the thing. I don't want to get stuck too much into implementation on that. I'd want it to see what it is right now, and I want to see what it thinks of the options where we can do to make that more an obvious and intuitive interface. ... give it a heads up that I'm tempted, after we've got that nice and solidly done, to do a system where we do a three by three split screen, so up to eight players, because we're getting a big TV. But that's a future stretch goal."

### Earlier goal (29 Dec 2026, 2:47 PM NZDT)
A seamless Halo MCC splitscreen setup that is:
- **Fully controller-driven** (no mouse or keyboard needed),
- **Native-feeling** and clean/pleasant to use on the couch,
- Supports **joining and leaving mid-match** and **switching teams**.

### Test result so far
Robert tested the currently installed AlphaRing v1.4.0 on 29 Dec 2026: it works and he managed to use two controllers via `Start + Left Stick Click`, but the interface is not very intuitive.

## Repositories & Prior Work

- **This fork (`origin`):** https://github.com/Whalefreezer/AlphaRing (default branch `master-chief`)
- **Upstream (`upstream`):** https://github.com/megabitt01/AlphaRing (itself forked from https://github.com/wouter51/AlphaRing)
- **Companion launcher:** https://github.com/megabitt01/alpharing-launcher-v2
- **Prior work on this machine:**
  - Branch `alpharing/megabitt-proton-logging-fix-wip` (commit `fba8f78`) in `~/dev` (`Whalefreezer/bazzite-dev`), plus local clones/worktrees under `~/dev/alpharing-port/megabitt`.
  - `~/dev/alpharing-mcc/` contains earlier helper scripts, logs, and `README.md` documenting prior DLL testing.
- Cloning additional upstream repos or decompiling/inspecting binaries into `/tmp` is fine.

## Environment (Bazzite Desktop)

- **Host:** `bazzite` (`192.168.1.14`), AMD Ryzen 7 5800X3D, NVIDIA RTX 3080, 32 GB RAM.
- **Display / Session:** Bazzite Gaming Mode (`gamescope` Wayland session) connected to the lounge TV over HDMI at 1080p. (A 98" TCL C8L TV is arriving soon — hence the future 3x3 / up-to-8-player stretch goal.)
- **Controllers:** Xbox Wireless Adapter using the custom `xone` driver (`~/dev/xone-dlundqvist`, `v0.6.2-5-gb39587c`).
- **Game:** Halo: The Master Chief Collection (Steam AppID `976730`), launched in **Anti-Cheat Disabled (Mods and Limited Services)** mode.
- **Proton:** `GE-Proton10-34`.
- **Steam launch option:** `WINEDLLOVERRIDES="WTSAPI32=n,b" %command%`.
- **Installed DLL:** `~/.local/share/Steam/steamapps/common/Halo The Master Chief Collection/MCC/Binaries/Win64/WTSAPI32.dll` (currently megabitt01/AlphaRing v1.4.0).
- **Staged files & backups:**
  - Staged v1.4.0 & launcher v2.1.0: `~/dev/alpharing/v1.4.0/`, `~/dev/alpharing/launcher-v2.1.0/`
  - Pre-v1.4.0 backup: `~/dev/alpharing/backups/20261229-before-v1.4.0/` (`WTSAPI32.dll`, `alpha_ring_menu.cfg`, `alpha_ring_menu.bin`)
  - Rollback script to Kadrim's build: `~/dev/alpharing-mcc/restore-kadrim.sh`
  - Launcher binary: `~/.local/bin/alpharing`
- **Anti-cheat / online note:** EAC must stay off while AlphaRing is installed; playing online requires removing `WTSAPI32.dll`.
- **Prior version history on Bazzite:**
  - Original MegaBitt 1.3.5 crashed during initialization on this machine.
  - Kirkland's v1.4.5-experimental hit the same crash.
  - Kadrim's `1.3528.0.0-linux-fix` worked reliably on GE-Proton10-34 (kept as one-command rollback).
  - A locally built `WTSAPI32.megabitt-proton-1.3.5-candidate.dll` merged Kadrim's Proton-safe logging/synchronization fixes onto MegaBitt 1.3.5.
  - MegaBitt v1.4.0 is currently installed and confirmed working with two controllers.

## Current Controls

- `Start + Left Stick Click` (or `F4`): opens the Xbox 360-style (Blades) menu.
- `Start + Right Stick Click`: opens the advanced menu (right stick moves cursor, `RB` clicks).

## Deliverables (Research & Proposals Only)

**Do not jump into big implementation work yet.** Focus on understanding the current UI, capturing it, and presenting clear redesign options for Robert to choose from:

1. **Screenshots of the current UI flows** saved in the repo (e.g., `docs/current-ui/`) with short notes:
   - The menu popup(s),
   - Adding and removing players / assigning controllers,
   - Any other relevant screens (such as the advanced menu or settings).
2. **Written review of what's confusing** in the current UI and interaction flows for couch players using only controllers.
3. **Several distinct redesign options** for a more obvious, intuitive, controller-only UI that **keeps the Xbox Blades aesthetic**:
   - Clear pros and cons for each option,
   - Visual mockups (HTML/SVG/PNG or rendered diagrams) if you can make them, so Robert can compare them easily.
4. **Future stretch goal note (3x3 / up-to-8-player):**
   - Acknowledge Robert's future stretch goal of a 3x3 splitscreen (up to 8 players) on a large TV, and note how each proposed UI option would scale to it.

## Taking Screenshots & Needing Robert at the TV

- You are welcome to capture screenshots yourself (e.g., via gamescope, Steam screenshots, existing local tools, or virtual controller input) **without installing any system packages**.
- If you need someone physically at the TV to launch Halo MCC, press controller buttons, or navigate menus so you can capture screenshots, **write the exact request plainly in `NEEDS_ROBERT.md` at the repo root** (what to open, which screens/states to visit, and any cues) and stop at that point so Robert can be asked.

## Guardrails

- **No system installs or system config changes** (`rpm-ostree`, `dnf`, `flatpak install`, etc.).
- **No suspend, reboot, or shutdown** of Bazzite.
- **Do not modify the installed game DLL** (`WTSAPI32.dll`) unless strictly needed to capture screenshots — and if you ever touch it, restore the exact original DLL afterwards.
- **Do not touch** Shopping bot's `~/render` Blender files or the user Flatpak `org.blender.Blender`.
- **Do not touch** Robert's main Minecraft instance (`MC-26.3-Fabric-DH-Complementary`) or the Couchcraft spike (`~/dev/couchcraft-dh-spike`).
- Commit your docs, screenshots, and proposals cleanly on `master-chief` as you go.
