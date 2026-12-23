# Changelog

All notable changes to Quartermaster are documented here.
The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).
Versions: `<Reforger major>.<minor>.<release>` (first release `1.9.0` for Reforger 1.9; every further release raises the last number), `0.x.y` during development.
All add-ons (QM Core, QM Muster, QM MCF-Compat) share one version number and are released together.
German version: [CHANGELOG.de.md](CHANGELOG.de.md).

## [Unreleased]

### Added

- **Quartermaster - Muster** (new add-on on top of QM Core), first part: fixed groups from `groups.json` with names, descriptions, sizes and several radio frequencies, built at game start. With `"sources": {"groups": "muster"}` in quartermaster.json. `replaceVanillaGroups` removes the scenario's empty groups, `allowPlayerGroups` closes new player groups, `allowedIdentities` lets only listed players join (the server refuses everyone else with a notice, and vanilla never puts anyone into such a group on its own). The radio of a player is tuned to every frequency of the group, as many channels as it has. The names survive a leader change, the frequencies of the file are kept free from other groups, and the groups are not doubled when a save is continued.
- **Quartermaster - Vehicles** (new add-on on top of QM Core): vehicles per faction and role with limits, from `vehicles.json`. A rule names vehicles by prefab (its children included) or by part of the path, the roles that may request them and how many may exist at once per faction. Checked on the server at vehicle depots; a refused player gets a notice. Vehicles of the Game Master and the mission are not touched. Limits still count after the server continues a save, and "Reload QM files" reads vehicles.json again.
- **Quartermaster - CSI Compat** (new add-on for QM Core and Coalition Squad Interface): CSI's squad display shows the QM role (RTO, engineer, AT, sniper, grenadier, MG, medic, from the role's `iconLabel`) instead of guessing it from the gear. Set again after a group change and at every spawn.
- **Quartermaster - CMA Compat** (new add-on for QM Core, works with Congos Mission Architect): with `"sources": { "roles": "cma" }` in quartermaster.json, CMA's role kits take the deploy menu instead of QM roles; the factions' own loadouts and the vanilla "Save loadout" (with CMA's "/ role kit") come back, and the arsenal follows the QM role that matches the kit. The default `qm` keeps QM roles, and CMA's kits stay hidden for factions with QM roles.
- `sources.groups` in quartermaster.json (default `vanilla`: the scenario or a group mod owns the groups, as before).

### Changed

- quartermaster.json: choice values are read without regard to case (`"LOG"` works like `"log"`), and the `QM_Config_Loaded` log line lists every setting. Internally every setting is described once in a table, which reads, checks, writes and logs it.

## [1.9.11] - 2026-12-23

Hotfix: patches and other items with a mod's own arsenal type show in the crates, the category bar for crates opened by double click, items no arsenal lists with QM roles off.

[Fixed] Crates also list items whose arsenal type only their mod knows, such as the rank, unit and name patches of the Bundeswehr mod. No vanilla crate shows such a type, so the items were released in QM and still missing from the crates. QM now sorts them by what they are: patches appear in every crate that carries clothing, under "Clothing". Medical and weapon crates stay without them, and the role's rules apply as for any other item.

[Fixed] The category bar also shows next to an arsenal crate opened by double click in the inventory, and hides when that crate is closed.

[Fixed] With QM roles off, items no arsenal lists (such as the animation items of BON Action Animations) stay allowed after the first server start too. QM had written "unclassified": "deny" into the new whitelist.json itself and later took it for the admin's choice.

[Changed] The category bar at arsenal crates shows how many items each category has, in brackets.

## [1.9.10] - 2026-12-19

Feature release: ammo for the whole faction and for carried weapons, a review page and two views in the arsenal browser, factions and roles chosen when saving a loadout, an edit dialog for saved loadouts, the IFAK choice on the settings page, up to 50 loadouts per locker.

[Added] Setting "Arsenal: ammo allowed for" (arsenal.ammo): which ammo a role may take beyond the categories of its profile. "Role weapons" is the old rule, ammo for the role's own weapons. "+ Carried" also releases ammo for every weapon the player carries, picked-up ones and their attachments included: 40 mm for a picked-up rifle with grenade launcher. "+ Faction" also releases ammo for every weapon any role of the faction may take, so an ammo bearer can carry rockets for the anti-tank gunner. "Any ammo" releases every ammo of every faction, enemy ammo included. A deny on the ammo always wins. With QM roles off the setting also acts: "+ Carried" narrows ammo to the own faction's plus ammo for carried weapons, "Any ammo" lifts the enemy block for ammo; "Role weapons" is greyed out then, and "+ Faction" leaves everything as before. The new default is "+ Faction": servers that want the old rule set it to "Role weapons". Asked for by a player of the Fsch group after a mission (no 40 mm for a picked-up G36 with AG40, Panzerfaust 3 rockets only for the anti-tank role).

[Added] "Enemy weapons (crate and loot)" (`arsenal.enemyWeapons`) has a third value, "Pick up only" (`pickup`): enemy weapons and their ammo never come from the crate, but anyone may pick them up from the ground, the dead and vehicles, whatever the role. "Arsenal: enemy weapons/clothing" are now named "Enemy weapons/clothing (crate and loot)", because they always covered loot as well.

[Added] Settings page "IFAK: medical items for every role": one button per medical item of the loaded mods, read each time the page opens. The Game Master picks which ones every role but the medic may take; the medic takes all of them. Saved as "medicalIfak" in arsenal.json, over whitelist.json; greyed out while QM roles are off.

[Added] "Save loadout in QM" asks which factions the loadout is for (one flag per faction of the mission, playable or not) and which roles (one button per active QM role of the chosen factions, or "Every role"; the own role is preselected), several of each; a line names the choice. Before, a loadout was always for the own faction and the current role.

[Added] Arsenal browser: a review page. Switches are staged and marked "staged"; leaving the browser shows what changes per target (faction arsenal, each role profile) by mod, and which items join a faction's crate. "Apply" saves arsenal.json and sends the rules once, "Discard" drops the switches. Replaces the 1 s quiet time.

[Changed] The arsenal browser opens on the factions: Faction > Mod > Category > Item, with on/total counts per mod. On the first list RB (E) switches to Mod > Faction, which shows on/total per faction for a mod.

[Changed] Locker menu, Manage: F (Y on a controller) opens the save dialog for the loadout on screen to change its name, factions and roles in one step; it replaces "Rename" and the role stepping. Roles without a button in the dialog (inactive, or of a faction not shown) stay on the loadout unless "Every role" is picked.

[Changed] Lockers offer up to 50 loadouts (`locker.slots`, now 20 by default). The action menu still shows at most 12; the locker menu (`locker.menu`) shows all of them. A quartermaster.json that already names `"slots": 12` keeps 12.

[Changed] QM's built-in IFAK list (bandage, tourniquet, morphine, ACE basics) is gone: until the Game Master chooses on the settings page (or whitelist.json names "medicalIfak"), roles with medical_ifak may take every medical item.

[Changed] GM settings: a third page "QM loadouts" holds the IFAK, base kit, capture and locker settings, so the main page stays short with ACE Medical. "QM roles" and its three settings sit at the top of the "QM setup" page.

[Changed] The settings pages are sorted by area: roles, base kit, locker, arsenal, spawn and radio, access and GM rights. Settings that depend on the one above them are indented with the vanilla arrow and greyed out while it is off, such as "Base kit: radio" under "Base kit: items" and the pickup check under the inventory guard.

[Changed] The radio choice moved from the setup page to the settings page, under "Base kit: items", as "Base kit: radio"; it is greyed out while the radio button is off. On the setup page, "10 default roles" is now "Reset to 10 default roles".

[Changed] QM settings page: every setting names its area first ("Locker:", "Roles:", "Arsenal:", "Radio:", "Player list:", "Spawn:"), and choices name what they choose. Before, "Loadouts shown" and the new ammo setting both offered "Own role" and "Whole faction", which a tester mixed up. Also "Admins + GMs" instead of "Both", "Admins only", "Every player".

[Changed] loadouts.json and roles.json keep only "gear": the vanilla loadout text ("data") is no longer stored next to it; an older file loses it on the next save once it is converted.

[Changed] "Repair loadouts" first shows what it would do (the loadouts that lose items, with their names, and what it tidies up) and repairs only on "Repair". It now also drops name entries of items a loadout no longer holds and the old "data" field next to a readable "gear"; QM before 1.9.7 cannot read such loadouts any more, loadouts.json.bak keeps the old file.

[Changed] The inventory guard log names the crate item a removed part came with (for example the plates of a vest).

[Fixed] Large modsets and groups: the locker offer, preview, admin list, arsenal browser, role manager and quick bar travel in parts like the item rules, so long lists can no longer arrive cut off.

[Fixed] Save dialog: reaching the name's character limit no longer saves and closes the dialog.

[Fixed] The inventory guard no longer removes built-in parts that are hidden from the inventory and cannot be dragged, such as the storage of GRS backpacks and backpanels ("GRS: Bags Storage Component"), when they arrive with their backpack, vest or clothing, also if the arsenal browser switched them off for everyone. Visible parts such as armour plates are checked as before.

## [1.9.9] - 2026-12-12

Feature release: arsenal item selection by origin, loadouts for several factions, cascading switches, loadout repair, settings that grey out, BON Action Animations support, weapon attachments by attachment type.

[Fixed] Loadouts saved on one modset lost weapon attachments on another. Mods that add attachment slots (AttachmentFramework, RIS Laser Attachments, Tactical Animation Overhaul and others) renumber a weapon's slots: the M16's flash hider, saved in slot 4 on vanilla, sits in slot 10 on such a modset. QM emptied slot 10, could not put the flash hider into slot 4 and left the rifle without one (QM_Locker_ApplyMismatch: missing FlashHider_M16). Weapon attachments now go by their attachment type, as clothing goes by its area type: an attachment stays in the slot that already holds the same prefab, otherwise it goes to a slot that takes its type; items without a type keep their slot number. The take report names each move. Checked with every rifle, machine gun and sniper rifle of vanilla, BWAR and RHS Status Quo (690 weapons, slot numbers deliberately scrambled).

[Added] "Repair loadouts" in the Quartermaster dialog of the Game Master toolbar: takes every item whose mod is not loaded out of every loadout, with its content, keeps loadouts.json.bak and names each change in the log (QM_Loadout_Repaired). Before, such items were only skipped at every take. Moving an item that does not fit its slot follows later.

[Changed] Arsenal item selection, cascade: a switch in the faction arsenal now holds for every role below it. "On" releases the item for every role, also over a role's categories (before, on only filled the crate and a role's categories could still hide the item, as with the radios for riflemen on the group server); "Off" blocks it for every role. Such a switch resets what single roles set for the switched items, unless the new setting "Preserve role overrides" (arsenal.preserveRoleOverrides, default off) is on; the log names the roles (QM_Browser_OverridesCleared). A switch for a role stays an override for that role.

