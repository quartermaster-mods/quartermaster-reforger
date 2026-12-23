# Quartermaster: admin guide (1.9.11)

This guide covers what a server admin needs to run QM Core 1.9.11: installing, the four server files, and the checks after a start. The full design, including features of later versions, is in [DESIGN.md](DESIGN.md). Example files are in [examples/](examples/).

## Install

1. Add **Quartermaster - Core** to the server's mod list. It depends on nothing but Arma Reforger.
2. Start the server once. QM creates `$profile:Quartermaster/` with `quartermaster.json`, `roles.json` (the default role catalog) and `loadouts.json` (empty) and `whitelist.json` without rules: its `help` lines name the keys, and no role is restricted until you add profiles. QM never overwrites an existing file. Keep it valid JSON: a broken file is ignored completely (`QM_Whitelist_Invalid`).
3. Stop the server, edit the files, start again. QM reads its files at server start; there is no reload while the server runs.

`$profile` is the folder given by the server's `-profile` parameter. All QM files stay on the server; players never receive them.

The test builds 0.9.x named the settings file `config.json`. QM still reads `Quartermaster/config.json` while `quartermaster.json` is missing and logs `QM_Config_OldName`: rename the file.

**Rules for all files:** valid JSON (a missing comma stops the whole file), a `version` field (currently 1), IDs with a–z, 0–9, `_` and `-`, up to 32 characters. A missing key keeps its default. A file that is not valid JSON is ignored with an error in the log, and QM runs with defaults.

## quartermaster.json

Every server setting. The values below are the defaults; [examples/quartermaster.json](examples/quartermaster.json) shows all keys.

