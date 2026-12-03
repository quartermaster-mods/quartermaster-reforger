# Quartermaster (QM) – Design 1.1

1 December 2026 · Ben

This is version 1.1 of the Quartermaster design. Version 1.0 was frozen on 1 December 2026; 1.1 adds console-first usability the same day, because most players of the first target group play on console. It is the single source for implementation; the decision history stays in the German working document. The same day, every API assumption was checked against the vanilla scripts and corrected where it was wrong.

## Summary

Quartermaster (QM) lets players pick a role in the vanilla deploy menu, spawn with a base kit, and take their real gear either from arsenal crates that only show what the role allows or as a ready-made loadout from a locker via the action menu. It works for any group and faction, depends on no other mod, and applies everything on the server.

| Add-on | Scope | Depends on |
| --- | --- | --- |
| QM Core | Roles, base kit, spawn rules, arsenal whitelist, loadout locker, cost modes | Arma Reforger |
| QM Muster | Slot list (ORBAT) from an HTTPS URL, squads, Game Identity mapping, reserve role, player history | QM Core |
| QM MCF-Compat | Optional bridge to the Milsim Creator Framework with selectable operation modes | QM Core, MCF |

- **Agnostic:** Reforger standard for any group and faction; items from all loaded mods are discovered automatically and released by the admin.
- **No dependencies:** QM Core needs only Arma Reforger. MCF is detected at runtime and reached only through the optional bridge.
- **Server-authoritative:** loadouts, checks and costs run on the server; clients only display and hide.
- **Small footprint:** no statically initialized tables, so large modsets keep their script init budget.
- **English first:** code, docs and default strings in English; German is the first translation.
- **Console-first:** vanilla menus wherever possible; every player action takes at most two steps with a controller.

The first release 9.0.0 covers M1 to M5: QM Core with locker, roles, spawn rules, arsenal whitelist and the cost modes Auto and Free. It takes about 77–171 hours, with Ben and Claude Code working as a tandem. The locker menu and the other cost modes follow in 9.1.0, QM Muster in 9.2.0, QM MCF-Compat after Gate 2.

## Requirements

| Requirement | Priority | Note |
| --- | --- | --- |
| Group- and faction-agnostic | Must | No dependencies on other mods |
| Loadouts defined centrally (name, faction, gear) | Must | Editable without republishing the mod |
| Locker placeable in the World Editor, chosen via the action menu | Must | Crate, rack or similar |
| Instant gear swap | Must | Loadout applied over the current gear; old gear is fully replaced, nothing is dropped |
| Server-authoritative | Must | Dedicated server, join in progress, no client exploits |
| Role catalog with default roles, extendable by the admin | Must | roles.json; new roles without a mod update |
| Role selection in the deploy menu, spawn with base kit | Must | Default base kit: the faction rifleman's clothing plus radio, map and compass |
| Spawn rules | Must | Fixed spawn point for respawn and join in progress; otherwise deploy menu; optional role lock and radio backpack spawn |
| Roles enabled per mission | Must | roles.json, mission header, GM game settings |
| Arsenal whitelist per role | Must | Only allowed items visible and takeable: weapons, ammo, radios, tools, clothing, equipment |
| Mod items detected automatically | Must | Items of the own faction from all loaded mods |
| Disallowed items hidden | Must | “Locked” display as a fallback switch |
| Category release with optional single-item list | Must | An MG role sees all MGs or only the listed ones |
| Cost mode configurable | Must | Default “Auto” |
| GM rights set in config.json | Must | The admin decides what a GM may do |
| License APL-SA | Must |  |
| Console-first usability | Must | Every player action works with a controller in at most two steps; vanilla menus wherever possible |
| Console-compatible | Must | Small, mostly script-only download; console storage and performance limits differ from PC |
| Ammo matching the allowed weapons | Should | Derived from the weapons, not maintained by hand |
| ORBAT add-on (QM Muster) | Should | Slot list from a URL, Identity mapping, spawn at a defined point |
| Player history | Should | Identity ID, account name, display name; updated, never deleted |
| Locker placeable by the Game Master | Should | Including which loadouts it offers |
| Locker preview | Should | Optional menu, off by default; item list first, 3D view later |
| Faction filter, cooldown and log | Should | Against spam and gear duplication |
| No statically initialized tables | Should | Script init budget |
| Localization by client language | Should | English default, German first translation |
| Capture rights configurable (admin, GM) | Could | First stage: admin via config.json |
| Whitelist editor in the GM | Could | After the first release |
| Whitelist on pickup and looting | Should | M4, off by default (`arsenal.guardPickups`) |
| Block items of other factions (weapons and their ammo; clothing) | Should | M4, both off by default (arsenal.enemyWeapons, arsenal.enemyClothing) |
| Roles and item rules from MCF | Could | QM MCF-Compat, backlog after the first release and Gate 2 |
| Role names per language set by the admin | Could | Backlog after 9.0.0. Until then the role name in roles.json is a string table key (translated per player, used by the default catalog) or plain text (shown as written) |

## Architecture

The server owns all data and decisions; each client only receives what it needs to show its own role.

![Architecture: client and server](img/architecture.png)

| Runs on | Component | Job |
| --- | --- | --- |
| Server | Server registry (game mode component) | Loads the JSON files, holds roles, loadouts and rules, writes the log |
| Server | Player role state | Role, squad and lock per player; survives respawn, not a restart |
| Server | Loadout applier | Applies the loadout string over the current gear, resets role labels, compares target and actual state |
| Server | Arsenal check | Rejects takes the role does not allow |
| Server | Cost service | Applies the cost mode |
| Server | Providers | Permissions, roles and item rules: QM's own, or MCF's through the bridge |
| Server | Muster service (QM Muster) | Fetches and parses the slot list, maps Identity IDs |
| Client | Arsenal filter | Hides disallowed items using the rule profile of the own role |
| Client | Locker actions and menu | Shows offered loadouts and the preview list |
| Client | Deploy menu entries | Shows the roles the server offers |

**Messages between client and server:**

| Direction | Message | When |
| --- | --- | --- |
| Server → owner | Role and rule profile | On role change, spawn and join in progress |
| Client → server | Locker slot action (a user action that runs on the server) | Player picks a loadout (M2) |
| Client → server | Select loadout, request preview | Locker menu (M6) |
| Server → owner | Preview item list | Answer to a preview request |
| Client → server | GM commands: reload slot list, assign or release a slot, change a role | Checked against the GM rights in config.json |
| Server → owner | Notification (string key and parameters) | Refusals, role assignment, results of GM commands |
| Server → all | Role slot table: role ID, name, faction and active flag per deploy menu slot | Replicated at start, on change and on join in progress |

The client never receives the JSON files. It gets the rule profile of its own role (categories plus allow and deny lists) and evaluates it against the item database, which every machine builds from the same loaded mods. The server checks every take again. Player state sits on a component of the player controller, so it survives respawns and owner messages have a fixed target. On join in progress the server sends role and profile as soon as the player controller is ready; locker data replicates with the locker.