[Added] Setting "BON Action Animations items" (arsenal.compatBonItems, default on), shown on the QM settings page only while BON Action Animations is loaded: its animation items pass every item rule, so the inventory guard no longer removes them, with QM roles on or off.

[Changed] QM settings page: settings that only act with QM roles on (role limit scope, role on the map, role lock, take assigns role, which loadouts the locker shows) are greyed out while "QM roles" is off, and "Check picked-up items" while "Inventory guard" is off, as vanilla greys out the respawn time when respawn is off.

[Added] Loadouts for several factions: "faction" in loadouts.json takes a comma list ("BWAR, US") or "*" for every faction. The locker offers the loadout to each listed faction and applies it to the taker's faction; the management view shows the factions after the name. Found on the Fsch server: the unit plays as BWAR on one scenario and as US renamed "Bundeswehr" on another, and its 15 BWAR loadouts were not offered to US players.

[Added] Arsenal item selection: every item names the factions whose catalogs list it ("· US, USSR"), and the items of a category are sorted by origin: the selected faction's own items first, then each other faction, then items of no faction. Factions players cannot join are marked "not playable", so an admin does not switch items for the wrong faction.

[Fixed] With QM roles off, items no arsenal catalog lists (helper items of mods, such as the animation items of BON Action Animations) were refused and removed by the inventory guard. Without a profile they now pass, unless whitelist.json sets "unclassified" itself. The "everyone" allow and deny of whitelist.json now apply to players without a profile too.

## [1.9.8] - 2026-12-12