| Key | Default | Meaning |
| --- | --- | --- |
| `cost.mode` | `auto` | `auto`: in Conflict like `conflict`, elsewhere free. `free`: always free. `conflict`: the vanilla supply price, taken from the Conflict base the locker stands in (outside a base of the player's faction the loadout is refused). `supplies`: the vanilla supply price, taken from supply containers within 185 m of the locker, in any scenario (for example Game Master missions with supply crates). `fixed`: the loadout's `cost` from loadouts.json, taken like `supplies` from containers within 185 m (a Conflict base's depot counts when it is in range). With `supplies` and `fixed` only containers the player could use at a vanilla arsenal count: no faction, the player's own faction, or a harbor; an enemy base in range is left alone. Every mode but `free` and `auto` is free when the scenario has supplies turned off, as vanilla arsenals are |
| `locker.defaultCooldownSec` | `60` | Wait time between two locker loadouts per player |
| `locker.slots` | `20` | Loadouts a locker offers, at most 50. The action menu shows at most 12 of them (`locker.menu` off), the locker menu all |
| `locker.menu` | `false` | `true`: the locker shows one action, "Open locker", instead of one action per loadout. It opens a menu with a 3D figure and the item list of each loadout. See [The locker menu](#the-locker-menu) |
| `locker.showLoadouts` | `role` | Which loadouts the locker offers: `role` (the player's own role and open loadouts) or `all` (every loadout of the faction). See [loadouts.json and the locker](#loadoutsjson-and-the-locker) |
| `locker.rolelessSeeAll` | `true` | Players without a QM role (for example in a faction without QM roles) see every loadout of their faction |
| `locker.faceChoice` | `true` | Players choose their face in the locker menu ("< Face x/y >"); kept after a respawn and a reconnect (`faces.json`). Off: the row is hidden and stored faces are not applied, the file stays |
| `locker.strictApply` | `false` | "Locker: complete loadouts only". On: a loadout (or base kit) goes on completely or not at all; if one item fails, the player keeps their gear. Off: items that cannot be equipped (mod not loaded, no room) are skipped, the player gets a note with their number, the rest goes on |
| `locker.takeAssignsRole` | `false` | Taking another role's loadout also gives the player that role, as if chosen in the deploy menu: role limits and `roles.lockAfterFirstChoice` apply |
| `capture.allowed` | `both` | Who may capture loadouts and base kits: `admin` (logged-in server admins), `gm` (players with Game Master rights), `both`, or `everyone` (test servers only) |
| `gm.rights` | `all` | What a Game Master may do with QM: `all`, `none`, or a list of functions. Functions: `editLocker` (the locker attributes, see [Settings per locker](#settings-per-locker)) and `changeRole` (the "QM role" attribute of a player, see [Roles from the Game Master](#roles-from-the-game-master)). Functions also: `settings` (the QM settings page, with `gm.settingsAccess` `both`). Example: `"rights": ["editLocker"]` |
| `gm.settingsAccess` | `admin` | Who sees the Quartermaster pages of the game settings and the Quartermaster toolbar button in the editor: `admin` (server admins: `#login`, the admins list of the server config, admins of tools such as Server Admin Tools; admins elected by vote do not count), `both` (admins and Game Masters with the right `settings`), `none` (only this file). Only admins see this choice in game. |
| `roles.limitScope` | `none` | Where the `limit` of a role counts: `none`, `group` or `faction` |
| `roles.enabled` | `true` | `false` switches QM roles off: the deploy menu shows the scenario's own roles, players spawn with the QM base kit only if `kits.withoutRoles` is on, every player may take every item except those switched off for everyone, and the locker offers every loadout of the faction without giving a role. Settings page: "QM roles"; applies at the next spawn |
| `camo.override` | `false` | "Override faction uniforms" on the setup page. On: every spawn of a faction listed in `camo.sets` comes as the matching soldier of its set (same name parts, else the set's rifleman), with a QM role and without one; the deploy menu shows that soldier, the soldier keeps the faction. Off: the scenario's and the roles' own soldiers. Saved arsenal loadouts are not changed. Log: `QM_Camo_Mapped` |
| `camo.sets` | `[]` | The uniform set per faction, one `"FACTION=folder"` (own set) or `"FACTION=OTHER|folder"` (set of another faction) each, written by "Uniform faction" and "Uniform set" on the setup page. Kept while `camo.override` is off |
| `kits.withoutRoles` | `true` | "Without roles: base kit". With `roles.enabled` off, every spawn gets the automatic base kit (top, trousers, shoes, identity item, plus map, compass and radio as `kits.*` allow) and the all-roles `baseKitItems`, instead of the scenario's full gear. Off: the scenario's gear, as in 1.9.6. Greyed out on the settings page while roles are on, and without effect then. Log: `QM_BaseKit_WithoutRole` |
| `kits.map`, `kits.compass`, `kits.radio` | `true` | "Base kit: items": three buttons on the settings page. Under them, "Base kit: radio" lists every hand radio in the arsenals of the loaded mods; the choice goes into the top-level `baseKitItems` of roles.json (old file as `.bak`) and replaces the radio of every base kit, also of `kits.withoutRoles` spawns, and is greyed out while the radio button is off. A saved base kit that has its own radio keeps it. Map, compass and hand radio of every base kit (roles and `kits.withoutRoles`) follow these switches alone: off gives none, also when `baseKitItems` or a saved kit lists one; on gives exactly one. One listed in `baseKitItems` (the setup page keeps its radio there) replaces the soldier's own; without one the soldier keeps their own, and a soldier without one gets the first of the faction's arsenal catalog. Use `baseKitItems` for everything else. Switching one on in the settings page also switches the item on for everyone in arsenal.json (every catalogued map or compass; the radio chosen on the setup page), so a deny elsewhere does not keep it out of the crates |
| `roles.lockAfterFirstChoice` | `true` | After the first spawn a player keeps the role until the server restarts, also across a reconnect |
| `spawn.respawnPoints` | `[]` | Entity names of the spawn points allowed for respawns; an entry ending in `*` matches a prefix (`QM_Spawn_North_*`). Empty: every point vanilla offers |
| `spawn.joinPoints` | `[]` | The same for the first spawn after the server start. Empty: the respawn list |
| `spawn.radioBackpack` | `group` | Radio backpack spawns: `off`, `group` (own group only) or `faction` |
| `radio.retuneAfterLoadout` | `true` | After a base kit, a locker loadout or a group change, the radio is tuned to the group frequencies again |
| `ui.playerListRoles` | `faction` | Role icons in the player list: `faction` (as vanilla shows loadout icons: players of the own faction, the Game Master sees all), `all` (every player's role, for coop and PvE) or `off` (the vanilla icon of the soldier) |
| `deploy.roleOnMap` | `true` | `true`: players pick their role once, on the map next to the spawn point. Joining a faction preselects its first free role, so the first menu shows no role list. If no role is free, the list shows as before. On by default: one choice instead of two (role list, then the map) keeps players from picking twice. `false`: the vanilla way |
| `arsenal.guard` | `remove` | `remove`: crates hide what the role may not take, the server refuses it and removes it from the inventory. `log`: only log what would be refused or removed (to try rules on a live server). `off`. Built-in parts stay: parts that arrive inside their backpack, vest or clothing and are in no catalog, or are hidden from the inventory and cannot be dragged (the storage of GRS backpacks), also when switched off for everyone; visible parts such as armour plates are checked |
| `arsenal.guardPickups` | `false` | Also check items picked up from the ground, the dead and vehicles. Off: only items that newly appear (arsenal, loadout editor mods) are checked |
| `arsenal.ammo` | `"faction"` | "Arsenal: ammo allowed for" (values "Role weapons", "+ Carried", "+ Faction", "Any ammo"). Ammo a role may take beyond the categories of its profile. `"role"`: for the weapons of its own profile (the profile's `"ammo": "derived"`, as before). `"carried"`: also for every weapon the player carries, picked-up weapons and their attachments included (an underbarrel grenade launcher brings its 40 mm). `"faction"`: also for every weapon any role of the faction may take, so an ammo bearer can carry rockets for the anti-tank gunner. `"all"`: every ammo of every faction, enemy ammo included despite `arsenal.enemyWeapons` `"block"`. A `deny` on the ammo always wins; except with `"all"`, enemy ammo stays blocked by `arsenal.enemyWeapons`. With QM roles off every player may take what the arsenal offers, and the setting acts like this: `"role"` is greyed out on the settings page and changes nothing; `"carried"` narrows ammo to the own faction's (listed by its arsenal catalog or fitting a weapon it lists) plus ammo for carried weapons; `"faction"` changes nothing; `"all"` lifts the enemy block for ammo. Log: `QM_Arsenal_FactionAmmo` |
| `arsenal.medicalKits` | `true` | `false`: nobody may take the medic bag, whatever the profiles say (a Game Master only with `arsenal.gmSeesAll`) |
| IFAK: medical items for every role (settings page only) | all medical items | One button per medical item of the loaded mods, read again each time the page opens (at most 93). Yellow: roles with the `medical_ifak` category (every role but the medic) may take it; the medic (`medical_medic`) takes every medical item. Saved as `medicalIfak` in arsenal.json, over `medicalIfak` in whitelist.json. Until something is chosen, every medical item is free for every role: QM has no IFAK list of its own any more. Greyed out while "QM roles" is off: then every medical item is free. Saving it also saves switches staged in the arsenal browser |
| `arsenal.preserveRoleOverrides` | `false` | "Arsenal: preserve role overrides": `false` lets a switch in the faction arsenal of the arsenal item selection reset what single roles set for the switched items; `true` keeps the roles' own settings. |
| `arsenal.compatBonItems` | `true` | The animation items of BON Action Animations (children of `AnimationPlayerItem_Base.et`) pass every item rule, so the guard never removes them. Shown on the settings page only while the mod is loaded. |
| `arsenal.sidearmForAll` | `false` | `true`: every whitelist profile may take pistols, as if each listed `secondary: pistol` |
| `arsenal.gmSeesAll` | `false` | `true`: a Game Master sees and takes every item in crates and other arsenal menus, and the inventory guard leaves them alone. `false`: the rules of the Game Master's role apply, as for every player; spawn what else you need in the editor |
| `arsenal.enemyWeapons` | `allow` | "Enemy weapons (crate and loot)". `allow`: from the crate as the role allows, and as loot. `pickup` ("Pick up only"): never from the crate, but anyone may pick them up from the ground, the dead and vehicles, whatever the role and also with `arsenal.guardPickups` on, so players can use enemy weapons and their ammo when their own run short. `block`: weapons of a hostile faction and their ammo may not be taken or carried, loot included |
| `arsenal.enemyClothing` | `allow` | `block`: the same for uniforms, vests and helmets; backpacks stay free |
| `sources.roles`, `sources.kits`, `sources.itemRules` | `qm` | Which mod provides roles, base kits and item rules: `qm` or the ID of another mod that registered as provider ([API.md](API.md)) |
| `sources.groups` | `vanilla` | Who owns the groups and their frequencies: `vanilla` (the scenario or a group mod such as GTG Groups and Radios; QM only tunes radios back to the group frequency) or `muster` (QM Muster builds the groups of groups.json, see [QM Muster: groups and radio](#qm-muster-groups-and-radio)) |
| `sources.itemRuleFallback` | `lockAll` | If the item rule provider is missing: `lockAll` (crates show nothing), `qm` (whitelist.json) or `unfiltered` |

**Mission header:** `m_sQM_RespawnPoints` (comma-separated entity names) in `game.gameProperties.missionHeader` of the server config overrides `spawn.respawnPoints`, for one scenario without touching quartermaster.json.

## roles.json

The roles players choose in the vanilla deploy menu. The default catalog has ten roles for every playable faction: squad leader, team leader, rifleman, MG gunner, grenadier, medic, radio operator, engineer, anti-tank and marksman. While QM offers roles for a faction, that faction's vanilla loadouts are hidden. See [examples/roles.json](examples/roles.json).

| Field | Meaning |
| --- | --- |
| `id` | Unique role ID |
| `name` | Shown in the deploy menu: a string table key (`#AR-Role_Medic`, translated for every player) or plain text |
| `faction` | Faction key (`US`, `USSR`, `FIA`, mod factions such as `BWAR`), or `*` for every playable faction |
| `active` | `false` hides the role without deleting it |
| `gmOnly` | `true`: hidden in the deploy menu until a Game Master gives the role to a player (for example commander or pilot), see [Roles from the Game Master](#roles-from-the-game-master) |
| `whitelist` | Profile in whitelist.json; a profile that does not exist there means the faction default, else no restriction |
| `limit` | Players per role, `0` for no limit; counted as set by `roles.limitScope` |
| `iconLabel` | Deploy menu icon, a vanilla label such as `ROLE_MEDIC`, `ROLE_MACHINEGUNNER` |
| `aliases` | Other names of the role, for example names of vanilla loadouts, so QM finds the faction's matching soldier |
| `vanillaRole` | `ROLE_MEDIC` or `ROLE_SAPPER`: the vanilla specialist label, which makes treating or building faster. Empty for the others |
| `characterPrefab` | Spawn soldier; empty: the faction's vanilla soldier for this role |
| `factionPrefabs` | For a role with faction `*`: the spawn soldier per faction, `[{"faction": "BWAR", "characterPrefab": "…"}]`; wins over `characterPrefab` for that faction. The setup page writes it. |
| `baseKits` | The gear a player spawns with, per faction (`*` for all). Written by the locker action "Save as base kit"; empty: the automatic base kit |
| `baseKitItems` | Items added after the base kit, `[{"prefab": "…", "count": 2, "faction": "BWAR"}]` (`count` 1 to 50, default 1; `faction` default `*`). The same list at the top level of roles.json (next to `roles`) applies to every role. An item that finds no room is logged as `QM_BaseKit_NoRoom` |

**Base kit:** without a saved kit, a player spawns with uniform, trousers, boots, dog tags, radio, map and compass, and takes everything else from the arsenal. To save a kit: dress at the arsenal as the role, go to a locker, choose "Save as base kit: <role>". It is stored for your faction.

### Roles from the Game Master

Double-click a player's soldier as Game Master (or "Edit attributes" in its context menu). The entity attribute "QM role" shows the role the player is held to:

- **A role:** the player gets it right away, as when choosing it in the deploy menu (role slot for the next respawn, specialist labels, item rules and spawn points); the gear stays. The player keeps this role until the GM frees them, also across a reconnect, and also a `gmOnly` role. Role limits still apply: a full role is refused (`QM_Role_Refused` in the log).
- **Free choice:** frees the player from the GM role and from the role lock (`roles.lockAfterFirstChoice`); at the next respawn the player picks any role the deploy menu offers.

The buttons list every role of the deploy menu; a role the player's faction does not offer is refused. Who may: `gm.rights` (`changeRole`). The log names every change (`QM_Role_Assigned`, `QM_Role_Released`). GM roles and locks last until the server restarts.

## whitelist.json

What each role may take from arsenal crates. Crates hide the rest, the server refuses it, and the inventory guard removes it if it arrives another way (loadout editor mods). Base kits and locker loadouts may contain more. The Game Master is exempt and sees "GM: Full QM Access" in the crate title. See [examples/whitelist.json](examples/whitelist.json).

- **`profiles`**: one profile per role (the role's `whitelist` field). QM only reads profiles that a role or `factionDefaults` names; `QM_Whitelist_Loaded` lists the ones named but not defined. A profile has the groups `primary`, `secondary`, `ammo`, `attachments`, `clothing`, `equipment`, `radio` and `tools`; what any group allows is allowed. A group lists `categories`, and optionally `allow` (extra prefabs), `deny` (prefabs that are never allowed) and `max` (prefab: how many a player may carry).
- **`"ammo": "derived"`**: the magazines that fit the weapons the profile allows.
- **Categories:** `rifle`, `mg`, `pistol`, `launcher`, `sniper`, `grenade`, `explosive`, `ammo`, `optic`, `bipod`, `attachment`, `uniform`, `vest`, `helmet`, `backpack`, `radio`, `medical`, `tool`, `misc`, and for medical items in two tiers `medical_ifak` (bandage, tourniquet, morphine and the ACE basics) and `medical_medic` (all medical items).
- **`everyone`**: one group every profile gets in addition, for example the IFAK for all roles.
- **`factionDefaults`**: profile for every role of a faction (or `*`) that has no profile of its own.
- **`unclassified`**: `deny` or `allow` for items QM cannot assign a category. Without the key they are denied, but allowed while QM roles are off (`roles.enabled: false`), because mods hand out helper items such as animation items; write `deny` to refuse them then as well. The starter file of QM up to 1.9.10 contained `deny` by itself; QM does not count that as your choice. To mean it in such a file, remove its `help` lines.
- **`extraItems`**: adds items of other factions or mods to a faction's crates, per faction key: `"US": ["BWAR"]` adds the whole Bundeswehr arsenal, `"US": ["BWAR:rifle", "BWAR:optic"]` only those categories; a prefab also works. Weapons bring their magazines; `:noammo` after an entry leaves them out. This replaces most arsenal compat mods (README, "Do I still need arsenal compat mods?").

Prefabs are written with their GUID, as the game shows them in the Workbench resource browser: `{E8F00BF730225B00}Prefabs/Weapons/Grenades/Grenade_M67.et`.

An entry in `allow` or `deny` also covers every prefab that inherits from it. Mods that hand the player helper items no arsenal catalog lists need this with `unclassified: deny`: BON Action Animations, for example, plays its animations through items that all inherit from one prefab, so this one line in `everyone` keeps them working for every role:

A crate lists an item only if it carries the item's arsenal type. Some mods invent types of their own (the Bundeswehr mod: `BWAR_PATCHES` for its patches), which no vanilla crate carries. QM then goes by the item's category: clothing shows in crates with clothing, attachments in crates with attachments, everything it cannot place in crates with equipment. Which role may take it is decided by the rules above.

```json
"everyone": { "allow": ["{E3F3760211D64DD7}Prefabs/AnimatorItems/AnimationPlayerItem_Base.et"] }
```

A group with `categories` and `allow` releases only the listed prefabs of its categories; put such a list in a group of its own, as above.

## loadouts.json and the locker

The **Quartermaster locker** can be placed in two ways: by the Game Master during a session (content browser, search "Quartermaster"), or in the scenario's world in the World Editor (`Prefabs/QM_Locker.et`). It has no faction of its own: it offers the loadouts of the player's faction from loadouts.json, up to `locker.slots`, as "Take loadout: <name>" in the action menu: the loadouts of the player's own role first, then the others in file order. If a captured loadout does not fit into the slots, the player who saved it gets a message and the log shows `QM_Capture_NotOffered`; sort out older loadouts in loadouts.json or set `locker.showLoadouts` to `role`. Loadouts are best captured on the soldier of the role that takes them: if a loadout does not fit the soldier (another soldier prefab than `characterPrefab`), applying it fails, the player keeps their gear and gets a message.

To add a loadout: dress at the arsenal, go to a locker, choose "Save loadout in QM" (who may: `capture.allowed`). A dialog asks for the name (up to 32 characters; it suggests your QM role, without one your soldier type) and the factions and roles the loadout is for. Factions: one flag per faction of the mission (also one not playable here, for a unit that plays it in another scenario), several may be on, your own is on; the line above the buttons names what is chosen. Your own faction is always kept; all flags on writes `"*"`, else a list such as `"US, BWAR"`. Roles (with QM roles on): one button per active QM role of the chosen factions, several may be on, your own is on; the last button "Every role" excludes the single roles. Then QM writes the loadout to loadouts.json. You can still change `name` by hand and restart. `cooldownSec` per loadout overrides the default; `-1` uses `locker.defaultCooldownSec`. `cost` is the price in the `fixed` cost mode (0 = free) and is ignored in the other modes.

A loadout belongs to the faction it was captured in (`faction`, the faction **key**). For a unit that plays the same loadouts in several factions, `faction` takes a comma list (`"BWAR, US"`) or `"*"` for every faction: the locker offers the loadout to each listed faction, and the taker's soldier must belong to one of them. A loadout still depends on its soldier's uniform slots, so test it once per faction. The locker's management view shows the factions after the name.

To change or remove a loadout in game: take it at a locker, then use "Overwrite loadout: <name> (<id>)" (your current gear replaces it; name, roles and cooldown stay, so you can adjust it at the arsenal first) or "Delete loadout: <name> (<id>)". Both act on the loadout you last took or captured and are shown to whoever may capture. Every player's locker updates right away.

Each loadout's gear is stored as `gear`: an object with the soldier's `prefab`, its `storages` (each a `class`, an `index` and the items in its `slots`, every item again with `prefab` and its own `storages`), the clothing `area` of each worn item, `labels` and `activeWeapon`. QM writes it on capture; it is readable, but edit it only to remove an item, and keep a backup. Files from 1.9.6 and older hold only the game's loadout string `data`; QM converts it to `gear` on the first start and keeps `data` next to it for one release, so you can still go back to 1.9.6. `characterPrefab` is written by the game as well.

When a loadout holds items that cannot be equipped (their mod is not loaded, or there is no room), QM equips the rest and names what it skipped; with `locker.strictApply` on, the loadout goes on completely or not at all. To clean them out for good, use "Repair loadouts" in the Quartermaster dialog of the Game Master toolbar. It first shows what it would do: the loadouts that lose items, with up to four item names each (the first 15 loadouts; the server log names all of them on repair), and what it tidies up. Nothing changes until "Repair" is pressed; "Close" leaves the file as it is. On "Repair" the server works it out again and takes every item whose mod is not loaded out of every loadout (with its content). It also drops `itemNames` entries of items a loadout no longer holds and the old `data` field of loadouts that have a readable `gear` (QM before 1.9.7 cannot read those loadouts any more). It keeps `loadouts.json.bak` and names each change in the log (`QM_Loadout_Repaired`). Load the mod first if it is only missing by mistake.

### The locker menu

With `locker.menu` set to `true`, the locker has one action, "Open locker", in place of the "Take loadout" actions. "Save loadout in QM", the base kit and the overwrite and delete actions stay in the action menu. Since 1.9.3 "Open locker" also shows at a locker without loadouts for the player, when the face choice is on or the player may capture: the menu then says that no loadouts are saved and offers the face choice and the management view.

The menu shows one loadout at a time: its name, the cost, a 3D figure of the soldier wearing it, and its items grouped as in the arsenal filter. Q and E, the bumpers (LB and RB on Xbox, L1 and R1 on PlayStation) or the arrows page through the loadouts the locker offers the player. Enter or A takes the loadout; the button shows the cooldown. Esc or B closes the menu.

- The server sends the item list and the figure only for the loadout on screen, so the menu works with any number of loadouts and items.
- Pouches fixed to vests and belts are not listed; their contents are. Hand flares show as one item, magazines in a weapon as ammunition.
- The right stick or a mouse drag on the figure turns it, also in the role manager.
- The menu closes when the player dies or moves more than 5 m away from the locker. The server checks the faction, the roles, the cooldown and the cost again on take, as for the action.
- Face: "< Face 3/9 >" under the figure (d-pad or arrow keys left/right, or click the arrows) switches to the previous or next face of the faction's identity (the faces and skin colours the faction's soldiers spawn with). The figure shows it, the server puts it on the player's character at once and after every spawn in that faction. The choice is kept per player and faction in `$profile:Quartermaster/faces.json` (holds Identity IDs, keep it on the server). The button is hidden if the faction has fewer than two faces.

### The QM arsenal

"Quartermaster arsenal" in the Game Master's content browser is a vanilla arsenal box with the locker on it: the vanilla arsenal (and menus built on it, such as the Bacon Loadout Editor) and every QM action on one box. Its locker faction and the vanilla arsenal faction are one setting: setting either in the Game Master sets both. Without a faction the vanilla arsenal lists only the general items.

#### For mission makers: the QM arsenal in the World Editor

| Use | Prefab |
| --- | --- |
| Placed in the World Editor | `{3035B041058D8E97}Prefabs/QM_Arsenal.et` |
| Placed by the Game Master (content browser) | `{DF7324709DEBABD3}PrefabsEditable/QM/E_QM_Arsenal.et` |
| Locker only, without the arsenal | `{5CB9B2942AEB610F}Prefabs/QM_Locker.et` |

`QM_Arsenal.et` inherits the vanilla `ArsenalBox_Base.et` and adds the locker. QM filters it like every other arsenal; nothing else to set up for the rules.

**Set the faction.** The box has none out of the box (`ArsenalBox_Base.et` leaves `SCR_FactionAffiliationComponent` empty), and an arsenal shows the item list of **its own** faction, not the player's. Set the same faction key in both places:

- `SCR_FactionAffiliationComponent` → **faction affiliation**: the vanilla arsenal's item list (as the vanilla `ArsenalBox_US.et` does).
- `QM_LockerComponent` → `m_sQM_Faction`: the locker's faction. On the server QM also sets the arsenal's faction from it at start.

```
GenericEntity : "{3035B041058D8E97}Prefabs/QM_Arsenal.et" {
 components {
  SCR_FactionAffiliationComponent "{5A50E7655452A21D}" {
   "faction affiliation" "US"
  }
  QM_LockerComponent "{6B143373E106BABD}" {
   m_sQM_Faction "US"
  }
 }
 coords …
}
```

Use the faction **key**, not the name the scenario shows. A scenario can rename a vanilla faction and keep its key: a "Bundeswehr" built on the vanilla US faction is `US`. The key must match the one in the QM files (`extraItems` in arsenal.json, `faction` in loadouts.json and roles.json), or the box shows another faction's list and the locker offers nothing. To find the key, open the scenario's faction manager in the World Editor: each faction entry names its config (`Configs/Factions/US.conf` → `US`), and the config's `Faction Key` field holds the key.

For several boxes, make a child prefab of `QM_Arsenal.et` in your scenario mod, set the faction there once and place that.

### Managing loadouts in the menu

Whoever may save loadouts at this locker (`capture.allowed`) sees "Manage" in the locker menu (View button on a controller, Tab on the keyboard). It switches to every loadout of your faction, switched-off ones included, and shows the actions for the one on screen:

| Action | Controller | Keyboard |
| --- | --- | --- |
| Move up or down in the offer order (the order of loadouts.json) | D-pad up and down | arrow keys up and down |
| Turn off or on (`"active": false`: never offered) | X | R |
| Edit: name, factions and roles (the save dialog, filled in with the loadout) | Y | F |
| Delete (press twice within four seconds) | R3 | V |

"Done" goes back to the player view. The server checks the right, the distance and the faction again, writes loadouts.json and updates every player's locker at once.

### Loadouts per role

`roles` in a loadout lists the role IDs from roles.json it is meant for, for example `"roles": ["gl"]`. A capture writes the role you spawned as; without a QM role, or with `roles` removed or empty, the loadout is open to every role of the faction. Unknown role IDs are logged at start (`QM_Config_Invalid`). Who sees a loadout of another role:

| Setting | A player with another role | A player without a QM role |
| --- | --- | --- |
| `showLoadouts` `role`, `rolelessSeeAll` `true` (default) | hidden | shown |
| `showLoadouts` `role`, `rolelessSeeAll` `false` | hidden | hidden |
| `showLoadouts` `all` | shown | shown |

Open loadouts and loadouts of the player's own role are always shown; the Game Master sees all. The server checks again on take.

With `takeAssignsRole` on, taking a shown loadout of another role gives the player its role: the first role in `roles` that the player may take, with its whitelist, character labels and the next respawn. A player who already has one of the loadout's roles keeps it. A full role is refused with a message before anything is paid. With `roles.lockAfterFirstChoice` a player who is already locked to a role does not see other roles' loadouts; a player without a role is locked to the new one. The Game Master takes loadouts without a role change.

### Settings per locker

A single locker can serve one faction only, or only some roles. Empty settings (the default) keep the behavior above.

- **Faction:** players of other factions get nothing at this locker. Their action menu shows only a greyed-out "Locker of another faction", which does not name the faction.
- **Roles:** the locker offers only loadouts made for at least one of the chosen roles. Open loadouts (without `roles`) are not shown there, so a "medic locker" offers medic loadouts only. `showLoadouts` and `rolelessSeeAll` still apply on top. A player who gets nothing there sees a greyed-out "Only for other roles".
- Capture, base kit, overwrite and delete are only shown at a locker that serves the player, so an admin captures at a locker of their own faction.

**Game Master:** double-click the locker (or its context menu, "Edit attributes"). Under the entity attributes, "Locker faction" picks one faction or "All factions", "Offered roles" picks any of the roles in the deploy menu, none for all. The factions come from the scenario's faction manager, so factions of mods show up too. Who may: `gm.rights` (`editLocker`).

**World Editor:** `QM_LockerComponent` on the locker has the same two settings, `m_sQM_Faction` (faction key such as `US`) and `m_aQM_Roles` (role IDs from roles.json).

**Across a restart:** QM keeps the Game Master's changes in `$profile:Quartermaster/lockers.json`, keyed by the locker's persistence ID. They come back when the server loads its save, the same save that brings back a locker the Game Master placed:

- A dedicated server saves on shutdown by itself. Start it with `-loadSessionSave` to continue the last save; without it the server starts a new playthrough, and QM drops the stored settings (`QM_LockerStore_Cleared` in the log).
- After loading, the log shows `QM_LockerStore_Applied: settings of N lockers restored`. Entries for lockers that no longer exist are removed a minute later (`QM_LockerStore_Pruned`).
- Without the vanilla persistence system (`QM_LockerStore_Off`), changes last until the restart. Other persistence mods can store the settings themselves with `QM_Api.GetLockerState` and `SetLockerState` ([API.md](API.md)).

## QM Muster: groups and radio

**Quartermaster - Muster** is an add-on on top of QM Core for groups and the ORBAT. Its first part builds fixed groups with names, sizes and radio frequencies, and can limit a group to listed players. Players still pick their group in the vanilla group menu. It replaces group mods such as GTG Groups and Radios; do not run both.

1. Add **Quartermaster - Muster** to the server's mod list (it needs QM Core).
2. Write `$profile:Quartermaster/groups.json` ([examples/groups.json](examples/groups.json)).
3. Set `"sources": {"groups": "muster"}` in quartermaster.json. Without it Muster does nothing, so a loaded Muster never takes groups from the scenario or another mod by accident.

```json
{
  "version": 1,
  "replaceVanillaGroups": true,
  "allowPlayerGroups": false,
  "groups": [
    { "id": "hq", "faction": "US", "name": "TF-OPZ", "description": "Overall command", "size": 3,
      "frequenciesMHz": [48.0, 32.0], "allowedIdentities": ["<identity-id>"] },
    { "id": "alpha", "faction": "US", "name": "Alfa", "description": "Rifle squad", "size": 20,
      "frequenciesMHz": [40.0, 49.0] }
  ]
}
```

| Key | Default | Meaning |
| --- | --- | --- |
| `replaceVanillaGroups` | `true` | At game start, the scenario's empty groups of every faction named in the file are removed, so only the file's groups are left |
| `allowPlayerGroups` | `false` | `false`: players cannot create groups of their own; the server refuses the request too and puts a player without a group into the first open one. Only when every open group of the faction is full does a player still get a new group, because nobody can deploy without one |
| `groups[].id` | – | Unique ID, for the log |
| `groups[].faction` | – | Faction key, for example `US`. A faction that is not in the scenario skips the group with a warning |
| `groups[].name`, `description` | – | Shown in the group menu as the group's name and description. A leader may rename the group; the name of the file comes back when the leader changes or the group empties |
| `groups[].size` | the group prefab's | Most members |
| `groups[].frequenciesMHz` | the vanilla frequency | Channel 1, 2, …: after a spawn, a locker loadout and a group change, QM tunes as many channels of the player's radio as the radio has (needs `radio.retuneAfterLoadout`, on by default). The first frequency is also the group's frequency in the vanilla menus |
| `groups[].allowedIdentities` | `[]` (everyone of the faction) | Only these players may join: Identity IDs, on a server without backend connection player names. Others are refused with a notice, also if the request does not come from the menu, and vanilla never puts anyone into such a group on its own |

The groups stay when empty. They are built from the file at every start and left out of the vanilla save, so a server that continues a save (`-loadSessionSave`) does not get them twice; players choose their group again. Frequencies named in the file are reserved: vanilla gives them to no other group of the faction. Check the log after a start: `QM_Muster_GroupsBuilt` names how many groups were built and how many scenario groups were removed; `QM_Group_Refused` names a player who was not on a list. The slot list (ORBAT: players put into squad and role by Identity ID) is the next part of QM Muster.

## QM Vehicles: vehicles per faction and role

**Quartermaster - Vehicles** is an add-on on top of QM Core (QM Muster is not needed). It limits which vehicles players request at vehicle depots (and every other spawner that offers entities from a catalog) and place in the building mode of service points such as vehicle maintenance: `$profile:Quartermaster/vehicles.json` ([examples/vehicles.json](examples/vehicles.json)). Without the file nothing changes. Vehicles placed by the Game Master or the mission are neither limited nor counted.

```json
{
  "version": 1,
  "rules": [
    { "id": "helicopters", "name": "Helicopters", "faction": "US", "vehicles": ["Prefabs/Vehicles/Helicopters/"],
      "roles": ["pilot"], "limit": 4 },
    { "id": "armed_humvee", "faction": "*", "vehicles": ["{4A71F755A4513227}Prefabs/Vehicles/Wheeled/M998/M1025.et"],
      "limit": 2 }
  ]
}
```

| Key | Default | Meaning |
| --- | --- | --- |
| `id` | – | Unique ID |
| `name` | the ID | Shown in the notice a refused player gets |
| `faction` | `*` | Faction key; `*` is every faction, each counted on its own |
| `vehicles` | – | A prefab with its GUID (`{…}Prefabs/….et`) covers it and every prefab made from it; text without GUID matches part of the path, case ignored (`Prefabs/Vehicles/Helicopters/` is every vanilla helicopter) |
| `roles` | `[]` (every role) | QM role IDs that may request these vehicles |
| `limit` | none | Most vehicles of the rule at once per faction; one rule with several vehicles is a shared limit. A destroyed or deleted vehicle frees its place. When the server continues a save (`-loadSessionSave`), the vehicles the save brings back count again (QM keeps their IDs in `vehicles-counted.json`; do not edit it) |

A vehicle can fall under several rules; each must allow it. The server refuses with a notice ("Your role may not request Helicopters.", "Helicopters: limit reached (4 in use)."). The depot and the build menu still show the vehicle; the refusal comes when it is requested or placed. Every request is logged as `QM_Vehicle_Request` (prefab and result). QM reads vehicles.json at the server start and again with "Reload QM files"; vehicles requested before keep counting, for the new rules. A file with an error keeps the old rules.

## QM CMA: Congos Mission Architect role kits

Add-on "Quartermaster - CMA Compat" (QMCMA), for QM Core; it works with Congos Mission Architect (CMA) without a hard dependency. Who is in charge of the deploy menu's roles is the admin's choice, in quartermaster.json:

```json
"sources": { "roles": "cma" }
```

| `sources.roles` | Deploy menu | Arsenal |
| --- | --- | --- |
| `qm` (default) | QM roles; CMA's role kits stay hidden for factions with QM roles | QM rules with the role's profile |
| `cma` | No QM roles: each faction's own loadouts and CMA's role kits (CMA's lock and role filter apply); the vanilla "Save loadout" comes back, with CMA's "/ role kit" for Game Masters and admins | QM rules with the profile of the QM role that matches the CMA kit (see below); the faction's profile for any other loadout |

Without CMA loaded, `cma` simply means no QM roles. Planned: a third way where the QM role is chosen as usual and CMA's kit for that role is worn.

A CMA kit takes the arsenal profile of the active QM role with the same icon label: a role of the player's faction before one for every faction (`*`), never a `gmOnly` role. To build CMA kits for every role in the arsenal, a Game Master needs `arsenal.gmSeesAll: true`; otherwise the crate shows only what the Game Master's own role may take.

## QM CSI: role icons in Coalition Squad Interface

**Quartermaster - CSI Compat** connects QM Core with Coalition Squad Interface: CSI's squad display shows the QM role of each player, and the icon does not change when the player picks up other gear. Add it after both mods; nothing to configure.

The icon follows the role's `iconLabel` in roles.json: `ROLE_RADIOOPERATOR` RTO, `ROLE_SAPPER` engineer, `ROLE_ANTITANK` AT, `ROLE_SHARPSHOOTER` sniper, `ROLE_GRENADIER` grenadier, `ROLE_MACHINEGUNNER` MG, `ROLE_MEDIC` medic. Other roles (rifleman, squad leader) keep CSI's own choice from the gear. Squad and team leader icons stay with CSI. QM sets the icon when the role spawns, when a locker loadout changes the role and after a group change; a squad leader can still change it by hand in between. The add-on uses CSI internals and may need an update after a CSI update.

## Quartermaster in the Game Master

Admins (and with `gm.settingsAccess` `both` also Game Masters with the right `settings`) find two QM pages in the vanilla game settings of the editor, and a "Quartermaster" button in the editor toolbar.

- **QM main config:** the simple values of quartermaster.json. A change applies at once, and the vanilla "Save and close" writes quartermaster.json on the server (the old one stays as `quartermaster.json.bak`). The page also has who may spawn on radio backpacks (`spawn.radioBackpack`) and, for admins only, one switch per Game Master right (`gm.rights`: edit lockers, change roles, QM settings; all three on is `"all"`, none is `"none"`). Stay in the file: `locker.slots`, `spawn.respawnPoints`, `spawn.joinPoints` and `sources.*`.
- **QM setup:** at the top "QM roles" with its three settings (limits, choose on the map only, lock after the first choice); then "Roles" ("Keep own roles", or "Reset to 10 default roles", which replaces roles.json); "Override faction uniforms" (`camo.override`) and, for each playable faction, "Uniform faction (X)" (whose uniforms the faction wears: itself or any faction of the modset, also one not in the mission) and "Uniform set (X)" (one set of that faction, for example "Tropen" of BWAR on the US side; the list follows the faction row at once). With the override on, every spawn of the faction, with a QM role and without one, comes as the matching soldier of the set, in its own faction; the deploy menu shows it. The choice is kept in `camo.sets`, also while the override is off. The page opens with what applies now; "Save and close" writes what you changed: uniforms into quartermaster.json, roles into roles.json (old files as `.bak`), and loads them at once.
- **QM loadouts** (since the next feature release): the loadout settings, so the main page stays short with ACE Medical: "IFAK: medical items for every role", "Base kits without QM roles", "Base kit: items" with the radio, "Who may save loadouts" (`capture.allowed`) and every `locker.*` setting.
- **Arsenal browser ("Arsenal item selection" in the toolbar dialog, Y or F):** every item the arsenal catalogs of the loaded mods list, in four levels: the factions of the mission, the mods (with how many of their items the faction has on), the crate categories, the items. On the first list RB (E) switches the view to Mod > Faction (each faction with how many of the mod's items it has on) and back. Y (F) picks the target: "Faction arsenal" or one profile of whitelist.json; a line under the header says what a switch does for it. A (Enter) opens a level or switches an item, X (R) switches the selected mod for the open faction or the selected category as a whole, R3 (V) sets it back to what whitelist.json says; holding R3 (V) sets everything on the screen back (on the category list the whole mod, on the item list the items shown, e.g. the search results). B (Esc) goes back. Menu (X) opens a search (name or file name): inside a category it filters the category, on the category list it lists the matching items of the whole mod; X (R) then switches all items found, for example every "coyote" pouch at once. Items marked `* (set here, V resets)` carry a browser rule, V shows only for them; two items of the same name show their file names; on the item list the selected item shows on the right in a vanilla inventory slot, as in the arsenal. "Default" (or off for everyone) also takes an item the browser added out of the crate again, at once. Switching on an item the faction's crate does not list adds it to that crate (with its ammo). Switches are staged, not applied at once: they show as `* staged`, and the path line counts them. B (Esc) on the faction list then opens the review page: per target (faction arsenal, each profile) how many items go on, off and back to default, by mod, and which items join a faction's crate. "Apply" saves `arsenal.json` (the first change of a mission keeps `arsenal.json.bak`) and sends the rules to every player once; "Discard" drops the staged switches; "Back" returns to the browser with the switches still staged. Until "Apply" the players and the server keep the saved rules. "Reload QM files", the role manager and a restart drop staged switches; a base kit toggle or "Release arsenal" saves them with its own change. QM never rewrites whitelist.json: arsenal.json lies on top of it. A switch in the faction arsenal holds for every role below it: "On" puts the item into the faction's crate and releases it for every role, also over a role's categories; "Off" blocks it for every role, also roles without a profile. Such a switch resets what single roles set for the switched items (the log names them in `QM_Browser_OverridesCleared`); with `arsenal.preserveRoleOverrides` on ("Preserve role overrides") the roles keep their own setting. "On" or "Off" for a profile then sets an override for that role only, and it wins over the faction arsenal until the next switch there. Each item also names the factions whose catalogs list it, the items are sorted by origin (the selected faction first), and factions players cannot join are marked "not playable". `[+]` marks an item switched on for the role that this faction's crates do not have yet (rules for a profile hold for every faction, the crate is per faction); Enter adds it. `[!]` marks an item switched on that is still off; the right side names the reason (a deny in the profile, also of a parent prefab with its file name, a category the profile does not allow, `arsenal.medicalKits` off, or not in this faction's crates). Rules for a profile are not per faction, like the whitelist itself. Items that no catalog lists do not show; add them with `extraItems`.
- **Role manager ("Role manager" in the toolbar dialog, Menu or X):** the roles of roles.json in deploy menu order, one line each with state, name, faction, limit and "GM only". Up/down pick a role, A (Enter) opens its fields: name (A types it; a string table key such as `#AR-Role_Medic` shows translated and stays until you type a new name), faction (`*` for every playable faction), icon (the vanilla `ROLE_*` labels), limit (0 to 99), soldier (the faction's soldier catalog, "automatic" for the vanilla choice; for a `*` role one soldier per faction, LB/RB pick the faction, written to `factionPrefabs`), only by Game Master, active. While a role is open, its soldier shows on the right (for "automatic" the one the deploy menu shows). Left/right change a value, B goes back. "Arsenal items of this role" closes the manager and opens the arsenal browser with the role's profile as target. On the list: Y (F) copies the selected role into a new one right below it (ID made from the name; aliases, soldier, base kits and `baseKitItems` copied). Its `whitelist` is its own ID, and arsenal.json gets a profile entry with `"base": "<source profile>"`, so QM reads the source's whitelist.json profile again under the new ID, with the source's browser rules; from then on the two profiles are switched apart. A source without a whitelist.json profile gives a copy without one. X (R) switches a role on or off, LB/RB (Q/E) move it, holding R3 (V) twice deletes it (the first hold asks): loadouts.json loadouts that belong only to it are switched off (their `roles` stay, so you can give them a role again), loadouts of several roles lose the ID, and its own arsenal.json profile goes. The last role cannot be deleted. Each change writes roles.json at once (the first of a mission keeps `roles.json.bak`); one second after the last change QM reads roles, rules and loadouts again and sends them to every player, as "Reload QM files" does. If another mod provides the roles (`sources.roles`), the manager says so: it still edits roles.json, which then does not apply. `aliases`, `vanillaRole` and `baseKitItems` stay file-only.
- **Weapon racks ("QM: rack shows"):** double-click a weapon rack (or "Edit attributes"): "Everything" shows what the rack's arsenal offers, minus items switched off for everyone; a role shows only what that role may take in the rack's faction (its whitelist profile, or the faction default). The vanilla attributes of the rack narrow the list first: its faction and its weapon types (rifles, machine guns, launchers…), so "BWAR, rifles, rifleman" is a rack of Bundeswehr rifles a rifleman may take. Items that no longer fit leave the rack at its next refresh (4 seconds). The choice lasts until the server restarts. Who may: `gm.rights` `settings`. A weapon taken from a rack is a pickup: only `arsenal.guardPickups` makes the inventory guard check it.
- **Toolbar button "Quartermaster":** "Reload QM files" reads all QM files again without a restart. A file with an error is not loaded, the old state stays, and the log names the error (`QM_Config_Invalid`).

## After a start: check the log

QM writes one line per event to the server's `console.log`, in the format `[QM][<level>][<area>] <key>: <message>`. After each change, look for these:

```sh
grep -E "\[QM\]" console.log | grep -E "Loaded|Invalid|Missing|error"
```

| Key | Meaning |
| --- | --- |
| `QM_Config_Loaded` | quartermaster.json read; the line lists every value in effect |
| `QM_Config_Reloaded`, `QM_Config_Applied` | QM files read again (toolbar, setup page with roles or radio changed) or the current state applied to every player after a settings change, each with its time in ms; a frame of more than about 50 ms here is worth reporting |
| `QM_Config_OldName` | QM read the old name `config.json`: rename it to `quartermaster.json` |
| `QM_Roles_Loaded`, `QM_Roles_Published` | Roles read, and how many deploy menu slots they use. In a Game Master scenario that starts without a playable faction this is 0 at first |
| `QM_Camo_Mapped` | `camo.override` is on: a faction's soldier is spawned as the named soldier of the chosen set, or kept because the set has no matching soldier. Once per soldier and machine |
| `QM_Roles_FactionPlayable` | The Game Master made a faction playable; its roles were added to the deploy menu |
| `QM_Whitelist_Loaded` | Profiles, faction defaults, and profiles roles.json names but whitelist.json does not define |
| `QM_Items_Scanned` | Items found in the arsenal catalogs per faction and category |
| `QM_Whitelist_Created` | First start: whitelist.json was written without rules |
| `QM_ExtraItems_Added` | Items `extraItems` added per faction |
| `QM_Config_Invalid`, `QM_Whitelist_Invalid`, `QM_ExtraItems_Invalid` | A value QM could not use, with the file and the reason; the default applies |
| `QM_Source_Missing` | A configured provider mod is not loaded; the fallback applies |
| `QM_Guard_Removed` | The inventory guard removed an item (or would have with `arsenal.guard` set to `log`): player, item, reason |
| `QM_Browser_Released` | "Release arsenal": who released which factions, how many items were switched on, how many role settings were removed |
| `QM_Locker_ApplyFailed` | A loadout could not be taken: the full report (the Game Master sees one sentence in the game) |
| `QM_Loadout_ItemsMissing` | Server start: a loadout holds items no loaded mod provides (named), so taking it skips them (or fails with `locker.strictApply` on). Load the mod or recapture the loadout |
| `QM_Locker_Applied` | A loadout was taken; "moved: …" lists mod clothing that went to another slot of its kind than the one saved, "skipped N (M items): …" the items that could not be equipped, each with its name from `itemNames`, place and reason. The player gets one notice with the loadout, the number and up to three skipped item names. The check after it expects up to as many extra items as were skipped (a container's own default content in their place) and names them ("in place of N skipped item(s)") |
| `QM_Locker_OfferChanged` | A take from the locker menu or a "Take loadout" action was refused: the slot no longer holds the loadout the player saw (a loadout was saved, overwritten or deleted in between). The player is told and gets the new offer |
| `QM_BaseKit_WithoutRole`, `QM_BaseKit_WithoutRoleFailed` | `kits.withoutRoles`: a player spawned without a QM role and got the base kit (or it failed), with the report |
| `QM_Loadouts_Converted` | Server start: loadouts that had only `data` got their `gear` (first start after the update) |
| `QM_Rules_Survey` | Server start: how many items the default profile allows and why the rest is hidden. Player log: the same for the player's role; if the two differ, the rules did not arrive whole |

## Known limits of 1.9.11

- **Arsenal view mods** such as WCS_LoadoutEditor replace the crate view: the QM search field and category bar are missing there. Menus that ask the vanilla arsenal for its items (the Bacon Loadout Editor, for example) list only the items the player's role may take when `arsenal.guard` is `remove`; a menu that reads the catalogs itself may still list hidden items. Taking them is still refused and removed.
- **Magazine in the weapon after taking a loadout:** a partly used magazine inside the weapon is filled on the server at once, but the player's ammo display shows the old count until the next shot or reload. Magazines in pouches are replaced and show correctly.
- **Weapon slots refuse an item while the weapon is busy** (seen: the underbarrel grenade launcher still reloading after a shot): the item goes into the inventory, and QM puts it into the weapon again 2 seconds later (`QM_Locker_RefusedRetry`). If the slot is taken by then, the item stays in the inventory. The server log notes it as `moved:` in `QM_Locker_Applied`.
- **Items a faction lists without arsenal data** (vanilla: the GP-25 for US; mods: some GRS plates and patches) cannot be added to that faction's crates through the arsenal item selection: they stay "not yet in the crates". The log shows `QM_ExtraItems_Invalid`. Planned for a later release.
- **Shotguns** with a tube magazine are untested (no mod with a shotgun was available).
- **Arsenal browser:** rows are not clickable with the mouse yet; use the arrow keys. "All on / off" switches a whole mod or category; single items are switched on the item list.
- **baseKitItems** are not checked against the whitelist yet: an item the role may not take is still given at spawn.
- **Not yet in this version:** predefined groups and QM Muster come in a later release.