The deploy menu is the one place where server and client must hold the same list: `SCR_LoadoutManager` replicates a player's choice only as an index into `m_aPlayerLoadouts`. QM therefore adds a fixed pool of role slots on every machine in the same order and replicates only which role each slot shows (section Roles, spawn and restart).

## Classes per add-on

The responsibilities are binding; class names may still change during implementation. As built in M2: QM needs no component on the game mode prefab, so it works with any game mode; a modded SCR\_BaseGameMode loads the server files in OnGameStart, and the registry is a set of lazily created server singletons (QM\_Config, QM\_LoadoutStore, QM\_LockerService, QM\_CostService). Owner messages are RplRpc methods on a modded SCR\_PlayerController, which every player has. Until GM placement (M6), a locker offers the loadouts of the player's faction in file order; per-locker lists come with QM\_LockerComponent.

**QM Core**

| Class | Kind | Job |
| --- | --- | --- |
| `QM_ServerRegistryComponent` | Game mode component | Loads data at start, central access point |
| `QM_Config`, `QM_ConfigLoader` | Data classes | Read and validate config.json and the mission header |
| `QM_LoadoutStore`, `QM_RoleStore`, `QM_RuleStore` | Data classes | loadouts.json, roles.json, whitelist.json |
| `QM_PlayerControllerComponent` | Player controller component | Role state, owner messages |
| `QM_LockerComponent` | Entity component | Offered loadouts, faction, replicated names |
| `QM_LockerSlotAction` | User action | One locker slot (M2) |
| `QM_CaptureLoadoutAction`, `QM_CaptureBaseKitAction` | User actions | Capture the current gear as a loadout or as a role's base kit |
| `QM_LoadoutApplier` | Service | Apply over current gear, faction and character prefab check, role labels, target and actual check |
| `QM_CostService` | Service | Cost modes |
| `QM_ItemDatabase` | Service | Scans the arsenal catalogs of all loaded mods, classifies items by arsenal type and by their components (radio, optic, bipod, tool) |
| `QM_RuleEngine` | Service | Evaluates a rule profile, derives ammo |
| `QM_ArsenalFilter` | Client hook (modded inventory UI) | Hides disallowed items in SCR\_InventoryStorageBaseUI.GetAllItems and in its override in SCR\_InventoryOpenedStorageArsenalUI |
| Modded SCR\_ResourcePlayerControllerInventoryComponent | Server hook | Role check in `RpcAsk_ArsenalRequestItem_` before `super`; every arsenal take of the inventory menu ends there |
| Modded `SCR_LoadoutManager` | Deploy menu hook | Fixed pool of role slots, GetPlayerLoadoutsByGroup override, limits and role lock (QM\_CanTakeRole, same check on server and client) in IsLoadoutAvailable and `CanAssignLoadout_S` |
| QM\_RoleSlotLoadout | Loadout class (SCR\_FactionPlayerLoadout) | One deploy menu slot; name, faction and availability come from the replicated role slot table |
| QM\_RoleService, QM\_BaseKit | Services | Server: builds the role slot table from roles.json, resolves spawn and icon prefabs, holds the role locks; applies the base kit and the role labels after spawn |
| Modded SCR\_LoadoutButton, SCR\_LoadoutRequestUIComponent | Client UI hooks | Role icons from the faction's character catalog; rebuild the deploy menu list when role counts change |
| `QM_SpawnPointComponent` | Entity component | Spawn point with an ID |
| `QM_PermissionProvider`, `QM_RoleProvider`, `QM_ItemRuleProvider` | Base classes | Exchangeable providers; QM defaults included |
| `QM_AddonDetector` | Service | Detects MCF and the bridge via `GameProject.GetLoadedAddons` |
| QM\_CompatGuard | Service | Detects loadout editor mods that spawn items past the arsenal (Bacon Loadout Editor, WCS Loadout Editor) by add-on GUID and logs a warning at start |
| QM\_InventoryGuard | Service | Server: checks every item that enters a player's inventory against the role's whitelist, whatever put it there (arsenal, loadout editor mods such as Bacon, with arsenal.guardPickups also pickups) and, if enabled, against the faction (arsenal.enemyWeapons, arsenal.enemyClothing); removes disallowed items and notifies the player. Engine hook verified in the paks before M4 starts |
| `QM_Log`, `QM_Notify` | Helpers | Log lines, player notifications |
| `QM_EditorAttributes` | GM attributes | Cost mode, active roles, offered loadouts |

**QM Muster**

| Class | Kind | Job |
| --- | --- | --- |
| `QM_MusterService` | Game mode component | Schedule, fetch via `RestContext`, keep the last valid list |
| `QM_SlotListParser` | Service | Validates and parses in chunks over several frames |
| `QM_Orbat` | Data classes | Squads, slots, reservations |
| `QM_MusterRoleProvider` | Provider | Roles and squads from the slot list |
| `QM_PlayerHistory` | Service | player-history.json |
| `QM_MusterEditorActions` | GM actions | Reload, assign, release |

**QM MCF-Compat**

| Class | Kind | Job |
| --- | --- | --- |
| `QM_MCF_RoleProvider`, `QM_MCF_ItemRuleProvider` | Providers | Roles, kits and item rules from MCF |
| `QM_MCF_ModeController` | Service | Operation modes, startup conflict check, fallback |

## Data files and schemas

All server files live in `$profile:Quartermaster/` and never leave the server. Common rules:

- Every file has a `version` field, starting at 1. QM migrates older versions and refuses newer ones with a log error.
- IDs use lowercase letters, digits, `_` and `-`, up to 32 characters.
- A file that fails validation is not loaded; QM keeps the built-in defaults or the last valid state and logs the error.

**loadouts.json**

```json
{
  "version": 1,
  "gameVersion": "1.9.0.42",
  "loadouts": [
    {
      "id": "us_rifleman",
      "name": "Rifleman",
      "faction": "US",
      "characterPrefab": "<character prefab the loadout was captured on>",
      "roles": ["rifleman"],
      "cooldownSec": 60,
      "cost": 0,
      "data": "<loadout string from the capture action>"
    }
  ]
}
```

`gameVersion` shows after a game update which loadouts were captured with an older version. `cooldownSec` overrides the default from config.json; `cost` is only used in the Fixed cost mode.

**roles.json**

```json
{
  "version": 1,
  "roles": [
    {
      "id": "medic",
      "name": "#AR-Role_Medic",
      "faction": "*",
      "active": true,
      "whitelist": "medic",
      "limit": 1,
      "iconLabel": "ROLE_MEDIC",
      "aliases": ["#AR-Role_CombatMedic"],
      "vanillaRole": "ROLE_MEDIC",
      "characterPrefab": "",
      "baseKits": [
        { "faction": "US", "characterPrefab": "<prefab it was captured on>", "data": "<loadout string>" }
      ]
    }
  ]
}
```

