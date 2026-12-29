# AlphaRing UI Redesign (fork: Whalefreezer/AlphaRing)

Fork of [megabitt01/AlphaRing](https://github.com/megabitt01/AlphaRing) for Halo: The Master Chief Collection splitscreen on Robert's Bazzite desktop.

**Start here:** Read [`BRIEF.md`](BRIEF.md) in full before doing anything else. It contains Robert's intent, the Bazzite environment, prior version history, current controls, deliverables, and guardrails.

## Current Phase

Research, screenshots, and UI redesign proposals **only** — no big implementation yet.

- Save current-UI screenshots and notes under `docs/current-ui/`.
- If you need Robert to press controller buttons at the TV to capture screenshots, write the request plainly in `NEEDS_ROBERT.md` at the repo root and stop there.
- Keep the **Xbox Blades** aesthetic; everything else about how players manage splitscreen is open for a complete redo.
- Commit your work to `master-chief` as you go.

## Guardrails

- No system installs or system config changes.
- No suspend, reboot, or shutdown of Bazzite.
- Do not change the installed `WTSAPI32.dll` unless needed for screenshots (and restore it if so).
- Do not touch `~/render`, `org.blender.Blender`, `MC-26.3-Fabric-DH-Complementary`, or `~/dev/couchcraft-dh-spike`.
