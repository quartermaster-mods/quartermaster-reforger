# Quartermaster (QM): notes for Claude Code

## Project

- Arma Reforger mod (Enfusion engine, Enforce Script). Three add-ons in this repo: `QM_Core`, `QM_Muster` (from M7) and `QM_MCFCompat` (M8, parked until MCF offers a query API).
- Design: `docs/DESIGN.md`, exported from the Claude Doc "Quartermaster (QM) – Design 1.2", which stays the source. Change the doc first, then export it again. Claude owns technical decisions; scope and priorities stay with Ben.
- Local folder: `~/arma/quartermaster`, its own Git repo (ignored by the outer `~/arma` repo). The add-on folders are symlinked into Workbench's `addons` folder in the Proton prefix, like the Silence PVE mods.
- Workbench is only started through Steam. Before any Workbench API call, check that port 5775 is listening.
- We work as a tandem. Ben runs Workbench (via Proton on CachyOS), compiles, tests and publishes; Claude reads logs directly where it can. Claude writes and edits scripts, configs, docs, translations and test checklists.
- Everything in the repo is English: code, identifiers, comments, commit messages, docs, JSON keys. Talk to Ben in German.

## Hard rules

1. QM Core depends on nothing but Arma Reforger. Never reference MCF or any other mod's classes from QM Core or QM Muster; MCF calls live only in `QM_MCFCompat`. We play nice with others: other mods plug in through provider interfaces and `QM_Api` (one source of truth per subsystem, chosen in `sources.*`); QM never takes over a subsystem another mod owns unless the admin says so. Keep the public API additive after 1.9.0.
2. Server-authoritative: loadouts, checks and costs are applied on the server. The client only displays and hides.
3. No statically initialized tables or large static arrays (script init budget of large modsets). Load data from JSON at runtime.
4. Prefix everything with `QM_`: classes, prefabs, mission header fields (`m_sQM_...`), string keys (`QM_...`).
5. Do not create or hand-edit `.meta`, `.gproj` or GUIDs. Ben creates new resources (prefabs, configs, layouts) in Workbench; Claude edits their text afterwards.
6. Do not guess engine APIs. Check every vanilla class or method in the game's script sources before using it (Claude reads the .pak files directly through the arga-enfusion tools; `ref/` holds local copies if needed) and cite file and line in the design or the commit. Mark anything unverified with `// TODO(verify-api)`. Example of a wrong guess caught in the design review: `ValidateItemRequest` is only the engine's distance check, not a hook; the server-side take check lives in `SCR_ResourcePlayerControllerInventoryComponent.RpcAsk_ArsenalRequestItem_`.
7. Never commit `ref/` (vanilla or third-party scripts, not our license) or `testdata/` (real Identity IDs, slot lists).
8. Use `modded class` only where needed, keep overrides small and call `super`.
9. After applying a loadout, always compare the target state with the actual state and log mismatches.
10. Console first: most players are on Xbox or PS5. Use vanilla menus (deploy menu, action menu) wherever possible; every player action must work with a controller in at most two steps. Keep downloads small, mostly scripts, because console mod storage is limited. Consoles only load mods from the Workshop, so console test builds are unlisted Workshop versions.
11. Engine string limits (10 December 2026, group server): `string.Substring` returns at most 8191 characters and `string.Format` cuts its result at about 8000. Texts that grow with the modset or the group (loadouts, rule profiles, item lists, network payloads) never go through either: cut with `QM_Str.Slice`/`QM_Str.Tail`, split with `Split`, join with `+`. `Format` only for short pieces. The self-test `QM_SelfTest_LongStrings` must pass; extend it when a new long text path is added. Server-owner texts that can grow travel as `QM_Message` (fields packed, sent in parts; `QM_SendToOwner`/`QM_SendToServer` on the player controller), never as one RPC string.

## Workflow

- One milestone at a time (roadmap in `docs/DESIGN.md`). Release 1.9.0 is M1 to M5; locker menu and further cost modes come in M6, QM Muster in M7. Name planned work by milestone, not by version: its number depends on the Reforger version and on fixes released before it. Use plan mode before touching engine behavior.
- Small steps: write one file, Ben compiles, then continue.
- Logs: ask for filtered output, not whole files, e.g. `grep -E "SCRIPT|ERROR|QM_" console.log | tail -n 200`.
- After each change, tell Ben exactly what to test (Workbench, Peer Tool or dev server).

## Git

- Branch `main`; short-lived branches per milestone if useful (`m1-prototype`).
- Small commits, message style `area: change` (for example `core: apply loadout on server`).
- Never push, tag or rewrite history without Ben's explicit OK.
- Tags: `v0.x.y` during development, `v1.9.0` for the first release, then `v1.9.1` and so on.

## Versioning

`<Reforger major>.<minor>.<release>` (Ben, 6 December 2026): the first two numbers follow the Reforger version, the last counts QM releases on it, features and fixes alike; first release `1.9.0`, a new Reforger version starts again at `.0` (for example `1.10.0`). All add-ons share one number. Update `CHANGELOG.md` with every user-visible change. `CHANGELOG.de.md` is the German version for German communities (an exception to the English-only rule, like the German README section): it translates every entry, uses the German game strings from `translations/qm_strings.csv` for quoted UI texts, keeps config keys as they are and writes "Vanilla" capitalized (a noun in German, Ben, 6 December 2026). Update it with each release at the latest; no release tag without the German section.

## Localization

Source of truth: `translations/qm_strings.csv` (UTF-8, one column per game language, the 13 languages Arma Reforger offers; rules in `translations/README.md`). English is the source, German is reviewed, the others are drafts until a native speaker reviews them. No hardcoded user-facing text in scripts. The runtime string tables (`QM_Core/Language/qm_localization.<lang>.conf`) are generated from the CSV with `tools/qm_strings.py`.

## Token economy

- Opus for engine work, API questions and design decisions; Sonnet (`/model sonnet`) for bulk edits, JSON, CSV and docs. `opusplan` if usage gets tight.
- `/clear` between unrelated tasks; keep this file short.
