@AGENTS.md

# CLAUDE.md

> Read automatically by Claude Code at the start of every session.
> Keep this in sync with `ai/principles.md` — they contain the same rules.
> The Tessera plugin rules come first: `AGENTS.md` (imported above) points at the plugins repo's `AGENTS.md`,
> which wins over anything here.
> **On this machine** the Tessera repos live in `../core-code/`, not beside this one: wherever `AGENTS.md` says
> `../tessera-plugins`, use `../core-code/tessera-plugins` (firmware: `../core-code/homeassistant_espscreen`).
> Keep `AGENTS.md` generic — it ships with the plugin.

---

## First — Read These Files

Before doing anything else, read:
1. `ai/context.md` — current state of the plugin (what's built, in progress, known issues)
2. `ai/principles.md` — design rules that must not drift
3. The plan.md for the active enhancement — path is in the "Active enhancement" field of context.md
4. The sections of `ai/key-facts.md` for the areas that plan touches — the index under `## Key Facts` in context.md maps areas to sections. Read only those sections, not the whole file

Confirm briefly what you understand about current state and today's goal before starting work.

---

## Who I Am

I am a solo developer building **Pentair pool** (`pentair_pool`), a plugin for Tessera — the ESP32 touch screens for
Home Assistant. It is an ESPHome component in C++ plus a manifest the Tessera app reads.
I use Claude Desktop and Claude Code as my AI development tools.

---

## The App

A Pentair pool and spa on the Tessera screen: water and air temperatures, pumps, heaters, lights and
circuits, read from and controlled through Home Assistant's Pentair integration. (To be refined in `ai/spec.md`.)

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
from `tessera::Font`, icons from Tessera's set. The plugin has no colours or fonts of its own.

---

## After Each Task

Update docs at natural checkpoints throughout the session — don't batch everything to the end:

1. `ai/context.md` — **a lean snapshot, not a log.** It is read at the start of every session,
   so every line costs. Bias every edit toward smaller:
   - `**Last updated:**` is ONE line — date + one sentence. **Replace** it each time. Never
     append to it, never nest a changelog under it.
   - Per-session narrative detail goes in the active enhancement's `plan.md` **Execution Log** —
     not here. context.md links to it.
   - `## Recent Sessions` is a rolling list capped at ~3 one-line entries, each pointing at its
     plan.md. Adding one means dropping the oldest.
   - `## Open Issues` holds unresolved items only — **delete** them when resolved. No
     strike-through history.
   - `## What's Next` holds open items plus a single launch tracker — delete completed ones.
   - Architectural decisions go in the `ai/blueprint.md` changelog, not a table in context.md.
   - Prefer a pointer over a restatement — link `ENHANCEMENTS.md`, `plan.md`, `blueprint.md`.
   - Keep the durable `## Key Facts` reference core (commands, toolchain gotchas) to what
     nearly every session needs. A gotcha that belongs to one area goes in that area's section of
     `ai/key-facts.md` — never read at session start, read by section before touching the area —
     and the index under `## Key Facts` names the area. Prune only superseded entries.
   - History worth keeping but not worth re-reading lives in `ai/context-archive.md` — created
     lazily, never in the session-start read list. If context.md has already grown into a log,
     run `/ai:context-pare-down`.

2. `ai/enhancements/ENHANCEMENTS.md` — the status board. Update the row whenever an
   enhancement changes state (started, completed, or newly added), and move it into the
   matching status section so the board stays grouped — 🔄 In Progress and 🔵 Not Started
   on top, ✅ Complete collapsed at the bottom. When an idea is promoted to an enhancement,
   strike it through in the Ideas section and delete its file from `ai/enhancements/ideas/`.
   Run `ai/enhancements/status.sh` for the same board in the terminal.

3. **When completing an enhancement** — run an impact scan before closing it out:
   - Read all Not Started and In Progress enhancement plan.md files
   - Read all idea files in `ai/enhancements/ideas/`
   - If the completed work changes scope, approach, or assumptions for any of them,
     add a brief note directly to that file

4. **When picking up a Not Started enhancement** — confirm the plan still holds before
   implementing. Check what's been completed since the plan was written and flag any
   mismatches before writing code.

5. **The release changelog is `CHANGELOG.md`** (the one the Tessera app shows on update). The framework's lowercase
   `changelog.md` is not used here — on macOS the two names are the same file.