Hotfix: "All on / off" in the arsenal item selection switches a category off again.

[Fixed] "All on / off" in the arsenal item selection could not switch a category off when it held items that were switched on but not yet in the faction's crates: it sent "on" again on every press. Such items now count as switched on, so the second press switches the whole category off and takes the added items out of the crates again.

[Fixed] An item added to another faction's crate now takes its catalog entry with arsenal data. Vanilla lists some items twice, once without arsenal data (the GP-25 sits in the US inventory catalog only with a supply cost), and QM took the first entry and gave up ("is in no arsenal catalog and cannot be added yet"). Items that the target faction itself lists without arsenal data, such as the GP-25 for US, still cannot be added; that follows in a later release.

## [1.9.7] - 2026-12-11

Loadouts that survive mod clothing and missing mods, item rules that follow prefab inheritance, and uniforms of any faction for every spawn.

[Fixed] Loadouts with clothing from mods that add their own character slots (GRS, SHS, FORTEX and others) could not be taken on another kind of soldier or after the mod order changed: "… does not fit where it was saved". These slots are numbered by soldier and mod order, so the saved number pointed at a slot of another kind. Clothing now goes to a free slot of its kind; the server log lists each item it moved (`QM_Locker_Applied`, "moved: …").

[Fixed] Since 1.9.0, Quartermaster kept some of the game's own catalogs from loading ("Unknown class 'SCR_EntityCatalog'" in the server log, 7 times): the supply containers you can carry in the inventory and the static weapons on tripods of US, USSR and FIA. The inventory looks up carried supply containers in the first of them. Mods with the same fix, such as FORTEX Framework, hid it when they were loaded after Quartermaster. All catalogs load again; the rest of the game's catalogs is unchanged.

[Fixed] The "Take loadout" actions at a locker took whatever loadout lay in the slot when the server got the request. If the offer changed in between (a loadout saved, overwritten or deleted), a player could get another loadout than the one they chose. The action now sends the loadout the player saw, as the locker menu does; if the slot holds another one, nothing is taken, the player is told and sees the new offer (`QM_Locker_OfferChanged`).

[Added] With roles off and `kits.withoutRoles` on, the deploy menu previews the soldier with the base kit he spawns with: no rifle, helmet, vest or backpack. With roles on it shows the role's soldier as before.

[Changed] The setup page tab is now "QM setup" and its radio row "Radio for every player": uniforms and radio also apply to spawns without a role. "Save and close" no longer counts loadouts and base kits to capture again: a loadout goes on the soldier of another set or faction completely, as the self-test now checks (US loadout on a USSR soldier).

[Fixed] After taking a loadout with a skipped item, players could also get "Some items of the loadout could not be equipped.": a vest or backpack had put its own default pouch where the skipped item was saved. Up to as many extra items as were skipped are now expected; the server log names them (`QM_Locker_Applied`, "in place of … skipped item(s)").

[Changed] Opening the Game Master's scenario properties no longer stalls the server: the QM setup page read the uniform sets of every faction again for each of its rows and every radio name 17 times (about 600 ms per opening with a large modset, now about 25 ms). "Save and close" on the setup page is faster too: when only uniforms changed, Quartermaster no longer reloads roles.json, whitelist.json and loadouts.json (on a server with 100 loadouts that took about 100 ms in one frame) and no longer sends the arsenal's extra items to every player again. The server log gives the time of every reload and apply (`QM_Config_Reloaded`, `QM_Config_Applied`).

[Added] At server start, Quartermaster logs every loadout with items that no loaded mod provides (`QM_Loadout_ItemsMissing`, with the item names), so the admin finds out before a player does at the locker. The loadouts stay offered.

[Changed] A loadout with items that cannot be equipped (their mod is not loaded, or there is no room) is now taken anyway: everything else goes on, the player gets one notice with the loadout, the number and the names of the skipped items ("Not equipped (1, mod not loaded or no room): …"), and the server log names them (`QM_Locker_Applied`, "skipped …"). The same applies to base kits. The new setting `locker.strictApply` ("Strict loadouts", default off) brings back the old way: the loadout goes on completely or not at all.

[Changed] loadouts.json and roles.json keep each loadout and base kit as a readable `gear` object (the items, their slots and storages) instead of only the game's loadout string. Existing files are converted on the first start; the old `data` string stays next to it for one release, so a server can still go back to 1.9.6. The supply cost and the locker menu's item list are read from `gear`.

[Added] Base kit without roles: with QM roles off, players can still get the QM base kit instead of the scenario's full gear (setting `kits.withoutRoles`, "Base kit without roles", on by default; greyed out while roles are on). They spawn with their clothing, the items chosen below and the all-roles `baseKitItems`.

[Added] Base kit items: three buttons on the settings page, Map, Compass and Radio (`kits.map`, `kits.compass`, `kits.radio`, all on by default), decide alone whether a base kit has a map, a compass and a hand radio: off gives none, even if baseKitItems lists one; on gives exactly one (the one in baseKitItems, else the soldier's own, else the first of the faction's arsenal), so a map in baseKitItems no longer comes twice. baseKitItems is for everything else. Switching one on also switches the item on for everyone in the arsenal, even if a rule elsewhere denies it.

[Added] Uniforms on the setup page, in two steps per playable faction: "Uniform faction (US)" picks whose uniforms the faction wears (itself or any faction of the modset, also one not in the mission), "Uniform set (US)" one of that faction's sets (for example the Bundeswehr's Tropentarn on the US side). Both are dropdowns, so long lists no longer overflow. Above them, "Override faction uniforms" (`camo.override`, default off) switches the choice on: every spawn of the faction comes as the matching soldier of the set, with a QM role and also without one (base kit), and the deploy menu shows that soldier. The soldiers keep their faction. Off brings back the scenario's and the roles' own soldiers; the choice is kept in `camo.sets`. The page no longer rewrites the roles' soldiers in roles.json. Picking another uniform faction fills the set list below with that faction's sets at once.

[Changed] Item rules follow prefab inheritance: the nearest rule wins. Switching an item on releases it even when a parent prefab is denied or switched off (for example a GRS_Stranddhogg_Coyote under a denied GRS_Stranddhogg_Base), and switching it off blocks it even when a parent is allowed. The arsenal selection, crates, weapon racks, other arsenal menus and the inventory guard all show and enforce the same result. "Why is this off?" names the parent prefab whose rule decided.