- `id`: a-z, 0-9, `_` and `-`, up to 32 characters, unique. `name`: a string table key (translated per player; the default catalog uses the vanilla role keys) or plain text, without `|` or line breaks.
- `faction`: a faction key, or `*` for every playable faction. `active: false` removes the role from the deploy menu without deleting it.
- `limit` (0 = none) only takes effect when config.json sets `roles.limitScope` to `group` or `faction`.
- `iconLabel` (an `EEditableEntityLabel` such as `ROLE_MEDIC`) picks the deploy menu icon from the faction's character catalog, which exists in every game mode, also where the game mode has no role loadouts (Conflict).
- `aliases` are other names of the role: names of vanilla loadouts, so QM finds the faction's matching character, and foreign role names, for example from MCF.
- `characterPrefab` sets the spawn character. Empty: the faction's vanilla loadout with the role's name, else with the first matching alias, else the faction's first vanilla loadout.
- `vanillaRole` names the matching vanilla specialist label (`ROLE_MEDIC`, `ROLE_SAPPER`). The label makes the character faster at the specialist actions, it unlocks nothing: anyone with the tool can build or treat, a qualified character does it 1.5 to 4 times as fast (`m_fQualifiedPersonnelBonusUseSpeedFactor`, for example SCR\_CampaignBuildingBuildUserAction.c:5). A loadout string carries the labels of the character it was captured from, so QM resets them from the role after every applied loadout (SetCustomCharacterLabels\_S).
- `baseKits`: one loadout string per faction (`*` for every faction without its own entry), written by the locker action or by hand. Without an entry for the character's faction QM builds the base kit automatically (section Roles, spawn and restart).

**whitelist.json**

```json
{
  "version": 1,
  "unclassified": "deny",
  "profiles": {
    "mg": {
      "primary":     { "categories": ["mg"], "allow": ["<MG3 RIS prefab>", "<MG5 prefab>"] },
      "secondary":   { "categories": ["pistol"] },
      "ammo":        "derived",
      "attachments": { "categories": ["optic", "bipod"] },
      "clothing":    { "categories": ["uniform", "vest", "helmet", "backpack"] },
      "equipment":   { "categories": ["medical", "grenade"], "deny": ["<40 mm grenade prefab>"] },
      "radio":       { "allow": ["<squad radio prefab>"] },
      "tools":       { "allow": ["<shovel prefab>", "<wire cutter prefab>"] }
    }
  }
}
```

QM categories: rifle, mg, pistol, launcher, sniper, grenade, explosive, optic, bipod, attachment, uniform, vest, helmet, backpack, radio, medical, tool, misc. Most map to the vanilla arsenal item type (`SCR_EArsenalItemType`): rifle to `RIFLE`, mg to `MACHINE_GUN`, sniper to `SNIPER_RIFLE`, launcher to `ROCKET_LAUNCHER`, grenade to `LETHAL_THROWABLE` and `NON_LETHAL_THROWABLE`, medical to `HEAL`, uniform to `TORSO`, `LEGS`, `FOOTWEAR` and `HANDWEAR`, vest to `VEST_AND_WAIST`, helmet to `HEADWEAR`. The enum has no optic, bipod, handheld radio, tool or grenade launcher: those sit in `WEAPON_ATTACHMENT` or `EQUIPMENT`, so QM tells them apart by the item's components. The mapping table is fixed in M4. A group is either an object with categories, allow and deny, or "derived" for ammo. `characterPrefab` in loadouts.json is written by the capture action; QM applies a loadout only to compatible characters (section Loadout locker).

**player-history.json** (QM Muster)

```json
{
  "version": 1,
  "players": {
    "<identity-id>": {
      "firstSeen": "2026-12-01T18:04:11Z",
      "lastSeen": "2026-12-05T21:30:02Z",
      "accountName": "<account name>",
      "displayName": "Ben",
      "platform": "PC",
      "previousNames": []
    }
  }
}
```

Written on join and on name change; entries are updated, never deleted. Times are UTC in ISO 8601.

**Slot list** (QM Muster, plain text from a URL)

```text
#QM-MUSTER 1
squad|alpha|Platoon 1 / Squad Alpha|size=8|spawn=lz_north
slot|alpha|sl|<identity-id>|Ben
slot|alpha|mg|<identity-id>,<identity-id>|Max
slot|alpha|medic||
```

- The first line must be exactly `#QM-MUSTER 1`. Later lines starting with `#` are comments; empty lines are ignored.
- `squad|<squad id>|<display name>|<options>`: options are `key=value`, currently `size` and `spawn`.
- `slot|<squad id>|<role id>|<identity ids>|<display name>`: several Identity IDs are separated by commas, because one person can have one ID per game-platform combination. An empty ID field marks a free slot.
- Fields are separated by `|`; names may not contain `|`. Identity IDs must have UUID format.
- Unknown squads, roles and spawn points are dropped and logged.

## Configuration

config.json holds every server setting; a missing key takes its default.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `version` | int | 1 | Schema version |
| `mode` | string | `standalone` | `standalone`, `mcf` (MCF primary) or `advanced` |
| `advanced.identity`, `advanced.squadsRoles`, `advanced.spawn`, `advanced.kits`, `advanced.itemRules` | string | `qm` | Owner per subsystem, `qm` or `mcf`; only read in advanced mode |
| `mcf.itemRuleSource` | string | `mcf` | Item rules in MCF primary mode: `mcf` or `qm` |
| `mcf.itemRuleFallback` | string | `lockAll` | If MCF rules are not readable: `lockAll`, `qmRules` or `unfiltered` |
| `gm.rights` | string or list | `all` | `all`, `none`, or a list of functions: `placeLocker`, `editLocker`, `captureLoadout`, `saveBaseKit`, `reloadMuster`, `assignSlot`, `releaseSlot`, `changeRole`, `setCostMode`, `setActiveRoles` |
| `capture.allowed` | string | `admin` | Who may capture loadouts and base kits: `admin`, `gm`, `both`, or `everyone` (test servers only) |
| `cost.mode` | string | `auto` | `auto`, `free`, `conflict`, `supplies` or `fixed`; conflict, supplies and fixed from 9.1.0 |
| `locker.defaultCooldownSec` | int | 60 | Wait time between two loadouts per player |
| `locker.slots` | int | 12 | Slot actions per locker in the action menu, at most 12 |
| `locker.menu` | bool | false | Locker menu with item list preview (M6); off: action menu only |
| `roles.limitScope` | string | `none` | Role limits: `none`, `group` or `faction` |
| `roles.lockAfterFirstChoice` | bool | true | Role lock after the first choice |
| `roles.reserveRole` | string | `reserve` | Role for players without a slot in ORBAT mode |
| `spawn.respawnPoint` | string | empty | Spawn point ID for respawns; empty: deploy menu |
| `spawn.joinPoint` | string | empty | Spawn point ID for join in progress; empty: same as respawn |
| `spawn.joinOptions` | string | `none` | Extra choice on join: `none`, `deployMenu` or `radioBackpack` |
| `spawn.radioBackpackScope` | string | `group` | Radio backpacks of the own `group` or the whole `faction` |
| `arsenal.display` | string | `hide` | Disallowed items: `hide` or `locked` |
| `arsenal.unclassified` | string | `deny` | Items without an arsenal entry: `deny` or `allow` |
| `arsenal.adminCatalog` | list | empty | Prefabs added to the item database by hand |
| `arsenal.guardPickups` | bool | false | The inventory guard also checks items picked up from the ground, the dead and vehicles. Off: only newly spawned items (arsenal, loadout editor mods, locker) are checked |
| `arsenal.enemyWeapons` | bool | false | Players may not take or pick up weapons of another faction, nor their ammo, from any source (arsenal, loot, ground) |
| `arsenal.enemyClothing` | bool | false | Players may not wear uniforms, vests and helmets of another faction (no disguise) |
| `muster.enabled` | bool | false | QM Muster on or off |
| `muster.url` | string | empty | HTTPS URL of the slot list |
| `muster.allowedDomains` | list | empty | Domains the URL may point to; empty: nothing is fetched |
| `muster.intervalSec` | int | 300 | Refresh interval in seconds, at least 60 |
| `muster.emptySlots` | string | `keep` | `keep`, `latecomers` or `freeChoice` |
| `muster.missingHolder` | string | `reserve` | `reserve` keeps the slot; `free` lets others switch in and the GM assign |
| `log.level` | string | `info` | `error`, `warn`, `info` or `debug` |

