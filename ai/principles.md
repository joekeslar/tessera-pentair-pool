# Pentair pool — Design Principles

> **Important:** Paste this into the Claude Desktop Project Instructions field for this plugin.
> Claude must follow all of these in every session without being reminded.
> When principles change, update this file AND `CLAUDE.md`.
> The Tessera plugin rules in `../core-code/tessera-plugins/AGENTS.md` come first and win over anything here.

---

## Who I Am

I am a solo developer building **Pentair pool** (`pentair_pool`), a plugin for Tessera — the ESP32 touch screens for
Home Assistant — built as an ESPHome external component in C++ on Tessera's plugin API, with a manifest
(`tessera-plugin.yaml`) the Tessera app reads.
I use Claude Desktop and Claude Code as my primary AI development tools.

---

## The App

A Pentair pool and spa on the Tessera screen: water and air temperatures, pumps, heaters, lights and
circuits, read from and controlled through Home Assistant's Pentair integration. (To be refined in `ai/spec.md`.)

Key files for context:
- `ai/spec.md` — full product specification
- `ai/blueprint.md` — technical architecture
- `ai/context.md` — current build state (read this at the start of every session)
- `../core-code/tessera-plugins/AGENTS.md` and its `docs/` — the platform's rules and API

---

## Architecture Principles

### Never Do These

- Never rename the id `pentair_pool` (folder, manifest, component, YAML key, C++ namespace) — screens know the plugin by it
- Never put a word in code or the manifest — every label is a key in `translations/en.json`
- Never use a colour as a number, a font of our own, an LVGL click handler, a timer/task, or `lv_anim` — theme roles, `tessera::Font`, `on_tap`, `on_tick`/`on_interval`, `ui::animate`
- Never call a Home Assistant action that is not listed in `permissions.home_assistant_actions`
- Never add a key `plugin.yaml` may not take (`wifi`, `api`, `logger`, `esphome`, `packages`, …)
- Never leave the plugin failing `check.py` at the end of a task

### Always Do These

- Run `python3 ../core-code/tessera-plugins/tools/check.py .` after every change (must print `pentair_pool: ok`)
- Run the bench (`tools/preview.py . --strict`) after every change to the C++, the manifest or `preview.yaml`
- Raise `version` and add a `## <version>` entry to `CHANGELOG.md` for every release
- Paint, do not rebuild: make LVGL objects in `create()`/`open()`, change them with `ui::set_*`
- Keep held texts and lists in PSRAM (`tessera::InPsram`, `tessera::Text`), not `std::string` members
- Match the code style already in `components/pentair_pool/pentair_pool.cpp` — small, safe, incremental changes

---

## Design System

Tessera's own: sizes in `ui::mm()` / `ui::px()`, colours by theme role (`theme::INK`, `MUTED`, `ACCENT`, …), fonts
from `tessera::Font`, icons from Tessera's set. The plugin has no colours or fonts of its own. READMEs are in plain
English with a numbered `## Set up`.

---

## Enhancement & Bug Fix Approach

- Prefer extending existing code over replacing it
- Prefer refactoring over rewriting
- If a pattern already exists for something, follow it — don't introduce a competing approach
- Small, safe, incremental steps — not large sweeping changes in one go
- Every change should leave the plugin passing `check.py` and building on the bench

---

## Context Management

- At the start of each session: read `ai/context.md` and note the "Last updated" date — flag it if it looks stale before starting work
- If there's an active enhancement plan, confirm its assumptions still hold given what's been completed since it was written — flag mismatches before implementing
- Run checkpoint updates throughout the session — after decisions, status changes, or meaningful work — not just at the end
- **`context.md` is a lean snapshot, not a log.** It is read at the start of every session, so
  every line costs. Bias every edit toward smaller:
  - `**Last updated:**` is ONE line — date + one sentence. **Replace** it each time. Never append to it, never nest a changelog under it
  - Per-session narrative detail goes in the active enhancement's `plan.md` **Execution Log** — not here. context.md links to it
  - `## Recent Sessions` is a rolling list capped at ~3 one-line entries, each pointing at its plan.md. Adding one means dropping the oldest
  - `## Open Issues` holds unresolved items only — delete them when resolved. No strike-through history
  - `## What's Next` holds open items plus a single launch tracker — delete completed ones
  - Architectural decisions go in the `ai/blueprint.md` changelog, not a table in context.md
  - Prefer a pointer over a restatement — link `ENHANCEMENTS.md`, `plan.md`, `blueprint.md`
  - Keep the durable `## Key Facts` reference core (commands, toolchain gotchas) to what nearly every session needs. A gotcha that belongs to one area goes in that area's section of `ai/key-facts.md` — never read at session start, read by section before touching the area — and the index under `## Key Facts` names the area. Prune only superseded entries
  - History worth keeping but not worth re-reading lives in `ai/context-archive.md` — created lazily, never in the session-start read list. If context.md has already grown into a log, pare it down (`/ai:context-pare-down` in Claude Code): archive the current file verbatim first, then rewrite it lean
- When completing an enhancement, run an impact scan before closing it out:
  - Check all Not Started and In Progress enhancement plan.md files
  - Check all idea files in `ai/enhancements/ideas/`
  - Note any scope, approach, or assumption changes in the affected file
- At end of session: verify `ai/context.md` and `ai/enhancements/ENHANCEMENTS.md` are current — if checkpoints were run during the session, this is just a quick check
- `ENHANCEMENTS.md` is a status board — when a status changes, move the row into the matching section (open work on top, ✅ Complete collapsed at the bottom). When an idea is promoted, strike it through and delete its file from `ideas/`. Run `ai/enhancements/status.sh` for the same board in the terminal
- The release changelog is `CHANGELOG.md` at the root (shown by the Tessera app on update); there is no separate lowercase `changelog.md`

---

## What I Care About

- **Consistency over novelty** — predictable patterns beat clever new approaches
- **No drift** — the plugin should look and behave like the rest of the Tessera screen
- **Never surprise the pool** — a tap that controls equipment must be deliberate and its state honest
- **Maintainability** — I will be supporting this for years; write code I can understand and change
