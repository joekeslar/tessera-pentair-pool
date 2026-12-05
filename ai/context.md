# Pentair pool — Current Context
**Last updated:** 2026-12-05 — 002 closed: 0.3.0 pushed and checked on the 7".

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
**Overall status:** The pool page reads and controls everything in v1; 0.3.0 runs on the real 7" (whole page and 3x3).
**Active enhancement:** [`ai/enhancements/001-foundation/plan.md`](enhancements/001-foundation/plan.md) (waits only on the repo URL; 002 done)

---

## Recent Sessions

> Rolling, max ~3. One line each: date — what happened → link to its plan.md. Drop the oldest.

- 2026-12-05 — 002 IntelliCenter coverage, 0.2.2 → 0.3.0: heating per body, no-heater bodies, names, icons → [`ai/enhancements/002-intellicenter-coverage/plan.md`](enhancements/002-intellicenter-coverage/plan.md)
- 2026-12-04 — 0.2.0 good on the 7"; 0.2.1 large dials on every tile incl. whole page; new store.png → [`ai/enhancements/001-foundation/plan.md`](enhancements/001-foundation/plan.md)
- 2026-12-03/04 — Design session: integration read, mockup, 0.2.0 built, pushed, copied to the screen → [`ai/enhancements/001-foundation/plan.md`](enhancements/001-foundation/plan.md)

---

## What's Working

- `check.py` ok; bench `--strict` on the 4 default screens and the 7": only Tessera's card-header warnings; taps send the right actions

---

## Open Issues

- 7B touch can be dead after a restart (suspect: GT911 at boot, Tessera issue 257); not this plugin's
- One `Reset Reason: Other Watchdog` after the 2026-12-01 05:09 restart; cause unknown, watch for another
- CYD, whole page, a body unavailable: "Unavailable" is cut to "Unavaila…" inside the small ring (since 0.2.1's large dials)
- Fill from a device barely works on bare IntelliCenter ids (Tessera app); write-ups on hold → key-facts, "Tessera app faults"

---

## What's Next

- [ ] 001 Phase 4: repo public and linked in the app (2026-12-05), folder copy deleted; check the Plugins page says Community 0.3.0 and the screen builds from the link; then close out 001

---

## Key Facts the AI Should Know

> What nearly every session needs. Subsystem gotchas live in [`ai/key-facts.md`](key-facts.md),
> which is **not** read at session start — before touching an area in the index below, read its
> section. A new fact goes there unless nearly every session needs it; prune only superseded entries.

- The plugins repo (rules, docs, tools) is `../core-code/tessera-plugins`, not `../tessera-plugins` as `AGENTS.md` says
- Check: `python3 ../core-code/tessera-plugins/tools/check.py .` — Homebrew's Python lacks PyYAML; use `../core-code/tessera-plugins/tools/.cache/preview-venv/bin/python`
- Bench: `python3 ../core-code/tessera-plugins/tools/preview.py . --strict` (`--board cyd` for a quick round; run in background). If it says `esphome` is missing although setup says Ready, the venv has a stale path: delete `tools/.cache/preview-venv` and run `--setup` again
- Release: since 0.3.0 a linked screen takes the newest **GitHub release**, so each version also gets a tag `vX.Y.Z` and `gh release create` with its CHANGELOG entry as notes
- On the screen: from the **GitHub link** (Plugins, Add with a link; Community) since 2026-12-05: a new release reaches it as an update. A folder `/Volumes/config/tessera-plugins/pentair_pool` (HA config mounted) **covers the link** (the app lists a folder over a link, labelled Test): use one only to try work before a release, copied with `cp` (rsync fails on Samba), and delete it afterwards (the share can leave files behind: rename the folder, then the app ignores a folder without `tessera-plugin.yaml`). Then **Build again**; reload the editor page fully after a manifest change. Whether a build landed: the screen's `sensor.<screen>_firmware` in HA goes unavailable and back at each install. **Never run `esphome` against `/Volumes/config/esphome`**: it refreshes the shared `.esphome/packages` cache over Samba and half-deletes it (2026-11-24)
- The release changelog is `CHANGELOG.md`; the framework's lowercase `changelog.md` is not used (same file on macOS)

**Before you touch an area, read its section of [`key-facts.md`](key-facts.md):**

| Area | Section |
|---|---|
| IntelliCenter entities, attributes, actions, `water_heater`, `OBJTYPE` | [IntelliCenter entities](key-facts.md#intellicenter-entities) |
| Full-page tile, `sizes: { full: true }`, plugin API minor, icons (fixed set, a screen's own) | [Full-page tile](key-facts.md#full-page-tile) |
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