```json
{
  "version": 1,
  "mode": "standalone",
  "gm": { "rights": "all" },
  "cost": { "mode": "auto" },
  "roles": { "limitScope": "none", "lockAfterFirstChoice": true },
  "spawn": { "respawnPoint": "main" },
  "arsenal": { "display": "hide", "unclassified": "deny" },
  "muster": { "enabled": true, "url": "https://example.org/qm/slots.txt", "allowedDomains": ["example.org"], "intervalSec": 300 }
}
```

**Mission header** (`game.gameProperties.missionHeader` in the server config). Only flat fields, because subconfigs created there lose their defaults ([T184217](https://feedback.bistudio.com/T184217)).

| Field | Type | Overrides |
| --- | --- | --- |
| `m_sQM_CostMode` | string | `cost.mode` |
| `m_sQM_ActiveRoles` | string, comma-separated role IDs | `active` in roles.json |
| `m_sQM_RespawnPoint` | string | `spawn.respawnPoint` |
| `m_sQM_MusterUrl` | string | `muster.url`; the domain must still be on the allowlist |
| `m_iQM_MusterIntervalSec` | int | `muster.intervalSec` |

**Precedence:** GM game settings, then mission header, then config.json, then built-in defaults. Operation mode, advanced owners, GM rights and the domain allowlist can only be set in config.json.

## Roles, spawn and restart

Roles are chosen in the vanilla deploy menu, or assigned by the slot list when QM Muster runs.

**Deploy menu integration:**

- At start, QM appends a fixed pool of 64 role slots (`QM_RoleSlotLoadout`) behind the vanilla loadouts in `SCR_LoadoutManager.m_aPlayerLoadouts` (protected array, via modded class), on the server and on every client in the same order. The loadout manager replicates a player's choice only as an index into this list, so slots are never added, removed or reordered at runtime. Only a slot table replicates, one line per slot: faction, role ID, name, spawn prefab, icon prefab, limit. The pool is filled faction by faction, so a full pool drops whole factions last (logged as `QM_Roles_PoolFull`); the default catalog uses 40 slots for the four Conflict factions.
- While QM offers roles for a faction, the faction's vanilla loadouts are hidden and refused.
- The spawn prefab comes from `characterPrefab` or the faction's vanilla loadouts (section Data files); the icon comes from the faction's character catalog (`iconLabel`), read by a modded `SCR_LoadoutButton.GetUIInfo`. `OnLoadoutSpawned` (server, SCR\_BaseGameMode.c:1481) applies the base kit and the role labels.
- `GetPlayerLoadoutsByGroup` is overridden. The deploy menu uses it instead of `GetPlayerLoadoutsByFaction` as soon as the player is in a group and the faction has group roles configured (SCR\_LoadoutRequestUIComponent.c:272), which the vanilla Conflict factions do; without the override, QM roles disappear for players in a group.
- **Limits and lock:** vanilla replicates every player's chosen loadout to all machines (`m_aPlayerLoadoutInfo`, SCR\_LoadoutManager.c:14), so server and client run the same check. A role is full when the connected players holding it (chosen, spawned or not) reach its limit, counted in the player's group (`group`; no group, no limit) or faction (`faction`). With `roles.lockAfterFirstChoice` the first spawn locks the player to that role until the server restarts, keyed by identity ID, or by player name on a server without backend connection, so the lock survives a reconnect.
- The vanilla deploy menu skips unavailable loadouts (SCR\_LoadoutRequestUIComponent.c:285), so full and locked-out roles are hidden, and `CanAssignLoadout_S` refuses them on the server (`QM_Role_Refused`). Vanilla never rebuilds the list while the menu is open (`OnLoadoutsChanged` is empty, line 218); QM rebuilds it when role counts change. A GM function to lift a lock follows with the GM rights (`changeRole`, M6).

**Default catalog:** squad leader, team leader, rifleman, MG gunner, grenadier, medic, radio operator, engineer, anti-tank, marksman, each for every playable faction (`faction: "*"`). The names are vanilla string table keys, so the deploy menu shows them in every game language without QM strings. Medic and engineer carry the vanilla labels `ROLE_MEDIC` and `ROLE_SAPPER`. The admin edits or extends the catalog in roles.json; new roles need no mod update.

**Base kit, three tiers:**

1. **Automatic (default):** the spawned character keeps top, trousers, shoes and dog tags, plus the first radio, map and compass it carries; they stay where they are, and are spawned again if their container was removed. Everything else goes, including the contents of the kept clothing. Items the inventory refuses to delete (players carry `PersonalBelongings_US`) stay and are logged.
2. **Captured in game** (recommended for less experienced admins): dress at the arsenal, then choose “Save as base kit: \<role>” at the locker (`capture.allowed`). QM writes the loadout string for the player's faction into `baseKits` in roles.json.
3. **Advanced:** a loadout string in `baseKits` by hand, per faction or `*`, for example as a config mod, or a different spawn character via `characterPrefab`.

A stored kit that does not fit the character (another prefab, a broken string) falls back to the automatic kit, so nobody spawns with the full prefab gear.

**Spawn rules:**

| Situation | Default | Options |
| --- | --- | --- |
| First spawn with an ORBAT slot | At the squad's spawn point or the default spawn point, without deploy menu |  |
| First spawn without an ORBAT slot | Without ORBAT: deploy menu with role choice; with ORBAT: reserve role | Lock the role after the first choice (default: on) |
| Respawn | At the fixed spawn point set by the admin | Without a spawn point: deploy menu; with an ORBAT role only the own role is selectable |
| Join in progress | At the defined point; the GM handles the rest | Deploy menu or radio backpacks as spawn (default: own group, optionally whole faction) |
| Role changes during the mission | Arsenal, locker and whitelist follow the new role at once; equipment stays |  |

Spawn points are a QM prefab with an ID, for example `main` or `lz_north`, referenced from config.json, the mission header and the slot list.

**Restart:** role choice, role lock and cooldowns last until the server restarts. Slot assignments and reservations are rebuilt from the slot list.

## Arsenal whitelist

Disallowed items are hidden in every arsenal crate and blocked on the server; a “locked” display stays available as a fallback switch. Hiding starts from `SCR_InventoryStorageBaseUI.GetAllItems()`, and its override in SCR\_InventoryOpenedStorageArsenalUI; QM filters both results, because both list the arsenal's prefabs.

**Rule model:**

1. Each role points to a profile with the groups primary, secondary, ammo, attachments, clothing, equipment, radio and tools.
2. Each group releases categories. Items are classified by their arsenal entry (`SCR_ArsenalItem.GetItemType()` and `GetItemMode()`).
3. An `allow` list restricts a group to those prefabs, for example MG3 and MG5 instead of all MGs.
4. `deny` removes single prefabs, also from released categories.
5. Ammo is derived: magazines whose `BaseMagazineWell` fits a muzzle of an allowed weapon. The MG role sees belts, no rifle magazines.

   The magazine wells are read from the prefab sources, because `GetMagazineWell()` only works on spawned entities.
6. Items without an arsenal entry, common for mod content, follow `arsenal.unclassified` (default: deny) and can be added by prefab.

   Vanilla arsenal crates already refuse items without a catalog entry on take, so this switch matters for locker loadouts, captures and the admin catalog.

**Enforcement:**

| Path | Solution |
| --- | --- |
| Taking from an arsenal crate | Server: role check in a modded `SCR_ResourcePlayerControllerInventoryComponent.RpcAsk_ArsenalRequestItem_` before calling `super`; all five take paths of the inventory menu end in this RPC. `ValidateItemRequest` is only the engine's distance check and cannot be hooked. Client: filter in the arsenal view |
| Vanilla save and load loadout, respawn with a saved loadout | Checked against the role on save and load; disallowed items are removed |
| Loadouts of the QM locker | Checked against their roles at server start; mismatches become admin warnings |
| Picking up from the ground, from the dead, from vehicles | Free by default, so a rifleman can take over a fallen gunner's MG. With arsenal.guardPickups on, QM\_InventoryGuard checks these items too (M4) |
| Items of another faction | Allowed by default. arsenal.enemyWeapons and arsenal.enemyClothing let QM\_InventoryGuard block them from any source, loot included. An item counts as enemy when it is only in another faction's arsenal catalog and not in the player's own; items in no catalog or in several stay allowed, so mod content is not blocked by mistake. Catalog overlaps (FIA) and the ammo link are checked in the paks before M4 |
| Loadout editor mods (Bacon Loadout Editor, WCS Loadout Editor) | They spawn items past the arsenal, so the take check never sees them. QM\_InventoryGuard (M4) checks on the server every item newly spawned into a player's inventory, whatever spawned it, removes disallowed items and tells the player why; QM\_CompatGuard names the detected mods in the log at start |
| Game Master | Exempt |

**Item database:** at server start, and on every client, QM scans the arsenal catalogs of all loaded mods per faction and classifies every item. `arsenal.adminCatalog` adds prefabs that no catalog lists. The database is built at runtime, never as a static table.

## Loadout locker and cost modes

The locker is a QM prefab (crate or rack) with an `ActionsManagerComponent`, an `RplComponent` and a `QM_LockerComponent` that holds the offered loadout IDs and the faction. The Game Master can place it and choose its loadouts through a GM attribute.

- **Standard (from M2):** up to 12 slot actions in the action menu, named at runtime after the offered loadouts. Actions the player may not use are hidden; on cooldown the action shows the remaining time. Taking and capturing a loadout need a one-second hold, as the vanilla “Save loadout” action does, so nobody swaps or overwrites gear by accident; the hold works the same with a controller. Players see “Take loadout: \<name>”, admins “Capture loadout”; the word “Save” stays with the vanilla arsenal action “Save loadout” (respawn loadout), so the two are not confused.
- **Optional menu (M6):** when the admin turns on locker.menu, one action opens a menu with the loadouts allowed for the player's role and a preview as an item list. The action menu stays the standard, because it works the same on console and PC. A 3D view follows later.
- **Capture:** “Capture current gear” writes the player's gear with `SCR_PlayerArsenalLoadout.ReadLoadoutString` into loadouts.json; “Save as base kit for role …” writes it into roles.json. Who may do this is set by `capture.allowed`.

Applying a loadout: the server applies the loadout string with `SCR_PlayerArsenalLoadout.ApplyLoadoutString` over the current gear. The function works slot by slot: items with the same prefab stay, different ones are replaced, and items in slots the loadout does not list are deleted. Old gear is fully replaced without a naked step, and vanilla uses the same function on an already equipped character after spawn. Items in the old backpack or vest are deleted, not dropped. QM adds what vanilla leaves out:

- Faction check before applying, as vanilla does in `OnLoadoutSpawned`.
- Character prefab check: storages are matched by class name plus the GUID of the prefab that defines them, so a loadout captured on another character prefab can fail halfway. Each loadout stores its `characterPrefab`, and QM only applies it to compatible characters.
- Storage list: reading and applying only handle the storage types in `SCR_PlayerArsenalLoadout.ARSENALLOADOUT_COMPONENTS_TO_CHECK`, which only `SCR_ArsenalManagerComponent` fills. QM fills it itself when no arsenal manager runs. Storage types from mods outside that list are neither written nor cleared.
- Role labels: the string carries the character labels of the captured character, such as `ROLE_MEDIC`. QM resets them from the player's role after applying, so a captured loadout never grants another role's perks.

QM does not call ApplyLoadoutString itself but QM\_LoadoutWriter, which rebuilds the same steps from public calls with two changes found in the M2 test: items the loadout does not list are removed before anything is added (vanilla removes them last, so a heavy rocket backpack blocked a grenadier vest), and a failed step names its slot. The current gear is saved first and put back if a step fails, so nobody is left half dressed. The result is compared with the target state and mismatches are logged. Gate 1 confirms the prefab and label cases in the prototype; the fallback stays a character swap.

**Cost modes:**

| Mode | Behavior |
| --- | --- |
| Auto (default) | Conflict detected (`SCR_GameModeCampaign`): like Conflict; otherwise like Free |
| Free | Always free |
| Conflict | Vanilla supply cost, taken from the stock of the Conflict base the locker stands in (inside its radius, owned by the player's faction), the same stock its arsenals use; a locker with its own supply consumer uses that instead. Outside such a base the loadout is refused. QM computes it from the loadout string before applying (`SCR_PlayerArsenalLoadout.ComputeSuppliesCost`), because `GetCharacterLoadoutSupplyCost` only works on an equipped character |
| Supplies | Vanilla calculation in any scenario with a supply stock, for example GM missions with supply crates |
| Fixed | Fixed price per loadout from loadouts.json, taken from the nearest supply stock |

9.0.0 ships Auto and Free; Conflict, Supplies and Fixed follow in 9.1.0. If the stock is too small, the loadout is refused with a notification. A cooldown (default 60 seconds) limits loadouts per player against spam and gear duplication.

## QM Muster

QM Muster reads a slot list from an admin-defined HTTPS URL and assigns squad, role and spawn point by Game Identity ID. The list is treated purely as data and is never executed.

**Fetching and security:**

- HTTPS only, and only domains from `muster.allowedDomains`.
- Up to 1 MB, the limit of the engine's REST interface; QM checks the size first and parses in chunks over several frames.
- A file that is too large or invalid is rejected entirely, never truncated. The last valid list stays active and the error goes to the log.
- Strict format: header line, fixed field count, allowed characters, checked ID format.
- Small blast radius: the list can only assign existing roles, squads and spawn points, and it never grants admin or GM rights. Every change goes to the log as a diff.
- Names are sanitized before display and logging, for example from formatting characters.
- Privacy: the list contains Identity IDs and names. It belongs on an own web server or an unlisted URL, not on a public paste service.
- The admin is responsible for protecting the source.

The list is read at start, every `muster.intervalSec` seconds and when a GM presses “Reload slot list”. On a change only role and squad assignments are updated; equipment stays.

**Behavior:**

| Situation | Default | Option |
| --- | --- | --- |
| Player without a slot | Reserve role: base kit only, everything locked in the arsenal, no locker |  |
| Empty slots | Stay empty | Free for latecomers, or free role choice |
| Role limits | Off | Maximum per role, per group or per faction |
| Slot holder missing or leaving | Slot stays reserved until they return | Free: another player switches in or the GM assigns |
| GM functions | As set in `gm.rights`; without an entry the GM may do everything | Only selected functions, or none |

**Identity:** the server reads the Game Identity ID with `SCR_PlayerIdentityUtils.GetPlayerIdentityId`, which wraps `BackendApi` and also supplies an ID in Peer Tool tests. The ID is only reliable after `OnPlayerAuditSuccess`, so QM assigns slots and decides the first spawn only after that event, as the vanilla spawn logic does. One person can have several IDs, one per game-platform combination, so a slot accepts several. The player history records every ID with first and last visit, account name, display name, platform and previous names; QM never deletes it. Whether display names from name mods can be read is checked in the prototype.

## Operation with MCF

QM stays fully usable on its own. With MCF installed, the admin chooses who owns each subsystem, so no task is ever handled by both.

| Subsystem | QM standalone (default) | MCF primary |
| --- | --- | --- |
| Character and identity | Vanilla | MCF |
| Squads and roles | QM: deploy menu or QM Muster | MCF |
| Spawn flow | QM spawn rules | MCF |
| Role kits and base kit | QM | MCF |
| Item rules | QM whitelist.json | MCF item rules by default, or QM whitelist.json (`mcf.itemRuleSource`); if MCF rules are not readable, `mcf.itemRuleFallback` applies (default: lock everything) |
| Filter in arsenal crates | QM | QM, by MCF role |
| Loadout locker | QM | QM, by MCF role |
| Cost modes | QM | QM |
| Player history | QM Muster | MCF service record; QM Muster optional |

- **Advanced mode:** one owner switch per subsystem, only when the admin explicitly sets `mode` to `advanced`, and only in config.json. Invalid combinations, meaning two systems for one task or a task without a system, are rejected at start. QM then falls back to the matching base mode (with MCF: MCF primary; without: QM standalone) and logs it.
- **Detection without a dependency:** QM Core reads the loaded add-ons with `GameProject.GetLoadedAddons`. The call returns add-on GUIDs, so MCF is matched by GUID, not by name. If MCF runs without the bridge, QM logs a hint and stays standalone. A reference to an MCF class in QM Core would stop servers without MCF from starting, so all MCF calls live in QM MCF-Compat. The bridge depends on QM Core and MCF and therefore loads after both.
- **For admins:** with MCF, add only QM MCF-Compat; the Workshop pulls QM Core as a dependency.
- **Gate 2:** QM MCF-Compat is parked: on 2026-12-03 the MCF author declined an integration and gave no date for an API. M8 stays open as an optional extra add-on and starts only if MCF Identity offers a query API. Until then roles come from the deploy menu or the slot list.

## User interface

QM uses vanilla menus wherever they exist, because most players are on console: every player action takes at most two steps with a controller. The only own screen, the locker menu, is optional. Every screen works with mouse and keyboard and with a gamepad, and every text comes from the string table.

| Place | What the player sees |
| --- | --- |
| Locker (standard) | Up to 12 action menu entries named after the offered loadouts; unusable entries are hidden, on cooldown the entry shows the remaining time |
| Locker menu (M6, optional) | Left: loadouts allowed for the role, with cost and cooldown. Right: preview as an item list grouped by primary, secondary, ammo, attachments, clothing, equipment, radio and tools. Bottom: cost line and “Take loadout”. A 3D view follows later |
| Arsenal crates | Disallowed items are absent (`hide`) or greyed out with a lock (`locked`) |
| Deploy menu | QM roles appear as vanilla loadout entries. Full or locked roles are hidden, because the vanilla menu skips unavailable loadouts |
| Game Master | Locker attribute “Offered loadouts”; player context actions “Assign slot”, “Release slot”, “Change role”; game settings “Cost mode” and “Active roles”; action “Reload slot list”. Each one checks `gm.rights` |
| Notifications | Short vanilla notifications for refusals, role changes and GM results |

## Logging, notifications and string keys

Every message has one key that serves as string key for players and as code in the log, so a log line can be matched to what a player saw.

- **Key scheme:** `QM_<Area>_<Name>`, areas `Locker`, `Role`, `Spawn`, `Arsenal`, `Cost`, `Muster`, `Gm`, `Capture`, `Config`, `Mcf`. Placeholders `%1`, `%2` in the order of the parameters.
- **Log lines** are English only: `[QM][<level>][<area>] <key>: <message>`. They never contain chat or display names unsanitized.
- **Player texts** come from `translations/qm_strings.csv`, English first, German second.

| Key | Shown to | When |
| --- | --- | --- |
| `QM_Locker_Applied` | Player | Loadout equipped |
| `QM_Locker_Cooldown` | Player | Cooldown still running (`%1` seconds) |
| `QM_Locker_WrongRole` | Player | Loadout not allowed for the current role |
| `QM_Locker_WrongFaction` | Player | Locker belongs to another faction |
| `QM_Locker_ApplyMismatch` | Player, admin log | Actual gear differs from the loadout after applying |
| `QM_Cost_NotEnoughSupplies` | Player | Stock too small (`%1` needed, `%2` available) |
| `QM_Role_Assigned` | Player | Role assigned or changed (`%1`) |
| `QM_Role_Full` | Player | Role limit reached |
| `QM_Role_Locked` | Player | Role lock active |
| `QM_Role_Reserve` | Player | No slot in the list: reserve role |
| `QM_Arsenal_Blocked` | Player | Take refused by the server |
| `QM_Capture_Saved` | Admin or GM | Loadout or base kit saved (`%1`) |
| `QM_Muster_Reloaded` | GM, admin log | Slot list loaded (`%1` slots, `%2` changes) |
| `QM_Muster_Rejected` | GM, admin log | Slot list rejected, last valid list stays (`%1` reason) |
| `QM_Gm_NotAllowed` | GM | Function not permitted by `gm.rights` |
| `QM_Config_Invalid` | Admin log | File invalid, defaults or last valid state used (`%1` file) |
| `QM_Mcf_BridgeMissing` | Admin log | MCF loaded without QM MCF-Compat |
| `QM_Mcf_ModeConflict` | Admin log | Invalid advanced combination, fallback used |

## Localization, versioning, license and repository

**Localization:** English is the default, German the first translation; the game picks the client language. The source is `translations/qm_strings.csv` (UTF-8, columns `key,en_us,de_de`). At build time it becomes the `.st` string table, with a small script or the Workbench tool [StringTable Importer & Merge](https://reforger.armaplatform.com/workshop/61B361DAAC593B43); the tool is not a dependency for players. Translators edit the CSV on GitHub and open a pull request. A self-hosted Weblate can follow; the free hosted plans of Weblate and Crowdin require an OSI-approved license, which APL-SA is not.

**Versioning:** the same scheme as WCS. All add-ons share one number and are released together.

| Phase | Number | Meaning |
| --- | --- | --- |
| Development | 0.x.y | x = last finished milestone, y = fix |
| First release | 9.0.0 | First number = Reforger minor version, here 1.9 |
| New features | 9.1.0, 9.2.0 … | Middle number counts feature releases |
| Fixes | 9.1.1, 9.1.2 … | Last number counts patches |
| Next Reforger update | for example 10.0.0 | New first number, the others start again |

The first number never falls: if Reforger moves to 2.x, it keeps counting up, for example to 20.0.0. The Workshop records the exact game version for every mod version.

**License:** [Arma Public License Share Alike (APL-SA)](https://www.bohemia.net/en/licenses/arma-public-license-share-alike): sharing and adapting allowed with attribution, adaptations under the same license, no commercial use, Arma games only.

```text
DISCLAIMER
Quartermaster (QM) is a free hobby project, developed to the best of our
knowledge and belief and provided "as is", without warranty of any kind.
Server operators use it at their own risk. They are solely responsible for
its configuration, for every external source it reads (such as the QM Muster
slot list URL) and for protecting those sources against unauthorised changes.
To the extent permitted by applicable law, the authors accept no liability
for damages arising from its use. Liability that cannot be excluded by law
remains unaffected.
```

**Repository:** `quartermaster-mods/quartermaster-reforger` on GitHub, public from the first day. The Workshop pages run under Ben's account; more contributors join when a team forms.

```text
quartermaster-reforger/
├── QM_Core/        add-on: addon.gproj, Scripts, Configs, Prefabs, UI
├── QM_Muster/      add-on
├── QM_MCFCompat/   add-on, with M8
├── translations/   qm_strings.csv
├── docs/           DESIGN.md, admin guide, example configs
├── CHANGELOG.md
├── CLAUDE.md
├── DISCLAIMER.md
├── LICENSE
└── README.md
```

- `.meta` files are committed; they carry the GUID of every resource.
- Ignored: `resourceDatabase.rdb` (Workbench rebuilds it), `ref/` (vanilla scripts copied for lookup, owned by Bohemia), `testdata/` (real Identity IDs), logs.
- Development runs on Ben's CachyOS machine; Workbench and Claude Code share the project folder, and Claude Code handles Git.

## Testing and acceptance criteria

A milestone is done when every criterion in its row holds on the named environment.

- **Peer Tool:** daily, in Workbench.
- **Dev server:** an own instance in December, otherwise a local instance at home. Needed for REST, real Identity IDs, `$profile` files and the group's modset.
- **Test evenings:** at least four testers, short sessions from M2, regular sessions from M4.
- **Console testers:** every test evening includes at least one console player with a controller. A milestone with player-facing UI is only done when that player uses it without explanation.
- **Test builds:** consoles only load mods from the Workshop, so test builds go up as [unlisted](https://community.bistudio.com/wiki/Arma_Reforger:Publishing_Process) Workshop versions (0.x).

| Milestone | Done when |
| --- | --- |
| M1 Prototype | In Peer Tool, one slot action fully replaces the gear of an equipped character, on host and client; a loadout from another character prefab applies or is refused cleanly; role labels reset; the modded take RPC refuses a forged take. Gate 1 is decided and recorded |
| M2 Locker MVP | 12 slots from loadouts.json; capture writes valid JSON; faction filter and cooldown work; cost modes Auto and Free work; mismatches after applying are logged; a player joining in progress sees the right action names; a test evening with four players shows no gear duplication |
| M3 Roles and spawn rules | Roles appear in the deploy menu, also for players in a group in Conflict, and server and client show the same role per slot; all three base kit tiers work; limits per group and per faction; role lock; respawn and join points; radio backpack option; a restart resets role choice, lock and cooldowns |
| M4 Arsenal whitelist | Item database built from vanilla and the group's modset; the MG profile shows no rifles and no rifle magazines; optics, bipods, radios and tools are classified; the server refuses a forged take; a disallowed item taken through a loadout editor mod (Bacon) is removed by the inventory guard; picking up stays free unless arsenal.guardPickups is on; with arsenal.enemyWeapons on, a US player cannot pick up a Soviet MG or its ammo, with arsenal.enemyClothing on no Soviet uniform; the locked display works; the GM is exempt; the budget probe shows no noticeable loss of free init budget |
| M5 Release 9.0.0 | English and German strings complete; README, admin guide and example configs; full test on the dev server with the group's modset; Workshop pages; tag v9.0.0 |
| M6 Locker 1.0 and cost modes (9.1.0) | Locker menu with item list preview on mouse, keyboard and gamepad; cost modes Conflict, Supplies and Fixed; GM placement with offered loadouts; capture rights as configured |
| M7 QM Muster (9.2.0) | Fetch only from allowed HTTPS domains; invalid or oversized lists are rejected and the last valid list stays; a 1 MB list parses without a noticeable hitch; several IDs per slot; reserve role; reserved slots; history updated, never deleted |
| M8 QM MCF-Compat | Both base modes and advanced mode work; conflict check and fallback at start; MCF without the bridge only logs a hint |

**Checklist for a test evening:**

1. Note server version, modset, QM version and the config used; assign roles to the testers.
2. Run the scenario of the milestone, for example in M2: every tester takes three loadouts in a row, one joins in progress, one tries again during the cooldown.
3. From M4: if the modset has a loadout editor mod (Bacon, WCS), every tester tries to take an item their role must not have through it; the server must remove it and the player must see why. One tester picks up a fallen player's weapon, once with arsenal.guardPickups off and once on. With arsenal.enemyWeapons and arsenal.enemyClothing on, a tester tries to pick up an enemy weapon, its ammo and an enemy uniform.
4. Write down expected and observed result per step.
5. Filter the server log for `[QM]` and attach it to one GitHub issue per finding.
6. Decide at the end whether the milestone is done.

## Roadmap

![Roadmap: 8 milestones, 2 gates](img/roadmap.png)

The dates assume 40 hours per week until 10 January, holidays off. That is about 200 hours, so the first release with 77–171 hours fits even with upper estimates. There is no fixed release date: the first release ships when M5 is done. The locker menu and the remaining cost modes follow in 9.1.0 (M6), QM Muster in 9.2.0 (M7). QM MCF-Compat (M8) is backlog work after that.

## Risks and prototype checks

The biggest risk was Gate 1, which is why M1 was a prototype and not a feature. Gate 1 passed on 2 December 2026 on a local dedicated server with a real client: a loadout captured on the MG character applied to the light anti-tank character with all 41 items in place, and the modded take RPC refused machine guns for the client. The character swap fallback is not needed.

| Risk | Effect | Mitigation |
| --- | --- | --- |
| `ApplyLoadoutString` fails on a character prefab other than the one the loadout was captured on | Partial gear after applying | Character prefab stored and checked per loadout; Gate 1 tests it; plan B: character swap |
| Deploy menu list differs between server and client | Players spawn with a different role than they picked | Fixed pool of role slots in the same order everywhere; only the slot table is replicated |
| Captured loadout carries the specialist labels of its author | Players gain another role's perks | Labels reset from the role after every applied loadout |
| Loadout editor mods in the modset | Whitelist bypassed | QM\_InventoryGuard removes disallowed items on the server, whatever spawned them (M4); QM\_CompatGuard names the mods at start |
| Asynchronous inventory operations leave partial gear | Duplicated or missing items | Target and actual check after applying, log, retry |
| Arsenal hiding breaks with game updates or other inventory mods | Players see disallowed items; the server still blocks them | Small hook via `GetAllItems`; locked fallback; tests with the group's modset |
| Mod items without or with wrong arsenal categories | Items missing or wrongly allowed | Default deny, admin catalog, category mapping fixed in M4 |
| API changes between Reforger updates | Breakage after an update | Few and small modded classes; tests before each release; `gameVersion` in loadouts.json |
| Script init budget of large modsets | Server does not start | No static tables; budget probe in M4 and M5 |
| Slot list manipulated at the source | Wrong roles and squads | HTTPS and allowlist, small blast radius, diff in the log; the admin protects the source |
| Several Identity IDs per person | Player lands in the reserve role | Several IDs per slot; the history shows all IDs |
| MCF changes or offers no API | M8 blocked | Happened (2026-12-03): M8 parked; QM runs standalone; the provider classes are only built with M8 |
| Add-on versions do not match | Errors at start | One shared version number; QM Muster checks the QM Core version at start |
| Console players find the controls too complex | Players avoid the system, as happened with a large custom menu before | Vanilla menus, two-step rule, optional locker menu, a console tester at every test evening |

**To verify in the prototype:**

- Gate 1: does `ApplyLoadoutString` apply loadouts captured on another character prefab (Bundeswehr mod, GRS) cleanly or refuse them cleanly, and do the role labels reset?
- Is `GetAllItems` enough for hiding, and does it get along with the inventory mods in the modset?
- Do items from GRS, WCS and the Bundeswehr mod show up in the arsenal, and with which category?
- How much init budget is free, before and after the switch to DCO\_AI?
- Do the character labels QM sets grant the specialist perks from update 1.8?
- Can the display name from name mods be read from the character?
- `RestContext.SetHeaders` is in the API reference, while the wiki says custom headers are not supported: does it work at runtime against the slot list server?
- Does Workbench on CachyOS open all three add-ons from one repo folder and resolve QM Muster → QM Core?
- Does Workbench accept the line endings Git checks out on Linux?
- Does the modded override of the RPC RpcAsk\_ArsenalRequestItem\_ take effect on the dedicated server?
- Do the role slots show in the deploy menu for players in a group in Conflict?

## References

- [SCR\_LoadoutManager (Script API)](https://community.bistudio.com/wikidata/external-data/arma-reforger/ArmaReforgerScriptAPIPublic/interfaceSCR__LoadoutManager.html)
- [SCR\_ArsenalItem (Script API)](https://community.bistudio.com/wikidata/external-data/arma-reforger/ArmaReforgerScriptAPIPublic/interfaceSCR__ArsenalItem.html)
- [ScriptedInventoryStorageManagerComponent members (Script API)](https://community.bistudio.com/wikidata/external-data/arma-reforger/ArmaReforgerScriptAPIPublic/interfaceScriptedInventoryStorageManagerComponent-members.html)
- [GameProject (Enfusion Script API)](https://community.bistudio.com/wikidata/external-data/arma-reforger/EnfusionScriptAPIPublic/interfaceGameProject.html)
- [Game Identity (BI Wiki)](https://community.bistudio.com/wiki/Arma_Reforger:Game_Identity)
- [Workbench Metadata (BI Wiki)](https://community.bistudio.com/wiki/Arma_Reforger:Workbench_Metadata)
- [Mod Localisation (BI Wiki)](https://community.bistudio.com/wiki/Arma_Reforger:Mod_Localisation)
- [T184217: mission header subconfigs lose defaults (Feedback Tracker)](https://feedback.bistudio.com/T184217)
- [Phaseline changelog: arsenal restrictions with the 1.9 check (Workshop)](https://reforger.armaplatform.com/workshop/6A792B7489CFADD5/changelog)
- [StringTable Importer & Merge (Workshop)](https://reforger.armaplatform.com/workshop/61B361DAAC593B43)
- [WCS\_Settings changelog: version scheme (Workshop)](https://reforger.armaplatform.com/workshop/648B595F6C72B4CB-WCSSettings/changelog)
- [Milsim Creator Framework Identity (Workshop)](https://reforger.armaplatform.com/workshop/6A50E40BA3B94B09-MilsimCreatorFramework-ID)
- [Milsim Creator Framework Core (Workshop)](https://reforger.armaplatform.com/workshop/6A50E40BA3B94A4F-MilsimCreatorFramework-Core)
- [Arma Public License Share Alike (Bohemia Interactive)](https://www.bohemia.net/en/licenses/arma-public-license-share-alike)
