# AlphaRing UI Redesign (fork: Whalefreezer/AlphaRing)

Fork of [megabitt01/AlphaRing](https://github.com/megabitt01/AlphaRing) for Halo: The Master Chief Collection splitscreen on Robert's Bazzite desktop.

**Start here:** Read [`BRIEF.md`](BRIEF.md) in full before doing anything else. It contains Robert's intent, the Bazzite environment, prior version history, current controls, deliverables, and guardrails.

## Current Phase

Building. On 2026-12-29 Robert chose Option A (Seats) with the drop-in prompt, plus Option B's personal blade in games
(`docs/redesign/README.md`). **State, how to build and what's untested: [`PROGRESS.md`](PROGRESS.md).**

- The code is in `src/mcc/guide`. Don't bake in 4 players: use `kMaxSeats` (`src/mcc/splitscreen/Views.h`).
- Never commit or push screenshots showing Robert's gamertag (MCC's menus show it top right; so do some in-game messages).
- If you need Robert at the TV, write the request plainly in `NEEDS_ROBERT.md` at the repo root and stop there.
- Keep the **Xbox Blades** aesthetic. Commit your work to `master-chief` as you go.

## Guardrails

- No system installs or system config changes.
- No suspend, reboot, or shutdown of Bazzite.
- Leave the latest *working* build of `WTSAPI32.dll` installed after testing (Robert, 2026-12-29; replaces BRIEF.md's "restore the original"). Put his `alpha_ring_menu.bin` back if a test changed it.
- Pushing to origin is fine (Robert, 2026-12-29). The fork is public: check new images and text for his gamertag first.
- Do not touch `~/render`, `org.blender.Blender`, `MC-26.3-Fabric-DH-Complementary`, or `~/dev/couchcraft-dh-spike`.
