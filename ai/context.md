# Pentair pool — Current Context
**Last updated:** 2026-12-04 — 0.2.0 pushed to main and copied to the screen's HA folder; waiting on Build again on the 7".

> **How to maintain this file — it is a SNAPSHOT, not a log.**
> Claude reads this at the start of every session, so every line has a recurring cost.
> Bias every edit toward smaller.
>
> - `**Last updated:**` is ONE line: date + one sentence. **Replace** it each time — never
>   append to it, never nest a changelog under it.
> - Per-session narrative detail goes in the active enhancement's `plan.md` **Execution Log**.
>   Link to it from here; don't retell it here.
> - `## Recent Sessions` is capped at ~3 one-line entries. Adding one means deleting the oldest.
> - `## Open Issues` holds **unresolved** items only. Delete an item when it's resolved — no
>   strike-through history.
> - `## What's Next` holds open items only. Delete completed ones.
> - Architectural decisions go in the `ai/blueprint.md` changelog, not here.
> - Prefer a pointer over a restatement — link `ENHANCEMENTS.md`, `plan.md`, `blueprint.md`
>   instead of duplicating them.
> - `## Key Facts` is the durable reference core — only what nearly every session needs, plus an
>   index into `ai/key-facts.md`, where subsystem gotchas live. Prune only what the code superseded.
> - History worth keeping but not worth re-reading every session goes to `ai/context-archive.md`,
>   which is **not** in the session-start read list. If this file has already grown past the
>   skeleton below, run `/ai:context-pare-down`.

---

## Current State

**Build phase:** Foundation
**Overall status:** The pool page reads and controls everything in v1 on the bench; runs on a real 7" at 3x3.
**Active enhancement:** [`ai/enhancements/001-foundation/plan.md`](enhancements/001-foundation/plan.md)

---

## Recent Sessions

> Rolling, max ~3. One line each: date — what happened → link to its plan.md. Drop the oldest.

- 2026-12-03/04 — Design session: integration read, mockup, 0.2.0 built, pushed, copied to the screen → [`ai/enhancements/001-foundation/plan.md`](enhancements/001-foundation/plan.md)
- 2026-12-01 — 001 Phase 4: tile + body card (drag dial), readings 1-4; real 7" ok at 3x3 → [`ai/enhancements/001-foundation/plan.md`](enhancements/001-foundation/plan.md)
- 2026-11-27 — 001 Phase 4: temperature dial, tap the ring to set → [`ai/enhancements/001-foundation/plan.md`](enhancements/001-foundation/plan.md)

---

## What's Working

- `check.py` ok; bench `--strict` clean on all 4 default screens; taps send the right actions

---

## Open Issues

- Whole page on the 7" (fw 0.69.0): the user judged the redraw delay fixed, but no log shows taps landing there yet
- 7B touch can be dead after a restart (suspect: GT911 at boot, Tessera issue 257); not this plugin's
- One `Reset Reason: Other Watchdog` after the 2026-12-01 05:09 restart; cause unknown, watch for another
- A body without a heater (no `water_heater`) shows "-- Unavailable" → [`ideas/intellicenter-coverage.md`](enhancements/ideas/intellicenter-coverage.md)
- Repo is private (github.com/joekeslar/tessera-pentair-pool): the app may need it public
- Two Tessera app faults (Fill from a device, label wipe); write-ups on hold → key-facts, "Tessera app faults"

---

## What's Next

- [ ] Build again in the app, then try 0.2.0 on the 7" (pressed 3x3 tile with the scale and bar: taps still land?), then a new store.png
- [ ] 001 Phase 4: log a whole-page test on the 7", test the 10 s timeout and name tap, then push and add the repo URL in the app

---

## Key Facts the AI Should Know

> What nearly every session needs. Subsystem gotchas live in [`ai/key-facts.md`](key-facts.md),
> which is **not** read at session start — before touching an area in the index below, read its
> section. A new fact goes there unless nearly every session needs it; prune only superseded entries.

- The plugins repo (rules, docs, tools) is `../core-code/tessera-plugins`, not `../tessera-plugins` as `AGENTS.md` says
- Check: `python3 ../core-code/tessera-plugins/tools/check.py .` — Homebrew's Python lacks PyYAML; use `../core-code/tessera-plugins/tools/.cache/preview-venv/bin/python`
- Bench: `python3 ../core-code/tessera-plugins/tools/preview.py . --strict` (`--board cyd` for a quick round; run in background). If it says `esphome` is missing although setup says Ready, the venv has a stale path: delete `tools/.cache/preview-venv` and run `--setup` again
- On the screen: a test folder, HA config mounted at `/Volumes/config` → `tessera-plugins/pentair_pool/`. Copy with `cp` (rsync fails on the Samba share), then **Build again** in the app. Copy every release there with the push. **Never run `esphome` against `/Volumes/config/esphome`**: it refreshes the shared `.esphome/packages` cache over Samba and half-deletes it (2026-11-24)
- The release changelog is `CHANGELOG.md`; the framework's lowercase `changelog.md` is not used (same file on macOS)

**Before you touch an area, read its section of [`key-facts.md`](key-facts.md):**

| Area | Section |
|---|---|
| IntelliCenter entities, attributes, actions, `water_heater`, `OBJTYPE` | [IntelliCenter entities](key-facts.md#intellicenter-entities) |
| Full-page tile, `sizes: { full: true }`, plugin API minor | [Full-page tile](key-facts.md#full-page-tile) |
| Fill from a device, the app's tile inspector | [Tessera app faults](key-facts.md#tessera-app-faults) |
| The dial, LVGL styles in paint, lost or late taps | [Drawing cost on the 7-inch](key-facts.md#drawing-cost-on-the-7-inch-2026-11-30) |

---

## Pointers

- **Enhancement board:** [`ai/enhancements/ENHANCEMENTS.md`](enhancements/ENHANCEMENTS.md) — status of all work
- **Active plan + execution log:** see `Active enhancement` above
- **Architecture & decisions:** [`ai/blueprint.md`](blueprint.md)
- **Design rules:** [`ai/principles.md`](principles.md)
- **Product spec:** [`ai/spec.md`](spec.md)
- **Platform rules:** `../core-code/tessera-plugins/AGENTS.md` and its `docs/`
- **Subsystem gotchas:** [`ai/key-facts.md`](key-facts.md) — read by section, never at session start
- **Frozen history:** [`ai/context-archive.md`](context-archive.md) — created lazily, never read at session start