[Changed] Items switched on for everyone in the arsenal selection now also win over an off on their parent prefab for players without a profile (roles off, or no whitelist profile).

## [1.9.6] - 2026-12-10

Feature release: QM roles can be switched off. With `roles.enabled` off, Quartermaster is a simple arsenal control: the Game Master decides in the arsenal item selection what is in the crates, for everyone, without roles, profiles or JSON work. Units that want roles keep them as before. Also: long loadouts work again, the Game Master sees why a loadout fails, the arsenal can be released in one step, and the item selection files items under the right mod.

[Fixed] Loadouts of more than about 8,000 characters (for example a full medic loadout) could not be taken: "The loadout could not be equipped", and the server log said "loadout string is not readable". The text was cut at 8191 characters. Loadouts of any length are read whole now.

[Added] When a loadout cannot be taken, the Game Master sees the reason in one sentence: an item that does not exist on this server because its mod is not loaded (with the item's name), an item that does not fit, a loadout made for another kind of soldier or another faction. Players still see the short message; the full report stays in the server log (`QM_Locker_ApplyFailed`).

[Added] loadouts.json remembers the file names of the items in each loadout (`itemNames`), written on capture and when the file is loaded on a server that has the mods. Existing loadouts get them on the first start with 1.9.6.

[Added] Release arsenal: the Quartermaster toolbar dialog has a new button "Release arsenal". It switches every item on for everyone, for every faction, for the chosen faction's side (the factions friendly to it) or for the chosen faction alone, and removes the role settings of the arsenal item selection for those items. A second step names the factions and asks before anything changes; arsenal.json is saved with a backup. Role categories from whitelist.json still apply.

[Added] Loadout manager: "Change role" sets the role a loadout is for, one role of the faction after the other and then every role. The admin view shows each loadout's role.

[Added] Setting `roles.enabled` ("QM roles" on the settings page, default on). Off: no QM roles; the deploy menu shows the scenario's own roles, players spawn without a QM base kit, every player may take every item except those switched off for everyone, and the locker offers every loadout of the faction without giving a role. Switching it on brings the roles back at the next spawn.

[Fixed] The arsenal item selection filed many items under a mod that only changes them (for example vanilla magazines under SHS Modular Framework). An item now sits under the mod that holds its file; items that inherit from vanilla parents stay under their own mod. The switches in arsenal.json are kept.

[Changed] Faction names carry their key, for example "Bundeswehr (BWAR)", in the arsenal item selection, the role manager and the setup page, because a mission can give two factions the same name.

## [1.9.5] - 2026-12-10

1.9.4 published again. After the 1.9.4 upload the Workshop refused Quartermaster to dedicated servers in every version ("Addon has dependencies which are not supported on any platform!"); the content is the same as 1.9.4.

[Fixed] Dedicated servers can download and start Quartermaster again.

## [1.9.4] - 2026-12-10

Crates and loadout editors list items again when the arsenal browser switches many items off. Vehicle limits, extra items per player and the Coalition Squad Interface move to the next feature release.

[Fixed] With about 480 or more items switched off in the arsenal item selection, players saw no items at all: crates stayed empty and the Bacon Loadout Editor said "This Arsenal doesn't seem to have items!". The item rules sent to each player were cut at 8191 characters on the player's side, so the role profile lost its allowed categories. The rules now arrive whole, however many items are switched off.

[Changed] The item rules reach the player in parts. The server log names their length (`QM_Rules_Sent`), the player's log what arrived (`QM_Rules_Received`) and why items are hidden (`QM_Rules_Survey`); the server log shows the same count for the default profile at start, so the two can be compared.

## [1.9.3] - 2026-12-10

The locker menu opens without loadouts. Vehicle limits, extra items per player and the Coalition Squad Interface move to 1.9.4.

[Fixed] With `locker.menu` on, "Open locker" was missing at lockers without a saved loadout, so players could not reach the face choice. The menu now opens there too, says that no loadouts are saved yet, and offers the face choice and, to those who may capture, the management view.

[Fixed] The content browser filter and the locker attribute tab read "QM main config" since 1.9.2; they read "Quartermaster" again.

[Fixed] The game settings show "QM main config" before "QM setup (roles)".

## [1.9.2] - 2026-12-10

The Game Master pages save themselves. Vehicle limits, extra items per player and the Coalition Squad Interface move to 1.9.3.

[Changed] The vanilla "Save and close" of the game settings now writes quartermaster.json on the server (old file as `quartermaster.json.bak`). The "Save to server" button of the Quartermaster toolbar dialog is gone: it was easy to miss, and values changed only live were lost.

[Changed] The setup page applies with "Save and close" as well; the "Apply setup" row is gone. The page opens with what applies now (the camouflage set the faction's roles use, the current radio), and only answers that differ from it are written.

[Changed] roles.json.bak is written once per mission, on the first change from the setup page or the role manager, so a second save keeps the file as it was before the first change.

[Changed] The two pages are named "QM main config" (quartermaster.json) and "QM setup (roles)" (roles.json), so the tab says which file it changes.

[Added] `spawn.radioBackpack` and the Game Master rights (`gm.rights`, one switch each for edit lockers, change roles and QM settings; admins only) on the main config page.

[Fixed] Applying the setup page no longer reads quartermaster.json again, which dropped settings changed live on the main config page.

## [1.9.1] - 2026-12-10

Configuration in the Game Master, the locker menu and the Quartermaster arsenal.

[Added] Text search in arsenal crates: a search field above the item list hides every item whose name does not contain the text, in the game language; it combines with the category filter. The crate rebuilds once you pause typing; Enter applies the search at once and frees the mouse for taking.

[Added] Category bar in arsenal crates: a column left of the crate, one button per category that has items in the open crates (All, Rifles, Ammunition and so on); a click picks it, Ctrl+F or L3 moves the highlight through the same bar.

[Added] Locker menu (`locker.menu` in quartermaster.json, off by default): one action, "Open locker", opens a menu that shows one loadout at a time with its name, cost, a 3D figure of the soldier wearing it and its items grouped as in the arsenal filter. Q/E, the bumpers or the arrows page through the loadouts, Enter or A takes one. With the menu on, the locker drops its "Take loadout" actions; save, base kit, overwrite and delete stay.

[Added] Quartermaster settings in the Game Master: the vanilla game settings dialog gets a page "Quartermaster" with the simple values of quartermaster.json (cost mode, locker menu, arsenal guard, enemy weapons and clothing, role lock, capture rights and more); changes apply at once. A "Quartermaster" button in the editor toolbar offers "Save to server" (writes quartermaster.json, the old file stays as `.bak`) and "Reload QM files" (reads all QM files again without a restart; a file with an error is not loaded and the old state stays). Who sees them: `gm.settingsAccess` (`admin` by default, `both` with Game Masters who have the right `settings`, or `none`).

[Added] Setup page "Quartermaster setup" next to it: the role catalog (keep your own roles or the 10 default roles) and, per playable faction with several camouflage sets in its soldier catalog, the camouflage (for example Bundeswehr Flecktarn or Tropentarn, US Regular or Green Berets). "Apply setup" writes roles.json (the old one as `roles.json.bak`), picks the matching soldier for every role by name, loads it at once and says how many saved loadouts sit on soldiers that changed. "Radio for every role" is a dropdown with every hand radio in the arsenals of the loaded mods (for example the MPU5 with GRS); the chosen radio replaces the one the soldiers spawn with and is tuned to the group frequency.

[Added] `arsenal.sidearmForAll`: every whitelist profile may take pistols.

[Added] Game Master attribute "QM: rack shows" on weapon racks: pick a role, and the rack shows only what that role may take, in the rack's faction; it swaps the rest within a few seconds. Together with the vanilla rack attributes faction and weapon types it makes, for example, a rack with Bundeswehr rifles for marksmen. Lasts for the session.

[Added] `arsenal.gmSeesAll` (off by default): with it on, a Game Master sees and takes every item; off, the Game Master's role rules apply as for every player.

[Added] `deploy.roleOnMap` (on by default): players pick their role once, on the map next to the spawn point. Joining a faction preselects its first free role, so the first deploy menu no longer asks for the role. If no role is free, the list shows as before.

[Added] `baseKitItems` in roles.json: items every player of a role (or of every role, at the top level) gets on top of the base kit, with count and faction, for example map, compass and the unit's radio. An item without room is logged as `QM_BaseKit_NoRoom`.

[Added] Loadout management in the locker menu for whoever may save loadouts: "Manage" (View, Tab) shows every loadout of the faction, switched-off ones included; move it up or down in the offer order, switch it off or on, rename it or delete it (press twice). loadouts.json gets the field `active`; every player's locker updates right away.

[Added] Arsenal browser in the Game Master ("Arsenal item selection" in the Quartermaster toolbar dialog): every item in the arsenal catalogs of the loaded mods, sorted by mod, then faction, then category, then item. Switch an item, a category or a whole mod on or off per faction and for everyone or one whitelist profile (Y). On for everyone puts the item into the faction's crate and leaves the choice to the role profiles; on for a profile releases it for that role. An item the faction's crate does not have yet is added to it, with matching ammo. Each switch applies at once and is saved in a new file, `arsenal.json`, that QM lays over whitelist.json (which it never rewrites). "Default" (R3, V) hands the item back to whitelist.json and takes items the browser added out of the crate again. A search (Menu, X) filters by name or file name, in a category or across the whole mod, and "All on / off" then switches every item found; holding V (R3) sets every item shown back to the whitelist. The selected item shows as in the arsenal; an item that is still off although switched on (`[!]`) names the rule that keeps it off. Works with a controller. Extra items removed from whitelist.json are now taken out of the crates on "Reload QM files" too, instead of staying until the restart.

[Added] Role manager in the Game Master ("Role manager" in the Quartermaster toolbar dialog, Menu or X): the roles of roles.json in the order of the deploy menu. Up and down pick a role, A (Enter) edits it: name (typed in), faction or all factions, deploy menu icon, limit, soldier (from the faction's soldier catalog; for a role of every faction per faction, LB/RB pick the faction), only by Game Master, active, with the soldier shown on the right. Left and right change a value. "Arsenal items of this role" opens the arsenal item selection with the role's profile picked. Y (F) makes a new role as a copy of the selected one, right below it, with its own copy of the arsenal profile; X (R) switches a role on or off; LB/RB (Q/E) move it up or down; holding R3 (V) twice deletes it. A deleted role's saved locker loadouts that belong only to it are switched off, not deleted. Every change is written to roles.json at once (the first of a mission keeps `roles.json.bak`) and reaches every player within a second; players keep their gear, players of a deleted role lose the role.

[Added] Face choice in the locker menu: "< Face 3/9 >" under the figure (d-pad or arrow keys) switches face and skin colour within the faction; it applies at once and after every spawn, kept per player and faction in `faces.json`. `locker.faceChoice` (settings page, default on) switches it off.

[Added] The figure in the locker menu and in the role manager turns with the right stick or a mouse drag.

[Added] Quartermaster arsenal for the Game Master: a wooden weapon crate reading "QUARTERMASTER / ARSENAL" on its lid, with the vanilla arsenal and the QM locker on it; locker faction and arsenal faction are one setting. Without a faction it serves each player the catalogue of their own faction, like the locker serves every faction.

[Added] New lockers and QM arsenals start with every role ticked in "Offered roles"; the Game Master unticks the ones a box should not offer. All ticked counts as every role, including roles added later.

[Added] QM icon in the Game Master: the toolbar button, the two settings pages, the QM boxes in the content browser and on the map, and an own "Quartermaster" category in the attributes of lockers, arsenals, weapon racks and players.

[Added] Content browser filter "Quartermaster" (with the other traits, at the top): shows the QM locker and the QM arsenal without a text search.

[Added] With `arsenal.gmSeesAll` off, a Game Master is treated as a player at the locker too: only their role's loadouts, and taking another role's loadout brings its role (`locker.takeAssignsRole`).

[Added] Other arsenal menus show only allowed items: menus that ask the vanilla arsenal for its items (for example the Bacon Loadout Editor) list on each player's machine only what that player's role may take, with `arsenal.guard` set to `remove`. Vanilla weapon racks drop an item switched off for everyone within a few seconds.

[Changed] "Capture loadout" is now called "Save loadout in QM", in all 13 languages.

[Changed] Game Masters follow their role's item rules like every player (crates, other arsenal menus, inventory guard); before, they saw and took everything. `arsenal.gmSeesAll` brings the old behavior back.

[Changed] Hand flares count as equipment (category `misc`) in the arsenal filter and in whitelist.json, no longer as pistols: a profile that allows `pistol` no longer allows hand flares.

[Fixed] Bundeswehr Tropentarn (3FT) soldiers spawned without map and compass with the automatic base kit. The cause is in the Bundeswehr mod: its 3FT soldiers put the trouser items into the storage of the Flecktarn trousers, so the game spawns none of them. Add them with `baseKitItems`.

[Fixed] roles.json written by QM keeps soldier prefabs as readable paths instead of bare GUIDs.

## [1.9.0] - 2026-12-09 (first Workshop release)

The first public release of QM Core. It contains everything below, the development versions 0.1.0 to 0.4.0 included.

The settings file is `quartermaster.json`, so it is not mistaken for the server's own `config.json`. A server that ran a test build (0.9.x) with `Quartermaster/config.json` keeps working: QM reads the old name while `quartermaster.json` is missing and logs `QM_Config_OldName`; rename the file.

[Added] Cost modes `conflict`, `supplies` and `fixed` for `cost.mode`. `supplies` charges the vanilla price from supply containers within 185 m of the locker in any scenario, for example Game Master missions; `fixed` charges the loadout's `cost` from loadouts.json, from the same containers. Only containers of the player's own faction, without a faction, or at a harbor are used, as for players at vanilla supplies. They are free when the scenario has supplies turned off, as vanilla arsenals are.

[Added] The locker carries a supply consumer and generator like a vanilla arsenal (same configs, 185 m range).

[Added] Settings per locker: a locker can serve one faction only and only loadouts of chosen roles. The Game Master sets them in the locker's attributes ("Locker faction", "Offered roles"), mission makers on `QM_LockerComponent` in the World Editor. Players of another faction see only a greyed-out "Locker of another faction", without the faction's name; players who get nothing because of the roles see "Only for other roles". Capture, base kit, overwrite and delete are only offered at a locker that serves the player.

[Added] Game Master changes to lockers survive a server restart that loads the save (`-loadSessionSave`), stored in `$profile:Quartermaster/lockers.json`.

[Added] `gm.rights` in quartermaster.json: `all`, `none`, or a list of functions; `editLocker` covers the locker attributes, `changeRole` the role of a player.

[Added] API: `QM_Api.GetLockerState` and `SetLockerState`, so other persistence mods can store the locker settings.

[Added] Roles from the Game Master: the "QM role" attribute of a player's soldier gives the player a role right away and keeps them in it until the GM chooses "Free choice", which also lifts the role lock. `gmOnly` in roles.json hides a role in the deploy menu until the Game Master gives it, for example commander or pilot. `gm.rights` function `changeRole`.

[Added] The player list shows each player's QM role icon, the same one as in the deploy menu, instead of the icon of the faction's player character that every QM role shares. `ui.playerListRoles` in quartermaster.json: `faction` (default, as vanilla), `all` or `off`.

[Added] The locker reads QUARTERMASTER instead of EQUIPMENT on the front and the lid, in the game's own stencil letters.

[Added] The Game Master can place the locker ("Quartermaster locker" in the content browser), in any game mode; scenarios can still place it in the World Editor. QM adds it to the Game Master's placeable entities without overriding vanilla configs, so other mods' additions stay intact.

[Added] Player texts now come from the mod's string table in all 13 game languages (German reviewed, the others drafts); before, every player saw the English fallback.

[Added] Locker loadouts per role: `roles` in loadouts.json lists the roles a loadout is for, and "Capture loadout" fills in the capturer's role. By default the locker offers a player the loadouts of their own role and open loadouts without `roles`; players without a QM role and the Game Master see all. The server checks again on take.

[Added] `locker.showLoadouts` (`role` or `all`), `locker.rolelessSeeAll` and `locker.takeAssignsRole` in `quartermaster.json`. With `takeAssignsRole` taking another role's loadout also gives the player that role, with role limits and the role lock as in the deploy menu; `QM_Api.GetOnRoleChanged()` reports it.

[Added] Taking a locker loadout fills the magazines the player already carries in the right place; before, a half-empty magazine stayed half empty (vanilla keeps items whose prefab already matches).

[Added] Change or remove locker loadouts in game: after taking a loadout, whoever may capture sees "Overwrite loadout" (the current gear replaces it, name and roles stay) and "Delete loadout".

[Added] `allow` and `deny` in whitelist.json also cover every prefab that inherits from the named one: one entry for a parent prefab releases all its children, for example the animation items of BON Action Animations (`AnimationPlayerItem_Base.et`), which the inventory guard removed with `unclassified: deny`.

[Added] "Capture loadout" asks for the loadout's name in a text field (up to 32 characters). It suggests the QM role, without a role the soldier type; before, a capture without a role was named after a vanilla placeholder text. On a console the field opens the on-screen keyboard.

[Added] The locker lists the loadouts of the player's own role first, then the others in file order; with `locker.showLoadouts: all` the other roles' kits no longer push a player's own kits out of the 12 slots. A loadout that is saved but does not fit into the slots now gets a message to the player and `QM_Capture_NotOffered` in the log, instead of silently missing from the locker.

[Added] Admin guide (`docs/ADMIN.md`) with every 1.9.0 setting, the log checks and known limits, plus example `quartermaster.json`, `roles.json` and `whitelist.json` in `docs/examples/`.

[Changed] During the cooldown the take actions stay active and count the seconds down in their name ("Take loadout: Grenadier (12 s)"); an early press gets "Please wait … seconds." Before, the greyed-out key could stay crossed out after the cooldown until the player looked away.

[Removed] The development scenario "QM test (Arland)" is no longer part of the mod, so it does not show in the scenario lists of servers and players. QM runs in any scenario; for a quick try use a vanilla Game Master scenario.

[Fixed] The first start now also creates `whitelist.json`, without rules: help lines explain `profiles`, `factionDefaults` and `extraItems`, so admins no longer have to copy the example to find the file. Nothing is restricted until profiles are added (`QM_Whitelist_Created`).

[Fixed] Right after a spawn the locker could show no loadouts for up to 30 seconds, even the ones of the player's own role: the server built the offer before the new character counted as the player's. It now sends the offer half a second later and logs it (`QM_Locker_OfferSent`).

[Fixed] Game Master scenarios that start without a playable faction (vanilla Game Master Arland, many PvE scenarios) offered no QM roles: QM published its roles once at the start, for the factions playable then. It now adds a faction's roles as soon as the Game Master makes it playable (`QM_Roles_FactionPlayable` in the log); factions already in the deploy menu keep their place, so no player's role changes.

[Fixed] The inventory guard no longer strips the built-in parts of clothing, for example the pouches, holster and canteen holder of an ALICE vest. No arsenal catalog lists them, so with `unclassified: deny` they counted as unknown items; they now count as part of the item they come with. This also covers the parts in a vest's loadout slots (magazine pouches, buttpack, first aid pouch, bayonet scabbard of the vanilla US soldier), which hang on the character itself; the group server saw them removed at every spawn of a player without a QM role.

[Fixed] `capture.allowed` set to `gm` or `both` now lets Game Masters capture, overwrite and delete loadouts; before, only logged-in admins could. The default is now `both`; existing quartermaster.json files keep their value.

[Fixed] First deploy menu: Q/E (LB/RB on a controller) switch between the pages of the role list. The list shows 6 roles per page, and before, roles from the seventh on could not be reached there. Two buttons at the bottom show the keys and can also be clicked.

[Fixed] The deploy menu preview shows each role's own character. In Conflict every role spawns as the faction's player character, so every role was previewed as the rifleman; the preview now shows the role's `characterPrefab`, or else the character its icon comes from.

[Fixed] A player who hosts the game (or tests in Workbench) got the automatic base kit instead of the role's kit: the weapon in hand could not be replaced right after the spawn. The host's base kit now follows one second later. The result check no longer reports every item as missing and extra on such a host.

[Fixed] A locker loadout no longer fails when a weapon slot refuses an item, for example the underbarrel grenade while the launcher is still reloading after a shot: the item goes into the inventory, the rest of the loadout is applied, and the item is put into the weapon 2 seconds later.

[Fixed] A paid locker loadout that cannot be applied (the player keeps the previous gear) gives the supplies back.

[Fixed] QM's string tables have their own entry in the project instead of the game's: before, they took the place of the game's own string table entry, which could hide game texts with some mod combinations.

## [0.4.0] - 2026-12-04 (M4 arsenal whitelist)

[Added] Item database: at start QM reads the arsenal catalogs of every faction in the mission (vanilla and mods) and sorts each item into a QM category, with magazine wells for weapons and magazines. The server log shows a summary (`QM_Items_Scanned`).

[Added] Extra arsenal items per faction: `extraItems` in `$profile:Quartermaster/whitelist.json` adds items of other factions or mods to a faction's arsenal crates, without a compat mod. An entry is a faction key (its whole arsenal), `faction:category` (for example `RHS_USAF:optic`) or a single prefab. Source factions that are not in the mission are read from the editor faction manager of the loaded mods, so RHS items can be added in a vanilla US/USSR mission.

[Added] Weapons added through `extraItems` bring their matching ammo (magazines, belts, rockets and grenades that fit a muzzle of the weapon). Add `:noammo` to an entry to add the weapons alone, for example `RHS_AFRF:launcher:noammo`.

[Added] Item rules per role: `profiles` and `factionDefaults` in `whitelist.json`. A role's `whitelist` names its profile; a profile releases categories per group (`primary`, `secondary`, `ammo`, `attachments`, `clothing`, `equipment`, `radio`, `tools`), narrowed with `allow` and `deny`; `"ammo": "derived"` allows the magazines of the allowed weapons. Without a profile a role may take what its faction's arsenal offers.

[Added] Arsenal crates refuse items the role may not take and name them to the player.

[Added] Inventory guard: the server removes newly spawned items the role may not carry, whatever spawned them (for example a loadout editor mod such as Bacon Loadout Editor), and names them to the player. Picking up from the ground, the dead and vehicles stays free unless `arsenal.guardPickups` is on. `arsenal.guard` in `quartermaster.json`: `remove` (default), `log` (only log what would be removed) or `off`. The Game Master and QM's own loadouts are exempt.

[Added] Arsenal crates hide the items the role may not take (with `arsenal.guard` `remove`). Each player's rules are evaluated once after spawning, so crates open faster for restricted roles.

[Added] Medical supplies outside the arsenal catalogs (for example from mods) are recognised as `medical`: consumables with a healing effect and medical kits. The canteen stays `misc`.

[Added] After every spawn the server checks once what the character carries and removes what the role may not have (vanilla or saved arsenal loadouts, gear other mods hand out at spawn). QM's own base kits and locker loadouts are exempt.

[Added] The vanilla "Save loadout" crate action is hidden while the player's faction has QM roles: QM replaces the saved loadout in the deploy menu with its roles, so saving did nothing. Use the locker instead.

[Added] `arsenal.enemyWeapons` and `arsenal.enemyClothing` in `quartermaster.json` (`allow` by default, `block`): block weapons with their ammo, and uniforms, vests and helmets of a hostile faction for every role, from any source, picked up loot included (also with `arsenal.guardPickups` off). An item counts as hostile when the player's own faction catalog does not list it and a hostile faction's does; an `allow` in the role profile that names the prefab wins. Crates hide these items.

[Added] `max` in `whitelist.json` groups limits how many of one prefab a role may carry, for example `"max": { "<frag grenade prefab>": 2 }`. Everything carried counts, a magazine loaded in a weapon included. A take beyond the limit is refused with a message, an item that arrives another way (other mods, pickups with `arsenal.guardPickups`) is removed. Base kits and locker loadouts may hold more; the Game Master has no limit.

[Added] Medical split into IFAK and medic: the profile category `medical_ifak` releases the IFAK items (bandage, tourniquet, morphine; with ACE also epinephrine, chest seal, NCD kit, King LT, oxygen mask, ammonium carbonate), `medical_medic` (same as `medical`) releases all medical items. `whitelist.json` takes the IFAK list from `medicalIfak` (built-in default if missing) and a group `everyone` that every profile gets, for example `{ "categories": ["medical_ifak"] }`.

[Added] `arsenal.medicalKits` in `quartermaster.json` (default `true`): `false` takes the medical kit (medic bag) out of every arsenal for all roles except the Game Master. Bandages, tourniquets and other medical supplies stay.

[Added] Category filter in arsenal crates: Ctrl+F (gamepad: left stick click) steps through All, Rifles, Machine guns, Sniper rifles, Launchers, Pistols, Ammunition, Grenades, Medical, Attachments, Clothing and Equipment. A weapon group also shows the ammunition that fits the weapons it lists, so a group whose weapons are all hidden is skipped. Groups without items in the crate are skipped; the filter resets when the inventory opens. While the player is Game Master and crates would hide items, the crate title and the filter button say "GM: Full QM Access"; becoming Game Master or leaving it shows a popup saying what crates show.

[Added] Item rules from other mods: `sources.itemRules` in `quartermaster.json` selects a registered `QM_ItemRuleProvider` (see docs/API.md); QM keeps enforcing the rules in crates, the take check and the inventory guard. If the named source is missing, `sources.itemRuleFallback` decides: `lockAll` (default, every item refused), `qm` (whitelist.json) or `unfiltered`.

[Added] Loose bipods (for example the RHS Harris bipod) are classified as `bipod` instead of `attachment`, so a profile can release them on their own; the Attachments filter group still shows them.

## [0.3.0] - 2026-12-03 (M3 roles and spawn rules)

[Added] `roles.json` in `$profile:Quartermaster/`, created with the default catalog (squad leader, team leader, rifleman, MG gunner, grenadier, medic, radio operator, engineer, anti-tank, marksman; faction `*` = every playable faction).

[Added] QM roles replace the vanilla loadouts of a faction in the deploy menu, also for players in a group in Conflict. Up to 64 role slots; names use the vanilla role texts, so they show in every game language.

[Added] Base kit on spawn: `baseKits` (a loadout string per faction) per role in `roles.json`, otherwise automatic: top, trousers, shoes, radio, map and compass of the spawned character; everything else is removed.

[Added] Role labels: `vanillaRole` gives the character the vanilla specialist label (medic: `ROLE_MEDIC`, engineer: `ROLE_SAPPER`), also after taking a loadout from the locker.

[Added] Deploy menu icons per role from the faction's character catalog (`iconLabel`).

[Added] Role limits (`roles.limitScope`: `none`, `group`, `faction`; `limit` per role in `roles.json`) and role lock after the first spawn (`roles.lockAfterFirstChoice`, default on, kept across reconnects until the server restarts). Full or locked-out roles disappear from the deploy menu, which now updates while open; the server refuses them as well.

[Added] Locker action "Save as base kit: <role>": admins (`capture.allowed`) save their current gear as the base kit of their role for their faction.

[Added] Spawn rules (`spawn` in `quartermaster.json`): `respawnPoints` and `joinPoints` list the entity names of the vanilla spawn points players may use for respawns and for their first spawn since the server start (`*` at the end matches a prefix, such as `QM_Spawn_North_*`). The deploy menu and the map show only those points, and the server refuses others (`QM_Spawn_Refused`). A faction without any listed point keeps all its points. Without lists nothing changes. The mission header field `m_sQM_RespawnPoints` overrides `respawnPoints`.

[Added] Radio backpack spawns (`spawn.radioBackpack`): `group` (default, only the radio of a member of the player's own group), `faction` (vanilla) or `off`. Deployed radios, player spawn points and radio vehicles keep their vanilla rules.

[Added] Radio retune (`radio.retuneAfterLoadout`, default on): after a base kit or locker loadout and after joining another group, the player's radio is set to the group frequency again (vanilla only tunes at spawn). Works with vanilla groups and with group mods that use them.

[Added] Quick bar: "Capture loadout" and "Save as base kit" also store the items in quick slots 5-10 (`quickSlots` in `loadouts.json` and `roles.json`); after taking the loadout or spawning with the base kit they are back in the same slots. The vanilla loadout string does not keep the quick bar.

[Added] Public API for other mods (`QM_Api`, docs/API.md): role and kit sources can come from another mod (`sources.roles`, `sources.kits` in `quartermaster.json`, default `qm`); queries for a player's role and lock; events for role spawned, role locked, base kit applied and loadout applied. A configured source that is not registered is logged (`QM_Source_Missing`) and QM uses its own.

## [0.2.0] - 2026-12-02 (M2 locker MVP)

[Added] `quartermaster.json` and `loadouts.json` in `$profile:Quartermaster/`, created with defaults on first start, written indented.

[Added] Locker with up to 12 slots: "Take loadout: <name>" offers the loadouts of the player's faction; "Capture loadout" saves the current gear to `loadouts.json` (who may capture: `capture.allowed`).

[Added] Cooldown per player (`locker.defaultCooldownSec`, or `cooldownSec` per loadout).

[Added] Cost modes Auto and Free: in Conflict, Auto charges the vanilla supply cost from the stock of the base the locker stands in (the base must belong to the player's faction); outside a base the loadout is refused.

[Added] Player notifications as hints, texts in English and German.

[Added] `-qmSelfTest` startup parameter: server-side self-test without players.

[Fixed] Taking a loadout of another role (grenadier on a light anti-tank soldier) stopped halfway and left the character half dressed. QM now removes unlisted items before adding new ones, names the failing slot in the log, and restores the previous gear if a step fails.

[Removed] M1 test rule that refused machine guns in arsenals.

## [0.1.0] - 2026-12-02 (M1 prototype)

[Added] Loadout applier: captures and applies vanilla loadout strings on the server over the current gear, with faction check, character prefab check, role label reset and a target/actual comparison.

[Added] Test locker prefab with "Capture loadout" and "Take loadout" (1 second hold).

[Added] Server-side take check in the arsenal (`RpcAsk_ArsenalRequestItem_`), M1 test rule: no machine guns.

[Added] Test scenario "QM test (Arland)" for a local dedicated server.

[Verified] Gate 1 passed on a local dedicated server with a real client: a loadout captured on one character prefab applies to another with all items; the take check refuses on the server.

[Added] Repository scaffold: README, license notice, disclaimer, changelog, Git settings, CLAUDE.md, translation table.

[Added] Design 1.1 in docs/DESIGN.md (1.0 frozen 1 December 2026; 1.1 adds console-first usability, the API review against the vanilla scripts and the release scope 9.0.0 = M1 to M5).
