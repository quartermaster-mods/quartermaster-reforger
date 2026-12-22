# Quartermaster (QM) – Design 1.2

Dec 3, 2026 · @Ben

This is version 1.2 of the Quartermaster design and the single source for implementation. Version 1.0 was frozen on 1 December 2026; 1.1 added console-first usability the same day. 1.2 (3 December 2026) rebuilds the document around what M1 to M3 actually built, adds the integration model (we play nice with others), and takes over the ideas from MCF and GTG Groups and Radios that fit QM's doctrine. An update on 4 December 2026 records the M4 item rules, inventory guard, crate hiding and category filter as built and tested, and adds two backlog ideas: a loader menu and a Bacon compat add-on. An update on 8 December 2026 moves the M6 work finished by then into 1.9.0. Every API statement was checked against the vanilla scripts; file and line are cited where it matters. The decision history stays in the German working document.

## Summary

Quartermaster (QM) lets players pick a role in the vanilla deploy menu, spawn with a base kit, and take their real gear either from arsenal crates that only show what the role allows or as a ready-made loadout from a locker via the action menu. It works for any group, faction and game mode, depends on no other mod, applies everything on the server, and gives other mods a stable way to plug in.

| Add-on | Scope | Depends on |
| --- | --- | --- |
| QM Core | Roles, base kit, spawn rules, arsenal whitelist, inventory guard, loadout locker, cost modes, optional predefined groups, public API and provider interfaces | Arma Reforger |
| QM Muster | Slot list (ORBAT) from an HTTPS URL: squads, roles and spawn points by Game Identity ID, reserve role, player history; plugs into QM Core as a provider | QM Core |
| QM MCF-Compat | Bridge that makes MCF the source of truth for roles, kits and item rules while QM enforces them in the world; parked until MCF offers a query API (M8) | QM Core, MCF |

- **Lean and console-first:** vanilla menus wherever possible (deploy menu, action menu, group menu, arsenal); every player action takes at most two steps with a controller. No own character system, no web service, a small and mostly script-only download.
- **We play nice with others:** QM Core references no other mod. Other mods plug in through providers and the public API; each subsystem has exactly one source of truth, chosen by the admin. QM never takes over a subsystem another mod owns unless the admin says so.
- **Agnostic:** any group, faction and game mode; items from all loaded mods are discovered automatically and released by the admin.
- **Server-authoritative:** loadouts, checks and costs run on the server; clients only display and hide.
- **Small footprint:** no statically initialized tables, so large modsets keep their script init budget; modded classes stay small and call `super`.
- **English first:** code, docs and default strings in English; German is the first reviewed translation.

The first release 1.9.0 covers M1 to M5 and the M6 work finished by 8 December 2026: QM Core with locker, roles, spawn rules, arsenal whitelist, inventory guard, all cost modes (Auto, Free, Conflict, Supplies, Fixed), settings per locker for faction and roles, roles given by the Game Master, GM-only roles and role icons in the player list. The locker menu, the settings page, text search and a category bar in arsenal crates and QM\_CSICompat follow in the rest of M6, QM Muster and predefined groups in M7. QM MCF-Compat (M8) is parked: on 3 December 2026 the MCF author declined an integration for now, and the provider interfaces keep the door open.

**Status on 8 December 2026:** M1 to M5 are done (tags v0.1.0 to v0.4.0; Gate 1 passed on 2 December). The M6 work finished so far (all cost modes, settings per locker, roles from the Game Master, GM-only roles, role icons in the player list) is merged into 1.9.0. The test builds 0.9.0 to 0.9.2 went up as unlisted Workshop versions on 8 December and were tested on a dedicated server with PC and PS5 players. Still open for 1.9.0: the test in a larger round, the public Workshop page and the tag.

## Requirements

| Requirement | Priority | Note |
| --- | --- | --- |
| Group-, faction- and game-mode-agnostic | Must | No dependencies on other mods |
| Loadouts defined centrally (name, faction, gear) | Must | Editable without republishing the mod |
| Locker placeable in the World Editor, chosen via the action menu | Must | Crate, rack or similar |
| Instant gear swap | Must | Loadout applied over the current gear; old gear is fully replaced, nothing is dropped |
| Server-authoritative | Must | Dedicated server, join in progress, no client exploits |
| Role catalog with default roles, extendable by the admin | Must | roles.json; new roles without a mod update |
| Role selection in the deploy menu, spawn with base kit | Must | Default: automatic base kit built from the spawned character |
| Role limits and role lock | Must | Limits per group or faction; lock after the first spawn until the restart, also across reconnects |
| Spawn rules | Must | Allowed spawn points for first spawn and respawn, named by entity name; optional radio backpack spawn |
| Roles enabled per mission | Must | roles.json, mission header, GM game settings |
| Arsenal whitelist per role | Must | Only allowed items visible and takeable: weapons, ammo, radios, tools, clothing, equipment |
| Mod items detected automatically | Must | Items of the own faction from all loaded mods |
| Disallowed items hidden | Must | “Locked” display as a fallback switch |
| Category release with optional single-item list | Must | An MG role sees all MGs or only the listed ones |
| Removed items are named | Must | Whenever the server removes an item, the player is told which one (M4) |
| Cost mode configurable | Must | Default “Auto” |
| GM rights set in quartermaster.json | Must | The admin decides what a GM may do |
| Provider interfaces and public API | Must | Other mods plug in as source of truth per subsystem, or read QM's state and events; documented and versioned |
| One source of truth per subsystem | Must | The admin picks QM or a provider per subsystem, never two at once |
| License APL-SA | Must |  |
| Console-first usability | Must | Every player action works with a controller in at most two steps; vanilla menus wherever possible |
| Console-compatible | Must | Small, mostly script-only download; console storage and performance limits differ from PC |
| Ammo matching the allowed weapons | Should | Derived from the weapons, not maintained by hand |
| Item quantity limits | Should | M4: for example at most two AT rockets per player (`max` in whitelist.json) |
| Default item rules per faction | Should | M4: one profile for every role of a faction that has no profile of its own |
| Quick bar kept in loadouts | Should | M3: capture and apply keep the quick bar slots (shovel, bandage, binoculars) |
| Radio stays on the group frequency | Should | Vanilla tunes the radio on spawn; QM tunes it again after it applies a kit or loadout and after a group change |
| Whitelist on pickup and looting | Should | M4, off by default (`arsenal.guardPickups`) |
| Block items of other factions (weapons and their ammo; clothing) | Should | M4, built and tested, both "allow" by default (`arsenal.enemyWeapons`, `arsenal.enemyClothing`) |
| ORBAT add-on (QM Muster) | Should | Slot list from a URL, Identity mapping, spawn at a defined point |
| Player history | Should | Identity ID, account name, display name; updated, never deleted |
| Locker placeable by the Game Master | Should | Placing from 1.9.0; choosing which loadouts it offers in M6 |
| Locker preview | Should | Built in M6: optional menu, off by default, with a 3D figure and the item list |
| Head and skin colour of the character (face choice) | Should (1.9.1) | Own item after the locker menu (Ben, 9 December 2026): the player picks a head of the faction (the skin colour comes with the head, so one choice covers both), as a dropdown under the 3D figure in the locker menu that updates the figure at once (Ben). Vanilla sets the face through the character's identity, and arsenal loadouts do not store it. Needed: a choice in the menu, storage per player, and setting it on the server when the loadout is taken, so every player sees it. Built for 1.9.1 (tested by Ben, 10 December 2026). Instead of a dropdown, a row "< Face x/y >" under the figure (MenuLeft/MenuRight, arrow keys, d-pad or a click on the arrows), so it works in two steps on a controller. The faces are the faction's visual identities (Faction.GetFactionIdentity, FactionIdentity.GetVisualIdentities, generated/Identity/FactionIdentity.c:16-18), heads de-duplicated. The server applies a choice with a fresh visual identity (CreateVisualIdentity(index), Identity.SetVisualIdentity, CharacterIdentityComponent.SetIdentity + CommitChanges), which replicates to every player; changing the shared one only changed it on the client. Stored per player and faction in $profile:Quartermaster/faces.json (Identity ID, or "name:" and the player name on servers without the online backend), applied again after every spawn (OnPlayerSpawnFinalize\_S), saved 3 s after the last change. The menu figure shows the chosen face. locker.faceChoice (default on, settings page): off hides the row, the server refuses choices and skips the face after a spawn; faces.json stays. The figure turns (locker menu and role manager) with the right stick (MenuScrollHorizontal) or a mouse drag: a handler on the workspace checks the figure's screen rectangle and turns the preview attributes (RotateItemCamera, as SCR\_InventoryCharacterWidgetHelper.c does); a handler on the preview widget itself got no events. Code: Locker/QM\_FaceService.c, Core/QM\_FigureTurn.c. |
| Quartermaster arsenal, QM icon and content browser filter | Should (1.9.1) | Built for 1.9.1 (Ben, 10 December 2026: one box for the locker and the vanilla arsenal, so no extra arsenals have to be placed; tested by Ben the same day). Prefabs/QM\_Arsenal.et inherits the vanilla ArsenalBox\_Base ({54986385A6AF77B2}) and adds QM\_LockerComponent and the QM actions, so it offers the vanilla arsenal (and menus such as Bacon) and the locker; QM\_Locker.et stays the box with the locker only. The model is the wooden weapon crate (EquipmentBoxWooden\_Weapon\_01.xob), its decal slot EquipmentBoxWooden\_Weapon\_01\_Decal gets the QM decal, whose WEAPONS part reads QUARTERMASTER / ARSENAL (tools/arsenal\_decal.py; the visible window, about x 112-365 and y 786-876 of the atlas, measured with a grid texture in Workbench). Only the lid shows writing; no vanilla wooden crate is written on the front. Faction: the locker faction and the arsenal's SCR\_FactionAffiliationComponent are one setting (the locker sets the affiliation; a faction set in the vanilla arsenal attributes sets the locker, GetOnFactionChanged). Without a faction the arsenal serves each player their own faction like the locker: SCR\_ArsenalComponent.GetAssignedFaction (SCR\_ArsenalComponent.c:322) returns the local player's faction on a client and, on the server, the faction of the player whose take or refund request runs (set around RpcAsk\_ArsenalRequestItem\_ and RpcAsk\_ArsenalRefundItem\_); before, the vanilla fallback showed only faction-free items. New boxes show every role ticked in "Offered roles"; all ticked is stored as no roles (every role, also ones added later). The Game Master places both from the content browser (SCR\_PlacingEditorComponentClass appends E\_QM\_Locker and E\_QM\_Arsenal). QM icon (UI/Textures/QM/QM\_Icon.edds, white on transparent like the vanilla editor icons, with margin for the map hexagon): toolbar button, both settings pages, the boxes in the content browser and on the map, and an own attribute category "Quartermaster" (Configs/Editor/AttributeCategories/QM\_Entity.conf) for the QM fields of lockers, arsenals, weapon racks and players. Content browser trait "Quartermaster": EEditableEntityLabel.QM\_TRAIT\_QUARTERMASTER (74210) is added in script to the label list of SCR\_EditableEntityCore before it builds its maps (Restart, SCR\_EditableEntityCore.c:1255), first in the TRAIT group so the cards show the QM icon; the vanilla config is not overridden. The modded core and label classes repeat their BaseContainerProps attributes, else the core config no longer finds the classes. Code: Modded/QM\_EditableEntityCore.c, Locker/QM\_LockerComponent.c, Modded/QM\_ArsenalStorageUI.c. To do for 1.9.3 (Ben, 10 December 2026): since 1.9.2 the trait filter in the content browser reads "QM main config", because the trait (QM\_EditableEntityCore.c:38) and the locker's attribute category (QM\_Entity.conf) share the string key #QM\_Settings\_Category with the settings page, which 1.9.2 renamed; both get their own key that reads "Quartermaster". |
| Faction filter, cooldown and log | Should | Against spam and gear duplication |
| No statically initialized tables | Should | Script init budget |
| Localization by client language | Should | All 13 game languages; English source, German reviewed, the others drafts until a native speaker reviews them |
| Predefined groups with radio frequencies | Could | Moved to QM Muster layer 1 (Ben, 12 December 2026, see the QM Muster row); earlier: M6, planned for the next feature release with the vehicle limits (Ben, 10 December 2026; first planned for M7): groups.json with names, sizes, frequencies and access lists per group (Identity UUIDs); only when the admin sets `sources.groups` to `qm`, so vanilla and group mods such as GTG Groups and Radios stay in charge by default. For later, no release yet (Ben, 10 December 2026): role access by Identity UUID list, the same idea for roles: a role in roles.json may list allowedIdentities; only those players see and take it in the deploy menu, at the locker and through the Game Master, and the server refuses everyone else; empty or missing: open to the faction as today. Related to QM Muster's slot lists (M7), which assign roles to IDs from an online list |
| Roles only the GM assigns | Could | M6: `gmOnly` in roles.json, for example commander or pilot |
| Capture rights configurable (admin, GM) | Could | First stage: admin via quartermaster.json |
| Whitelist editor in the GM | Could | After the first release |
| QM settings page in the Game Master | Should | M6 (Ben, 5 December 2026): a QM category in the Game Master's attribute dialog shows the settings of quartermaster.json and the simple switches of the other files to admins; changes apply live on the server. The vanilla "Save and close" writes them to $profile:Quartermaster/quartermaster.json at once, keeping the previous file as quartermaster.json.bak (Ben, 10 December 2026: a separate "Save to server" button next to the vanilla "Save and close" was overlooked, and the next reload dropped the live values). The button leaves the Quartermaster toolbar dialog. Also on the page since 10 December 2026: spawn.radioBackpack and gm.rights. Stay in the file: locker.slots, spawn.respawnPoints and spawn.joinPoints (later as a Game Master action on a spawn point), sources.\* (a restart choice of the server admin). QM appends its attribute list at runtime, as with the GM locker (SCR\_AttributesManagerEditorComponentClass.m\_AttributeLists, SCR\_AttributesManagerEditorComponent.c:5), without overriding vanilla configs. Vanilla widgets only (checkbox, slider, dropdown, spinbox), so lists such as roles, loadouts and whitelist profiles stay in the files; settings that only take effect after a restart are marked as such. |
| Reload the QM files at runtime | Should | Planned for 1.9.1, before the setup assistant (Ben, 9 December 2026): a Game Master action "Reload QM files" (and the same call for the setup assistant and the settings page) reads the files again without a restart. quartermaster.json: values read again, offers pushed again. whitelist.json: rules rebuilt and sent to the clients as now. loadouts.json: read again, offers pushed to every player as after a capture. roles.json: roles published again (PublishRoles); a player whose role is gone keeps the gear and loses the role, factions already in the table keep their place. extraItems: new items are added, removed ones stay until the next restart (marked as such). A file that does not parse or fails the checks is not loaded: the old state stays and the log names the error. Every reload is logged with player and file (QM\_Config\_Reloaded). How the Game Master reaches it (Ben, 9 December 2026, after a look at DCO\_AI): the QM settings are vanilla editor attributes in a global category "Quartermaster" of the vanilla game settings dialog (QM\_SettingsEditorAttributes, built 9 December); a toolbar button "Quartermaster" (SCR\_EditorToolbarAction, appended at runtime like the attributes) opens a small vanilla configurable dialog with "Setup assistant", "Reload QM files" and "Save to server". DCO\_AI uses the same attribute plumbing but swaps the attribute manager's menu preset for an own 8000-line dialog and overrides Edit.conf, EditToolbar.conf and chimeraMenus.conf; QM overrides no vanilla config and builds no own menu preset. Taken from DCO for later: named config presets on the server (for example "3FT/GRS" and "Flecktarn", fits the camouflage groups of the assistant) and saving the settings with the Game Master session (ScriptedStateSerializer). Also planned for 1.9.1 (Ben, 9 December 2026): a base kit defined by an item list. A role (or a baseKits entry per faction) gets "baseKitItems": a list of prefabs, optionally with a count, that QM adds on spawn after the automatic base kit (spawn prefab's clothing kept, the rest removed). Example from the group's server: the unit plays only with the GRS MPU5 radio, so every role spawns with the MPU5, map and compass on top of its 3FT clothing. Items go into the first storage that takes them (vest, then trousers, then backpack); what does not fit is logged (QM\_BaseKit\_NoRoom), never dropped on the ground. A radio from the list is tuned to the group frequency like any base kit radio. The list is checked against the role's whitelist on load and refused items are logged. No capture needed, so admins can write it by hand and the setup assistant can generate it. Found on the event server: with the BW 3FT soldiers the automatic base kit left only clothing and radio. Traced 9 December 2026: not QM. BWAR\_Character\_Rifleman\_3FT.et puts compass, map, bandages and the rest of the trouser items into TargetStorage "Pants/BWAR\_Pants\_Fleck.et" while the soldier wears BWAR\_Pants\_3FT.et, so the game spawns none of them (the QM log lists no map or compass to keep). baseKitItems covers it. Built 9 December 2026: "baseKitItems": \[{"prefab", "count" (1-50, default 1), "faction" (default "\*")}\] on a role and at the top level of roles.json (for every role), added after the base kit, saved or automatic; the storage is the one the inventory picks (TrySpawnPrefabToStorage), QM\_BaseKit\_NoRoom when it refuses. Not built yet: the whitelist check on load. Setup page radio (Ben, 9 December 2026): "Radio for every role" is a vanilla dropdown (AttributePrefab\_Dropdown.layout) with Keep current, Soldier's own radio and every hand radio of the arsenal catalogs (QM\_ItemDatabase category radio, catalogued only, with SCR\_RadioComponent and without BaseLoadoutClothComponent, so radio backpacks and the FIA radio tent stay out; sorted by path so server and clients build the same list). Apply writes the top-level baseKitItems radio. A base kit item radio replaces the radio the soldier spawned with in the automatic base kit; a saved base kit with its own radio keeps it and the list adds none; the radio is retuned to the group frequency. Role on the map, built 9 December 2026: deploy.roleOnMap (quartermaster.json and the settings page); on SCR\_FactionManager.GetOnPlayerFactionChanged\_S the server assigns the faction's first role the player may take (limit, role lock, gmOnly as in the deploy menu), next frame; the first menu then shows the player list in place of the role list. No free role: the list shows as before. On by default since 1.9.1 (Ben, 10 December 2026): one choice instead of two keeps players from picking twice; the settings page tooltip says so. Arsenal browser in the Game Master (1.9.1, Ben, 9 December 2026: the heart of QM, so it belongs in 1.9.1; controller use stays the goal, the rule may bend here if a list of this size needs it). Goal: every item of the modset, sorted by mod and category, released or blocked per faction and role (per player from the next feature release), written into whitelist.json without JSON work. Where the items come from, checked on the 3FT dev server with GRS, BW and SHS loaded (9 December 2026): the arsenal catalogs of every faction (mission factions and those of the editor faction manager), the general catalogs and extraItems, which QM\_ItemDatabase already reads; 1786 items there. Mods hook their items into these catalogs: GRS-DevFramework adds GRS\_Radios.conf, MPU5 included, to the US item catalog (InventoryItems\_EntityCatalog\_US.conf:51), so the MPU5 is found without extraItems. The mod of an item comes from the prefab itself, BaseContainer.GetSourceAddons (SCR\_AddonTools.c:25-56, last addon wins): exact, not guessed from names; 14 mods for the 1786 items in 5 ms. Ways tried to list every prefab of a mod, none works outside Workbench: FileIO.FindFiles lists nothing inside paks (tested $ArmaReforger: and $GRSEssentials: with and without slash and extension; FileExists on a pak file works), the resourceDatabase.rdb next to a pak is not visible to scripts, ResourceDatabase.SearchResources exists only in Workbench scripts. So an item no catalog lists stays unknown. "Add item" by prefab path or GUID needs a catalog entry made at runtime (extraItems can only share existing entries) and moves to the next feature release. How it looks: the Quartermaster toolbar dialog gets "Arsenal", which opens a dialog built in script on the vanilla configurable dialog like the locker menu. Header: faction (playable factions, LB/RB) and target (Everyone or one whitelist profile, Y). Body: a list of 12 rows per page, three levels: mods, then that mod's categories, then items; each row shows its state (on, off, or 7/12 for a mod or category). D-pad up/down selects, A opens a level or switches an item, X switches the whole mod or category, B goes back a level, left/right pages; mouse and keyboard as in the locker menu. What a switch writes: On for target T in faction F allows the prefab for T (Everyone: the whitelist list everyone; a profile: a group "browser" in that profile) and, if F's catalog does not list it, adds it to F's extraItems so the crate shows it. Off removes it from those lists, and if F's catalog lists it, writes deny for T. A mod or category switch writes the single prefabs, so only that mod's items change. Built 10 December 2026, changed from this plan: the browser does not rewrite whitelist.json (comments and layout of a hand-written file would be lost) but writes its own file arsenal.json (everyone allow/deny, profiles \[{id, allow, deny}\], extraItems \[{faction, items}\]), which QM lays over the whitelist's profiles when the rules load (QM\_ArsenalBrowser.FoldInto): on for everyone only puts the item into the faction's crate and leaves the choice to the profiles' categories, so a role limit still wins (Ben, 10 December 2026); on for a profile adds the prefab to an allow group of that profile and removes it from its deny, so it overrides the profile's categories; off adds it to deny; a profile's own rule wins over the everyone rule; an item switched on that a stronger rule still blocks (deny of a parent prefab, medicalKits off, not in the faction's crate) shows as blocked \[!\], the dialog asks the server why (ACTION\_WHY) and names the rule, with the parent prefab's file for a deny; X then switches the group off; levels mod → faction → category → item (Ben, 10 December 2026), the faction list shows the mod's on/total per faction (summary per mod), X and default work from the faction level down; the preview box takes the item's inventory slot shape (SCR\_ItemAttributeCollection.m\_Size), since the render attributes are made for it; off for everyone also holds for players without a profile (QM\_RuleContext.m\_NoProfileDeny, sent with the client rules). Profile rules follow the whitelist and are not per faction; the faction decides the crate (extraItems) and the view. Every switch applies at once instead of being staged: the server checks MayUseSettings, rebuilds the server's rules and sends new extra items at once, saves arsenal.json (the first save of a mission keeps arsenal.json.bak) and sends every player's rules once no switch came for 1 s (a row of quick presses gave server frames of 50 to 72 ms when each saved and pushed, 10 December 2026), and answers with the new states, so the dialog always shows the server's truth. R3/V (MenuDelete) sets the selection back to the whitelist's default. Built 10 December 2026 after Ben's tests: R3/V held (vanilla MenuUnsubscribeAll, InputFilterHoldOnce 750 ms, chimeraInputCommon.conf:4336; MenuDelete is a click filter, :4286, so a long press does not also reset one item) sets everything on the screen back: on the category list the whole mod in that faction, on the item list the items shown. X/Menu (MenuFilter) opens a search, the vanilla search box as in the crate: inside a category it filters that category, on the category list it lists the matching items of the whole mod; it matches the name in the game language and the file name; X (all on/off) then switches every item found; list keys are ignored while typing. Catalogue entries whose prefab does not load (a mod's catalog points to a file it does not ship; 32 in the test modset) are left out, logged once as QM\_Browser\_Broken. Items removed from extraItems stay in the crates until the next restart, as with any reload. State: the client builds the list from its own catalogs (same mods, sorted by prefab path as on the server); the server answers with one character per item (allowed, denied, not in the crate) for the chosen faction and target, computed by the rule engine, so groups by category and allow by parent prefab show correctly. Fixed in 1.9.4 (Ben, group server, 10 December 2026): with about 480 or more items switched off, players saw no items at all (Bacon Loadout Editor: "This Arsenal doesn't seem to have items!"), because Substring on the owner returns at most 8191 characters and string.Format cuts at about 8000, so the profile lost its groups. The rules are now built by concatenation, split with Split and sent in parts of 2000 characters by owner RPC (QM\_RpcDo\_ItemRulesPart); QM\_Rules\_Survey logs the allowed count and the reasons at server start and on the owner. For the next feature release (Ben, 10 December 2026): a toggle for the sorting, mod → faction or faction → mod; the search already on the first level, across all mods (when looking for one helmet, the mods spread the items so far apart that it is no fun); and, when every known child of a parent prefab is off, the server sends only the parent (the rule engine already matches parents), while arsenal.json keeps one entry per item. R (all on / off) stays a toggle between on and off, because groups need many items switched off. |
| Arsenal rights: cascade and review page | Must | Planned for the next feature release (Ben, 10 December 2026), replaces the layered rules of the arsenal browser above. Found on the group server the same evening: items switched on for everyone stayed hidden for riflemen because of profile categories (radio), parent prefabs switched off (85 GRS bases hid 91 items), arsenal.enemyClothing block and loadouts captured under the wrong role; nobody could tell which rule hid an item. Rule 1, one cascade: Everyone → faction → role. A switch on a level holds for every level below it. A switch on Everyone or a faction overwrites the overrides of the levels below, for the switched items only (a mod, category or item; the rest of a role's settings stays); the admin sets an override again afterwards if needed. Setting "Preserve role overrides" (QM settings, Arsenal, default off): when on, a switch above changes only items that no level below has set. Rule 2, everything visible: role categories ("rifleman: no radio") are no hidden layer any more but show as switched states of that role in the browser, so rule 1 clears them like any override. A deny holds for the item itself, not for its children. Fixed blocks (arsenal.enemyClothing, enemyWeapons, medicalKits) show in the browser with their reason; on for Everyone or a faction lifts them for that item. Rule 3, a reason for every hidden item: the browser and the crate name the rule that hides an item (the existing ACTION\_WHY, extended to every level). Review page instead of applying at once: switches are staged; "Review changes" lists per level (Everyone, each faction, each role) what changes, item counts per mod and category and the overrides that rule 1 clears ("resets overrides in 3 roles: medic, mg, at"); only "Confirm" saves arsenal.json (with .bak), rebuilds the rules and sends them once. This replaces the 1 s quiet time of the current browser, which exists against change spam (server frames of 50 to 72 ms with one push per switch). "Discard" drops the staged switches. Loadouts: on capture the player picks the role the loadout is for (default: own role), instead of QM silently taking the current role; Ben's captures as SL on 10 December gave every loadout the role sl, so San Bravo made the taker a squad leader without medic items. |
| Settings clean-up, dependent settings, BON and playable factions | Should | Next feature release (Ben, 11 December 2026, after the Fsch server: roles off broke BON Action Animations and the admin set up the wrong Bundeswehr). (1) Bug: with roles off (no profile) QM\_RuleEngine.Evaluate allows only catalogued items, so uncatalogued helper items such as BON's AnimationPlayerItem\_\* are refused and the guard removes them; whitelist.json everyone allow/deny must apply without a profile too. Workaround until then: unclassified allow. (2) Mod compatibility toggles shown only when the mod is loaded (detected by loading its parent prefab, as the setup assistant plans): first "BON Action Animations items" (default allow), releasing every child of AnimationPlayerItem\_Base.et whatever the rules say. (3) Settings clean-up: group the page into chains with a parent switch; children are greyed out as vanilla does (SCR\_RespawnEnabledEditorAttribute.c:21-44: UpdateInterlinkedVariables calls SCR\_AttributesManagerEditorComponent.SetAttributeEnabled :735 and SetAttributeAsSubAttribute :800). Both find attributes by typename, while QM's settings share QM\_SettingToggleEditorAttribute and QM\_SettingChoiceEditorAttribute with a key, so QM needs its own per-key lookup // TODO(verify-api). First chains: QM roles off greys role limits, role lock, role on map, take assigns role and the setup page's role questions; cost mode free greys cost values; locker menu off greys its options. Review every setting for one that nobody needs. (4) Item selection shows which factions players can join (SCR\_Faction.IsPlayable), playable first, others marked: on the Fsch scenario (Conflict, US\_Campaign renamed "Bundeswehr" with BWAR catalogs) the admin edited "Bundeswehr (BWAR)" while players were "Bundeswehr (US)", so the items switched on never reached them. |
| Loadouts and rules for several factions | Should | Next feature release (Ben, 11 December 2026, after the Fsch Anizay scenario: the unit plays as BWAR on one scenario and as US renamed "Bundeswehr" on another, and all 15 loadouts were keyed to BWAR, so US players were offered none). (1) "faction" in loadouts.json, roles.json and extraItems accepts a string (as today), a list such as \["BWAR", "US"\] or "\*" for every faction; old files keep working. (2) A new capture still writes the capturer's own faction, not "\*": a loadout is tied to its soldier prefab (camo, uniform slots), so "all" by default would only move the failure from the offer to the take. (3) The loadout string carries the vanilla faction key, checked as vanilla does in QM\_LoadoutApplier (:107-125, after SCR\_PlayerArsenalLoadout.OnLoadoutSpawned); with a list QM checks membership and writes the taker's key into the string before applying. Engine behaviour: plan mode first. (4) Loadout management in the locker menu gets a "Factions" field (multi-select with "All factions", like "Locker faction"). (5) GM tool "Move loadouts from faction A to B" for a unit that changes scenario, the change done by hand on 11 December. |
| Repair loadout (admin and GM) | Should | Next feature release (Ben, 11 December 2026, after "San Bravo" failed on the Fsch server with QM\_Apply\_ItemNoRoom: the loadout was captured on BWAR\_Character\_Rifleman.et with GRS\_Tactical\_Shades\_Black in character slot 33, and the player's soldier there differed). In the locker menu's management view, for whoever has capture.allowed: the server checks the loadout against the loaded mods, the rules and the taker's soldier and lists each problem with its actions. Item missing (mod not loaded): remove. Item refused by the rules: remove, allow it for the loadout's roles, allow it for everyone (writes arsenal.json; needs gm.rights settings). Item does not fit its saved slot: move it into any free inventory storage, or remove. Soldier prefab differs from the taker's: re-base the loadout on the taker's soldier. "Repair all" takes only the safe choices (remove missing, move or remove misplaced); allowing items is a single click per item, because it changes the rules for everyone. QM keeps a .bak of loadouts.json and arsenal.json, as the settings page does. The failure notice gets a "Repair" button for whoever may repair. Moving an item to another slot needs the target soldier's storages read on the server: plan mode first // TODO(verify-api). |
| Base kit with roles off | Should | Next feature release (Ben, 10 December 2026): a setting next to roles.enabled decides whether players still get a QM base kit when QM roles are off. Off (today's behaviour): the scenario's vanilla gear. On: the faction's base kit (automatic base kit and baseKitItems for all roles, e.g. map, compass, radio) on the vanilla role's soldier. Check first how the spawn path applies the base kit without a QM role slot (QM\_BaseKit, SCR\_PlayerLoadoutComponent). |
| Medical settings group (IFAK) | Should | Next feature release (Ben, 12 December 2026). A settings group on the QM settings page, built like the base kit group ("Base kit without roles", Map, Compass, Radio): QM loads every medical item of the modset (vanilla and mods) and shows each as a clickable row. Per item the Game Master sets whether it is in the IFAK, the medical part of every base kit, and how many; or that it is forbidden: then crates, the locker and the inventory guard refuse it for everyone, through the same rules as the arsenal item selection. Saved with the vanilla "Save and close" like the other settings. Check first: where the game files medical items (the arsenal's "Medical" category; whether mods use it), how many there are in a big modset (a page row each, or a list), whether "IFAK" means a container item (mods such as GRS ship IFAK pouches) or only the medical items of the base kit, and how this stays inside the size budget of about 250 functions/types. |
| Extra items the target faction lists without arsenal data | Should | After the next feature release (Ben, 12 December 2026). Vanilla lists some items twice: the GP-25 has arsenal data in the USSR inventory catalog (InventoryItems\_EntityCatalog\_USSR.conf:676-683) but only SCR\_NonArsenalItemCostCatalogData in the US one (\_US.conf:1872). Since 12 December QM takes the entry with arsenal data (QM\_ExtraItems.FindArsenalEntry), but QM\_AddSharedEntry refuses a prefab the target catalog lists already, and the vanilla take check reads the target faction's entry by prefab index (SCR\_ResourcePlayerControllerInventoryComponent.c:473, refuses without SCR\_ArsenalItem at :515-517). Fix: add the arsenal entry to the target list and point the prefab index at it; on removal restore the old index (remove by entry, not by prefab). Side effects: supply cost and attachment cost from the arsenal entry (GP-25: 35 instead of 30, SCR\_ArsenalItem.c:265-381), refund as another faction's item (already so for all extra items). Self-test: the GP-25 into the US crate and out again, index restored. Found on the group server: 32 such items (GP-25, GRS plates, Kagwerks, EUD). |
| Next feature releases: two instead of one | Must | Ben, 12 December 2026: the planned work ships in two feature releases. First, arsenal and loadouts: self-test into an unpublished dev add-on and small classes merged first (size budget of about 250 functions/types), then the arsenal rights cascade and review page, the item selection views (faction or mod, sub-categories, origin faction per item, faction filter), the settings clean-up with BON and playable factions, loadouts and rules for several factions, repair loadout and the medical settings group (IFAK). Second, QM Muster 1.0 and vehicles: groups and radio from groups.json in QM Muster (see the QM Muster row), vehicles per faction and role with limits, extra items per player and the CSI role display; the size budget is discussed again before it starts (possibly an own add-on for vehicles). Estimate at the pace of 1.9.0 to 1.9.7: about 40 hours of building for the first and about 35 for the second, each two to three days with Ben's tests. |
| QM Muster: groups and radio first, ORBAT on top | Must | Ben, 12 December 2026, replaces groups.json in QM Core. QM Muster has two layers. Layer 1, always: groups and radio from groups.json in the server profile (format as in the Files section: names, sizes, frequencies per channel, allowedIdentities, replaceVanillaGroups, allowPlayerGroups), created at game start through the vanilla API (SCR\_GroupsManagerComponent.CreateNewPlayableGroup :1252, SetRadioFrequency :715, predefined groups :193-250, CanPlayerJoinGroup SCR\_PlayerControllerGroupComponent.c:136); without an ORBAT players pick their group in the vanilla group menu, so Muster alone replaces GTG Groups and Radios (fields map one to one). Layer 2, only when a slot list URL is set: the ORBAT puts each player into the squad and role of his Identity ID, with reserve role and player history; a squad of the slot list replaces the groups.json group of the same name, groups only in groups.json (command nets) stay. QM Core holds no group code: it asks QM\_GroupProvider only; sources.groups decides between vanilla (default, GTG keeps priority) and qm, and QM\_CompatGuard warns when Muster and GTG are both loaded. Muster is its own add-on (QM\_Muster exists, scripts only), so its size counts only on servers that load it. Plan: layer 1 in the second feature release (about 10 hours), layer 2 in its own step after it (about 12 hours). |
| Release A: built overnight, 12 December 2026 | Must | Built by Claude while Ben ran the maxFPS test (Ben: work as far as possible, test on the dev server, test together the next day). Local commits, not pushed. (1) Self-test compiles only with -scrDefine QM\_SELFTEST (startup parameter, BI wiki Startup Parameters; #ifdef), so release servers pay nothing: 235 instead of 250 functions/types, 882 K instead of 986 K static memory. (2) Without a profile, uncatalogued items pass while roles are off unless whitelist.json names unclassified; whitelist everyone allow/deny apply without a profile (QM\_RuleContext.m\_bNoProfileUnclassifiedAllow). (3) arsenal.compatBonItems (default on): children of BON's AnimationPlayerItem\_Base.et (E3F3760211D64DD7) pass every rule; the setting shows only while that prefab loads. (4) Item selection: origin factions after each item, items sorted by origin (selected faction first), factions that are not playable marked. (5) Loadout faction takes a comma list or \*; the apply check uses the taker's faction (QM\_Loadout.IsForFaction, FactionFor); the management list shows the factions. (6) Dependent settings greyed by key: QM\_SettingsEditorAttributes.EnableKeys walks GetEditedAttributes and calls SCR\_BaseEditorAttribute.Enable (:172); roles off greys five role settings, guard off greys the pickup check. (7) Cascade rule 1: a switch for everyone folds into every profile (on releases over categories) and resets the profiles' own rules for the switched items unless arsenal.preserveRoleOverrides; log QM\_Browser\_OverridesCleared. (8) Repair loadouts (toolbar dialog): removes items of unloaded mods with their content, loadouts.json.bak. Open: review page (staged switches), role picker on capture (a button with a letter key would fire while typing the name; the management Role button fixes the role afterwards), moving misplaced items in repair, rule 2 (role categories as visible states), the factions field in the management view, IFAK group (scope question to Ben). |
| 1.9.6: long loadouts, readable failures, release, roles off | Must | Built 10 December 2026 after the group server evening (Ben). Long loadouts: RemapCharacterStorages cut loadouts over 8191 characters (Substring), so medic and drone loadouts failed with "loadout string is not readable"; QM\_Str.Slice/Tail cut in pieces, CLAUDE.md rule 11, self-test QM\_SelfTest\_LongStrings (fails with the old code). Readable failure for the Game Master: QM\_LoadoutApplier.GetReason gives a string key and argument (QM\_Apply\_ItemMissing, ItemNoRoom, NotCompatible, Faction, Damaged, Technical); players keep the short notice; the full report stays in QM\_Locker\_ApplyFailed. A missing item is named from loadouts.json "itemNames" (GUID=file name, written on capture, overwrite and load where the mods are present; a server without the mod has no other way to name it). Faction labels "Name (KEY)" everywhere a faction is listed (QM\_Text.FactionLabel): two factions can share a name. Release arsenal (toolbar dialog, X): everything, the chosen faction's side (Faction.IsFactionFriendly) or the faction alone, confirmed in a second step; every item in the scope's crates is switched on for everyone and loses the browser's role overrides (the first piece of the cascade above); whitelist.json categories still apply. Loadout manager: "Change role" (MenuFilter) cycles open → each role of the faction; the admin view shows the role. Item origin in the browser: the first addon of GetResourceAddons whose file system has the prefab's file (FileIO.FileExists "$addon:path"); the list also holds parents' addons and mods that only change a prefab, so neither first nor last entry is right (759 of 1758 items differ in the group modset). roles.enabled (settings page "QM roles", default on): off publishes an empty role table (vanilla roles), ProfileOf returns no profile (everything but the items switched off for everyone), every locker loadout is offered and taking one gives no role; self-test QM\_SelfTest\_RolesOff. Next feature release (Ben, 10 December 2026): browser views category → faction or mod, and sub-categories inside a category (rifles: assault rifles, rifles with grenade launcher, MG and so on), derived from the prefab's components; check the vanilla weapon components first. Also next feature release (Ben, 12 December 2026): each item row in the browser names the faction it comes from (the faction whose arsenal catalog lists it, "Name (KEY)"; several factions: the first and "+N"; extra items: the source faction), and the item view gets a sort or filter by faction, the same faction view as above. |
| Role manager in the Game Master | Should (1.9.1) | Built for 1.9.1 (Ben, 10 December 2026: create, manage, change and delete roles without JSON; built overnight, tested by Ben the next morning). A fourth button "Role manager" (named like the dialog, Ben, 10 December 2026) in the Quartermaster toolbar dialog (X/Menu, MenuFilter, chimeraInputCommon.conf:3665) opens a dialog built in script on the vanilla configurable dialog like the arsenal browser, so mouse, keyboard and controller work alike. Level 1, the roles of roles.json in file order (the deploy menu's order), each row with name, faction, limit and state: up/down select, A edits, Y (MenuFavourite) makes a new role as a copy of the selected one, X (MenuRefresh) switches it on or off (active), LB/RB (MenuTabLeft/Right) move it up or down, holding R3/V (MenuUnsubscribeAll, InputFilterHoldOnce 750 ms) deletes it, B closes. Level 2, the role's fields: name (A opens the vanilla edit box WLib\_EditBox; a string table key such as #AR-Role\_Medic shows translated and stays until the name is typed), faction (\* for every faction or one key), icon (the vanilla role labels ROLE\_\* of EEditableEntityLabel, EEditableEntityLabel.c:40-49 and :104), limit (none, 1 to 99), soldier (the faction's character catalog sorted by path, "automatic" for the vanilla choice; a \* role edits the soldier of the faction chosen with LB/RB, factionPrefabs), Game Master only (gmOnly), and "Arsenal", which opens the arsenal browser with the role's whitelist profile as target. Left/right change a value, B goes back. A new role (Ben, 10 December 2026): id made from the name, unique; the whitelist profile is an own copy of the source role's profile: arsenal.json gets a profile entry with "base" (the whitelist.json profile it copies, resolved to the first profile of a chain) and the source's own allow and deny; whitelist.json stays untouched, QM\_RuleStore reads the base profile again under the new id. A source role without a profile gives a role without one (faction default, as before). Delete (Ben, 10 December 2026): the role leaves roles.json; locker loadouts that were only for it become inactive (active false, roles kept, so the locker menu can switch them on again or another role can be added), loadouts for several roles lose the id; players in the role keep their gear and lose the role, as after a reload. The role's own arsenal.json profile goes too, unless another role names it; the last role cannot be deleted. Every change goes to the server (gm.settingsAccess as for the settings page), which changes a copy of roles.json (QM\_RoleStore.LoadCopy), saves it with roles.json.bak once per mission, reloads and publishes the roles; roles.json is written at once and the dialog gets the new list at once; reloading roles, rules and loadouts and sending them to every player waits until no change came for 1 s (QM\_RoleManager.Commit\_S, QM\_ConfigReload.ApplyAll\_S). If another mod provides the roles (sources.roles), the dialog says that roles.json does not apply. Code: Roles/QM\_RoleManager.c (server; the changes are plain functions on a store, covered by the self-test, plus a file case for the copied profile and the forgotten loadouts), Roles/QM\_RoleManagerDialog.c, QM\_LoadoutStore.ForgetRole, QM\_ArsenalBrowser.CopyProfile and RemoveProfile. While a role is open, its soldier stands on the right (LoadoutPreview.layout as in the locker menu; the role's soldier, else the slot's preview prefab) and turns like the locker figure. Not in the first build: vanillaRole, aliases and baseKitItems other than the setup page's radio (JSON only). Urgent for the next feature release (Ben, 10 December 2026, on the group server: "Save as base kit" at the locker only stores the kit of the player's own role, so ten roles need ten respawns): a row "Base kit" per role in the role manager with the choices: soldier prefab (automatic), the kit saved now, or one of the faction's saved locker loadouts, which is copied into the role's base kit; and "Use for all roles" to copy one kit into every role of the faction. The server writes roles.json as for the other role fields. |
| Setup assistant in the Game Master | Should | M6, part of the QM settings page (Ben, 9 December 2026), instead of the planned GitHub web page: a guided dialog asks the five rounds of questions an admin answers for a new server (factions, cost mode, locker menu and visibility; role catalogue, limits, role lock, capture rights; GM-only roles, cooldown, spawn points; whitelist strictness, guard, hostile items, medical kits; extra items, radio, sources, slots). The server knows the factions with their keys (FactionManager) and detects mods that need an entry, for example BON Action Animations by loading its parent prefab AnimationPlayerItem\_Base.et; then it asks whether to release all of them through inheritance or list them for sorting out. The server writes quartermaster.json, roles.json and whitelist.json to $profile:Quartermaster/, keeps each old file as .bak, and loads them with the runtime reload. loadouts.json is not generated: kits come from capture. Choices only, no free text except names, so it works with a controller; admins of rented servers without file access can set QM up in game. The web page is dropped; it may come back later as help before the first start. Camouflage and prefab groups (Ben, 9 December 2026, from setting up the group's server with Bundeswehr 3FT desert camouflage instead of Flecktarn, GRS vests and pouches in coyote and modular helmets in tan): the assistant finds the variants of an item family in the loaded mods and lets the admin choose a pattern per faction, for example Flecktarn or 3FT, Coyote, Black or Ranger Green. Families come from the prefab names (a common stem plus a colour or pattern suffix such as \_3FT, \_Fleck, \_Coyote, \_Tan, \_Black, \_RG) and from inheritance. The choice sets the role soldiers (characterPrefab, e.g. BWAR\_Character\_Rifleman\_3FT.et), adds the chosen variants through extraItems and denies the others in everyone.deny. Captured loadouts cannot be recoloured: the 3FT soldiers carry other storage component IDs than the Flecktarn ones, so their kits are captured again on the new soldiers; the assistant says which loadouts that affects. Sidearm per role (Ben, 9 December 2026: in the group's config only leaders, machine gunners and crew had pistols, so riflemen did not see the P8 their 3FT soldier carries a holster for): the assistant asks whether every role may take a pistol or which ones, and adds secondary: pistol to those profiles. Built for 1.9.1 (Ben, 9 December 2026) like the settings page, without an own menu: a second global category "Quartermaster setup" in the vanilla game settings holds the questions, staged on the server (QM\_SetupDraft, filled from the current files) so nothing changes while the admin answers; "Save and close" applies the page (Ben, 10 December 2026, replacing the "Apply setup" row and the planned toolbar button): the page opens with the current state (the camouflage set the faction's roles use, the radio of the base kit), only answers that differ from it are written, roles.json gets its .bak, and the runtime reload after it reads roles, whitelist and loadouts but not quartermaster.json, so live settings stay. First questions: role catalogue (keep roles.json or the 10 default roles) and camouflage per playable faction (up to four). Variants come from the faction's character entity catalogue, grouped by folder: mods keep each pattern in its own folder (Bundeswehr/ and Bundeswehr/Tropen/ for 3FT; RHS\_USAF\_USMC\_MEF/ and RHS\_USAF\_USMC\_MEF\_D/ for desert; RHS AFRF MSV/VKPO\_Summer/, VKPO\_Demiseason/, Flora/, VSR/), while a name suffix rule fails for RHS (Character\_RHS\_USAF\_USMC\_D\_Rifleman.et, numbered variants \_2, \_3). A folder with soldiers of at least three role labels is a set; the choices are Keep and every set, and each role takes the soldier with its iconLabel from the chosen folder. A role for one faction gets it as characterPrefab, a role for all factions ("\*") as a factionPrefabs entry for that faction, so captured loadouts keep their role IDs. The sidearm question became the live setting arsenal.sidearmForAll on the settings page: QM cannot rewrite whitelist.json in game without losing what it does not model, so the rule store adds the pistol group to every profile on load instead. Whitelist strictness, extra items and mod detection follow later. Access: gm.settingsAccess (admin, both, none; default admin) decides who sees both pages and the toolbar dialog; admin means the vanilla role ADMINISTRATOR (#login, the server's admin list, Server Admin Tools admins), not admins elected by vote (SESSION\_ADMINISTRATOR only, SCR\_VotingAdmin.c:16); Game Master means an unlimited editor (vanilla role GAME\_MASTER, SCR\_EditorManagerEntity.c:593-600) plus gm.rights settings. Baseline for the next feature release (Ben, 10 December 2026): the ten default roles name profiles (sl, tl, rifleman, mg, gl, medic, rto, engineer, at, marksman) that a fresh whitelist.json does not define, so every role takes the whole arsenal. The starter whitelist.json and the setup page's "10 default roles" write ten matching profiles, as tested on the dev server on 10 December 2026 (docs/examples/whitelist-roles.json): everyone gets clothing, IFAK, grenades, tools, small items, optics and attachments; rifles for all but MG; pistols for leaders, MG and AT; radios for leaders and RTO; MG and bipod for MG; medic items for the medic; explosives for the engineer; launchers for AT; sniper rifles and bipod for the marksman; factionDefaults \* is rifleman. Bug for the next feature release (Ben, 10 December 2026): "10 default roles" builds a fresh store (QM\_RoleStore.CreateDefault, QM\_SetupEditorAttributes.c:487) and loses the top-level baseKitItems; only the setup's radio is put back, so map and compass were gone on the group server. Fix: keep the current baseKitItems other than radios, and the default catalogue itself brings map and compass for every role. |
| Extra items per player | Could | Moved behind release B, not decided whether it comes at all (Ben, 22 December 2026: complex, and the normal arsenal can cover it). Earlier: wish for the next feature release (moved from 1.9.2 on 10 December 2026, and on past the hotfixes 1.9.3 and 1.9.4; when 1.9.2 became the release that saves the Game Master pages with the vanilla "Save and close"; player request on the group's Discord, accepted by Ben on 9 December 2026): a single player gets items on top of the role whitelist, for example optics approved on application. The arsenal stays open as before; this extends the role rights. whitelist.json gets a section players: Identity ID → allow list, added to that player's profile like everyone; allow by parent prefab applies, so one entry can release a family of optics. Later a Game Master attribute "Extra items" on a player writes the entry and loads it with the runtime reload. Open for Ben: whether the role's deny still wins over a player's allow (proposed: yes). Also planned for the next feature release (Ben, 9 December 2026): vehicle selection and limits per faction and role, e.g. only pilots spawn helicopters, at most 4 helicopters per faction, vehicle groups with a shared limit; applied on the server where vanilla spawns from vehicle depots and the build menu, the hook to be verified in the game's scripts first. Vehicles placed by the Game Master or the mission stay untouched. Prompted by "TOP- Quartermaster" (another mod, 16 November 2026: one server-wide allow list and vehicle limits, no roles); QM does not use the chat prefix #qm, which that mod uses. For the next feature release (admin feedback relayed by Ben, 9 December 2026, from the Warfare server's 2-7 arsenal, whose roles had to be unlocked but which was not GRS compatible and had many dependencies): roles unlock by rank in Conflict. Vanilla Conflict ties items to the rank, not roles; a role in roles.json gets an optional minimum rank (SCR\_ECharacterRank), the deploy menu shows a locked role as unavailable and CanAssignLoadout\_S refuses it, with the vanilla rank of the player as the only source; the hook and the rank API are to be verified in the game's scripts first. |
| Role icon in the player list | Should | M6, or a fix in 1.9.0 if the group test confirms it (Ben, 6 December 2026). Vanilla shows a loadout icon per player, taken from the loadout's character prefab (SCR\_PlayerListMenu.c:984, :1037-1046); QM role slots all spawn the faction's player character, so every QM role shows the same icon. A small modded SCR\_PlayerListMenu sets the role's icon (QM\_RoleSlotLoadout.QM\_GetIconInfo, as in the deploy menu). Visibility as vanilla by default: own faction only, the Game Master sees all (:1030, :1034); quartermaster.json ui.playerListRoles: faction (default), all (coop and PvE), off. Icon only: a role name column would need an overridden vanilla layout. |
| Coalition Squad Interface compat (QM\_CSICompat) | Should | Planned for the next feature release with the vehicle limits (Ben, 9 December 2026: 1.9.1 finishes the config in the Game Master; first planned for M6 next to the player list icon, Ben, 6 December 2026): CSI's squad display shows the QM role, and the icon does not change when the player picks up other gear. Leadership stays with CSI: squad and team leader icons come from the group and rank above the override, so CSI keeps showing who actually leads at the moment (Ben: that is right as it is). How: QM draws no icons of its own; it only tells CSI which role a player has (player 12 is AT, player 8 is MG), and CSI shows its own icon. The CSI icon follows from the role's iconLabel in roles.json, so roles an admin adds need no extra setting: ROLE\_RADIOOPERATOR → RTO, ROLE\_SAPPER → ENG, ROLE\_ANTITANK → AT, ROLE\_SHARPSHOOTER → SNIPER, ROLE\_GRENADIER → GREN, ROLE\_MACHINEGUNNER → MG, ROLE\_MEDIC → MEDIC, everything else AUTO. A separate add-on sets CSI's override icon this way when the role spawns (QM\_Api event; server side CSI\_RplBroadcastManager.UpdatePlayerOverrideIcon, CSI\_RplBroadcastManager.c:73) and again after a group change, because CSI resets the override to AUTO then (CSI\_PlayerDataManager.c:200-207). The override only covers RTO, ENG, AT, DEMO, SNIPER, GREN, MG and MEDIC (CSI\_Enums.c:152); other roles (rifleman, squad leader by role) stay AUTO and fall back to CSI's inventory scan (CSI\_ClientSystem.c:215-318). A squad leader can still change a member's override by hand. Uses CSI internals, not a public API: may break with CSI updates; QM Core never references CSI. |
| Category filter in arsenal crates | Should | Built and tested in M4: the player steps through categories (MG) and sees only those items and the ammo that fits them. Helps most in unrestricted arsenals. One key: Ctrl+F, gamepad left stick click. From 1.9.1 also a text search and a visible category column (M6) |
| Loader menu for vehicles and crates | Could | Backlog for a later release (Ben, 4 December 2026): only in areas the admin defines (within X m of an arsenal, at a vehicle service point, or both), a menu lists every item the player may see; any number go into the vehicle or crate. Charged against supplies in cost modes with supplies. Area, rules and room checked on the server |
| Bacon Loadout Editor compat (QM\_BaconCompat) | Dropped | Dropped (Ben, 10 December 2026): not needed, because QM Core's filter of GetFilteredArsenalItems (1.9.1) already makes Bacon's menu show each role only what it may take, and the inventory guard removes the rest. Kept for the record: first planned for 1.9.2 (Ben, 10 December 2026) as a separate add-on that depends on Bacon Loadout Editor; QM Core never references Bacon's classes, the compat talks to QM only through QM\_Api. Found 10 December 2026 in Bacon's scripts (read for compatibility): Bacon builds its item list anew on the client every time its menu opens (M4Test\_GunBuilder.c:396, a new Bacon\_GunBuilderUI\_Cache per menu) from the vanilla SCR\_ArsenalComponent.GetFilteredArsenalItems (GunBuilderUI\_Cache.c:39, sub-arsenals GunBuilderUI\_InventoryPanel.c:161). So QM Core filters that vanilla method and Bacon shows each role only what it may take, without any Bacon class, file or reference (built for 1.9.1, see Arsenal whitelist, hiding). Every vanilla caller goes through GetAvailablePrefabs (SCR\_ArsenalInventoryStorageManagerComponent.c:129 and :147, SCR\_InventoryStorageBaseUI.c:1481, SCR\_InventoryOpenedStorageArsenalUI.c:22), which QM leaves as it was, so the crate's storage keeps its full list. QM\_BaconCompat is only needed if this is not enough. Earlier plan, stage 1, without touching Bacon's classes: QM\_Api raises an "arsenal changed" event (arsenal browser, reload) and the compat tries to trigger Bacon's own cache rebuild from it; when a menu opens whose class name is Bacon's (`SCR_MenuHelper.GetOnMenuOpen`, SCR\_MenuHelper.c:61; the class is compared by name, not referenced), the player sees once that the menu lists every item and that QM removes what the role may not carry. Whether a hint can be laid over Bacon's own menu is checked then. Stage 2: Bacon asks QM's rules before it spawns an item and filters its menu by category. Tested 10 December 2026 on the dev server: the inventory guard removes an MG taken through Bacon by a non-GM medic, an allowed rifle stays, items switched off in the arsenal browser still show in Bacon and are removed on taking, items switched on appear in Bacon only after a restart. Licence: Bacon Loadout Editor uses its own licence ("may not be shared or adapted in any way or form unless explicit permission from the author is provided in writing"); permission was asked on 4 December 2026 without an answer. Many add-ons under APL on the Workshop depend on and extend Bacon (search bar, slot patches, saving fixes). Ben accepts the risk that the Workshop removes the compat after a complaint |
| Settings per scenario | Could | Backlog after 1.9.0: optional roles.json and whitelist.json per scenario |
| Role names per language set by the admin | Could | Backlog after 1.9.0. Until then the role name in roles.json is a string table key (translated per player, used by the default catalog) or plain text (shown as written) |
| MCF as source of truth | Could | QM MCF-Compat (M8), parked until MCF offers a query API |

## Architecture

The server owns all data and decisions; each client only receives what it needs to show its own role.

&#91;embedded content: Architecture · client and server\]

| Runs on | Component | Job |
| --- | --- | --- |
| Server | Entry point (modded `SCR_BaseGameMode`) | Loads the JSON files in OnGameStart, registers QM's own providers, publishes the role locks when a player registers |
| Server | Source registry | Holds one source per subsystem: QM's own or a registered provider |
| Server | Role service | Role slot table, base kit, role labels, role locks per player until the restart |
| Server | Loadout applier | Applies the loadout string over the current gear, resets role labels, compares target and actual state |
| Server | Arsenal check and inventory guard | Rejects takes the role does not allow; removes disallowed items whatever spawned them (M4) |
| Server | Cost service | Applies the cost mode |
| Server | Group service (optional) | Creates predefined groups and their frequencies (M6, next feature release) |
| Server | Muster service (QM Muster) | Fetches and parses the slot list, maps Identity IDs, registers as provider |
| Client | Deploy menu entries | Shows the roles the server offers, hides full and locked roles |
| Client | Arsenal filter | Hides disallowed items using the rule profile of the own role |
| Client | Locker actions and menu | Shows offered loadouts and the preview list |

**Messages between client and server:**

| Direction | Message | When |
| --- | --- | --- |
| Server → all | Role slot table (faction, role ID, name, spawn prefab, icon prefab, limit per slot), limit scope, lock switch and role locks | At start, on change and on join in progress |
| Server → owner | Locker offer: loadout names, cooldown, capture right, role name | When the player opens the locker's action menu |
| Client → server | Locker slot action (a user action that runs on the server) | Player picks a loadout (M2) |
| Client → server | Select loadout, request preview | Locker menu (M6) |
| Server → owner | Preview item list | Answer to a preview request |
| Server → owner | Rule profile of the own role | On role change, spawn and join in progress (M4) |
| Client → server | GM commands: reload slot list, assign or release a slot, change a role | Checked against the GM rights in quartermaster.json |
| Server → owner | Notification (string key and parameters) | Refusals, removed items, role assignment, results of GM commands |

The client never receives the JSON files. It gets the rule profile of its own role (categories plus allow, deny and max lists) and evaluates it against the item database, which every machine builds from the same loaded mods. The server checks every take again.

As built, QM needs no component on the game mode or the player controller, so it works with any game mode prefab: a modded `SCR_BaseGameMode` is the entry point, the registry is a set of lazily created server singletons, owner messages are RplRpc methods on a modded `SCR_PlayerController`, and replicated role data lives on the modded loadout manager.

The deploy menu is the one place where server and client must hold the same list: `SCR_LoadoutManager` replicates a player's choice only as an index into `m_aPlayerLoadouts`. QM therefore adds a fixed pool of role slots on every machine in the same order and replicates only which role each slot shows (section Roles, spawn and restart).

## Integration and extension points

QM is built so other mods can dock on, in both directions. The goal: any framework, MCF included, can become the single source of truth for who plays what with which rules, while QM enforces it in the world.

**Others feed QM (providers).** Every subsystem has a provider interface in QM Core. QM ships its own provider for each, backed by its JSON files; another mod or a bridge add-on registers its provider at game start. quartermaster.json picks one source per subsystem (`sources.*`), so no task is ever handled by two systems.

| Subsystem | Interface | QM's own source | Other possible sources |
| --- | --- | --- | --- |
| Roles and role assignment | `QM_RoleProvider` | roles.json and the deploy menu | QM Muster (slot list), MCF |
| Base kits and role kits | `QM_KitProvider` | `baseKits` in roles.json | MCF role kits |
| Item rules | `QM_ItemRuleProvider` | whitelist.json | MCF item rules |
| Groups and frequencies | `QM_GroupProvider` | `vanilla` (default: the game mode or a group mod) or groups.json | QM Muster squads, MCF squads |
| Spawn points | `QM_SpawnProvider` | `spawn.*` in quartermaster.json | QM Muster (squad spawn points) |
| Permissions | `QM_PermissionProvider` | `gm.rights`, `capture.allowed` | – |

**QM enforces, whatever the source.** Arsenal filter, take check, inventory guard, locker, cost and role labels always run in QM. They are the part that frameworks with their own menus leave out, and the part that works the same on console and PC.

**Others read QM (public API).** `QM_Api` is a static entry point with a version number (`QM_Api.VERSION`):

- Queries: a player's role, the role catalog, whether an item is allowed for a player, the source of each subsystem.
- Events (ScriptInvoker): role spawned, role locked, base kit applied, loadout applied, item refused or removed.
- Registration: `QM_Api.RegisterProvider(subsystem, id, provider)`, before OnGameStart.

**Rules:**

- Interfaces are built with the subsystem they serve: roles and kits in M3 (built, described in docs/API.md), item rules in M4, groups and spawn points in M7. The API is documented in docs/API.md for 1.9.0. After 1.9.0 changes are additive; a breaking change raises `QM_Api.VERSION` and is announced in the changelog.
- A source named in quartermaster.json but not registered at start is logged (`QM_Source_Missing`); QM falls back to its own source. Item rules fall back as set in `sources.itemRuleFallback` (default: lock everything), so a missing rule source never opens the arsenal.
- Bridges live in their own add-on that depends on QM Core and the other mod (like QM MCF-Compat), so neither side depends on the other. QM Core detects other mods only by add-on GUID (`GameProject.GetLoadedAddons`) to log hints, never through a class reference.

**Known neighbours:**

| Mod | How QM gets along |
| --- | --- |
| Milsim Creator Framework (MCF) | QM MCF-Compat would register MCF as source for roles, kits, item rules and groups; QM keeps arsenal filter, guard and locker. Parked (M8) until MCF offers a query API; the MCF author declined for now (3 December 2026) |
| GTG Groups and Radios (686CC0D56EB1031E) | Creates groups from `$profile:group-config.json` and sets their frequencies when a player joins. Keep `sources.groups` on `vanilla`; after a loadout QM only tunes the radio back to the group frequency GTG set. QM\_CompatGuard warns if GTG is loaded and `sources.groups` is `qm` |
| Loadout editor mods (Bacon Loadout Editor, WCS Loadout Editor) | They spawn items past the arsenal; the inventory guard (M4) removes what the role may not carry, and QM\_CompatGuard names them in the log |

## Classes per add-on

The responsibilities are binding; class names may still change. Classes marked with a milestone are not built yet.

**QM Core**

| Class | Kind | Job |
| --- | --- | --- |
| Modded `SCR_BaseGameMode` | Entry point | OnGameStart loads the files and publishes the role slot table; OnPlayerRegistered and OnPlayerAuditSuccess publish the role locks |
| `QM_Config` | Data class | quartermaster.json |
| `QM_LoadoutStore`, `QM_RoleStore` | Data classes | loadouts.json, roles.json (with `QM_BaseKitEntry` per faction) |
| `QM_RuleStore` (M4), `QM_GroupStore` (M6) | Data classes | whitelist.json, groups.json |
| `QM_Paths`, `QM_Log`, `QM_Text`, `QM_Authority` | Helpers | File paths, log lines, player texts with fallback, server check |
| Modded `SCR_PlayerController` | Owner messages | Locker offer and notifications as RplRpc |
| `QM_ClientState` | Client cache | Locker offer, cooldown, capture right, role name |
| `QM_LockerService` | Service | Offer, take, capture of loadouts and base kits, cooldown |
| `QM_LockerSlotAction`, `QM_CaptureLoadoutAction`, `QM_CaptureBaseKitAction` | User actions | One locker slot; capture the current gear as a loadout or as the base kit of the own role |
| `QM_LoadoutApplier`, `QM_LoadoutWriter` | Services | Apply over current gear: faction and character prefab check, removal before adding, restore on failure, role labels, target and actual check |
| `QM_CostService` | Service | Cost modes |
| `QM_RoleService`, `QM_BaseKit` | Services | Role slot table from roles.json, spawn and icon prefabs, role locks; base kit and role labels after spawn |
| Modded `SCR_LoadoutManager` | Deploy menu hook | Fixed pool of role slots, `GetPlayerLoadoutsByGroup` override, limits and role lock (`QM_CanTakeRole`, the same check on server and client) in `IsLoadoutAvailable` and `CanAssignLoadout_S` |
| `QM_RoleSlotLoadout` | Loadout class (`SCR_FactionPlayerLoadout`) | One deploy menu slot; name, faction, limit and availability come from the replicated table |
| Modded `SCR_LoadoutButton`, `SCR_LoadoutRequestUIComponent` | Client UI hooks | Role icons from the faction's character catalog; rebuild the list when role counts change |
| Modded `SCR_ResourcePlayerControllerInventoryComponent` | Server hook | Role check in `RpcAsk_ArsenalRequestItem_` before `super`; every arsenal take of the inventory menu ends there |
| Modded `SCR_SpawnPoint` (M3) | Spawn rules | Shows only allowed points (`IsSpawnPointVisibleForPlayer`, SCR\_SpawnPoint.c:109) and refuses the others on the server (`CanReserveFor_S`, line 195) |
| `QM_Api`, `QM_SourceRegistry`, provider base classes (roles and kits built in M3; M4, M7) | Public API | Queries, events, provider registration, one source per subsystem |
| `QM_SpawnRules`, `QM_SpawnService` | Spawn rules | Join and respawn lists, radio backpack filter, who has spawned since the start (per identity); the same check on server and client; rules reach the owner through an RplProp on the player controller |
| Modded `SCR_SpawnPointRequestUIComponent`, `SCR_MissionHeader` | Client UI hook, mission header | Re-checks an open deploy menu when the spawn rules arrive; `m_sQM_RespawnPoints` |
| `QM_Radio` | Service | Retunes channels 1 to n to the group frequencies after a kit or loadout and after a group join |
| `QM_QuickSlots` | Service | Asks the owner for its quick bar after a capture, stores it next to the loadout string, sends it back after an applied loadout |
| `QM_OwnRoleProvider`, `QM_OwnKitProvider` | Providers | QM's own sources for roles and kits (roles.json and its baseKits) |
| `QM_ItemDatabase`, `QM_RuleEngine` (M4) | Services | Scan the arsenal catalogs of all loaded mods and classify items; evaluate a rule profile, derive ammo, count `max` |
| `QM_ArsenalFilter` (M4) | Client hook | Built: hides disallowed items before the crate builds previews, while `SCR_InventoryStorageBaseUI.GetAllItems` and its override in SCR\_InventoryOpenedStorageArsenalUI list (see Crate hiding and category filter) |
| `QM_InventoryGuard` (M4) | Service | Server: checks every item that enters a player's inventory, whatever put it there, against the role (and with the switches against pickups and the faction); removes disallowed items and names them to the player. Weapons keep their fixed magazines |
| `QM_CompatGuard` (M4) | Service | Detects known neighbours by add-on GUID (loadout editors, GTG, MCF) and logs hints |
| `QM_GroupService` (M6) | Service | Creates predefined groups with names, sizes, frequencies and access lists; keeps them and their texts; a modded SCR\_PlayerControllerGroupComponent.CanPlayerJoinGroup lets menu and server refuse players who are not on a group's list |
| `QM_LockerComponent`, `QM_EditorAttributes` (M6) | Component, GM attributes | Faction and roles per locker; locker faction and offered roles, later cost mode and active roles |
| `QM_SelfTest` | Service | `-qmSelfTest`: server self-test without players |

**QM Muster**

| Class | Kind | Job |
| --- | --- | --- |
| `QM_MusterService` | Service | Schedule, fetch via `RestContext`, keep the last valid list |
| `QM_SlotListParser` | Service | Validates and parses in chunks over several frames |
| `QM_Orbat` | Data classes | Squads, slots, reservations |
| `QM_MusterProvider` | Provider | Roles, groups and spawn points from the slot list |
| `QM_PlayerHistory` | Service | player-history.json |
| `QM_MusterEditorActions` | GM actions | Reload, assign, release |

**QM MCF-Compat** (parked, M8): `QM_MCF_Providers` register MCF as source for roles, kits, item rules and groups.

## Data files and schemas

All server files live in `$profile:Quartermaster/` and never leave the server. Common rules:

- Every file has a `version` field, starting at 1. QM migrates older versions and refuses newer ones with a log error.
- IDs use lowercase letters, digits, `_` and `-`, up to 32 characters.
- A file that fails validation is not loaded; QM keeps the built-in defaults or the last valid state and logs the error. Missing files are created with defaults on first start, written indented for hand editing.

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

`gameVersion` shows after a game update which loadouts were captured with an older version. `cooldownSec` overrides the default from quartermaster.json; `cost` is only used in the Fixed cost mode. QM applies a loadout only to compatible characters (section Loadout locker).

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
      "gmOnly": false,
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
- `limit` (0 = none) only takes effect when quartermaster.json sets `roles.limitScope` to `group` or `faction`.
- `gmOnly` (M6): the role is hidden in the deploy menu until a GM assigns it to a player. The GM uses the entity attribute “QM role” of a player's character: a role is given at once (as with locker.takeAssignsRole: slot, labels, item and spawn rules; the gear stays) and binds like a role lock until the GM chooses “Free choice”, which also lifts the lock. The server keeps GM roles per identity and replicates them with the locks, so QM\_CanTakeRole hides gmOnly roles on both sides; limits still apply. gm.rights function changeRole.
- `iconLabel` (an `EEditableEntityLabel` such as `ROLE_MEDIC`) picks the deploy menu icon from the faction's character catalog, which exists in every game mode, also where the game mode has no role loadouts (Conflict).
- `aliases` are other names of the role: names of vanilla loadouts, so QM finds the faction's matching character, and role names of other systems.
- `characterPrefab` sets the spawn character. Empty: the faction's vanilla loadout with the role's name, else with the first matching alias, else the faction's first vanilla loadout.
- `vanillaRole` names the matching vanilla specialist label (`ROLE_MEDIC`, `ROLE_SAPPER`). The label makes the character faster at the specialist actions, it unlocks nothing: anyone with the tool can build or treat, a qualified character does it 1.5 to 4 times as fast (`m_fQualifiedPersonnelBonusUseSpeedFactor`, for example SCR\_CampaignBuildingBuildUserAction.c:5). A loadout string carries the labels of the character it was captured from, so QM resets them from the role after every applied loadout.
- `baseKits`: one loadout string per faction (`*` for every faction without its own entry), written by the locker action or by hand. Without an entry for the character's faction QM builds the base kit automatically (section Roles, spawn and restart).

**whitelist.json** (M4)

```json
{
  "version": 1,
  "unclassified": "deny",
  "everyone": { "categories": ["medical_ifak"] },
  "medicalIfak": ["<bandage prefab>", "<tourniquet prefab>", "<morphine prefab>"],
  "factionDefaults": { "US": "us_default", "*": "default" },
  "profiles": {
    "mg": {
      "primary":     { "categories": ["mg"], "allow": ["<MG3 RIS prefab>", "<MG5 prefab>"] },
      "secondary":   { "categories": ["pistol"] },
      "ammo":        "derived",
      "attachments": { "categories": ["optic", "bipod"] },
      "clothing":    { "categories": ["uniform", "vest", "helmet", "backpack"] },
      "equipment":   { "categories": ["grenade"], "deny": ["<40 mm grenade prefab>"], "max": { "<frag grenade prefab>": 2 } },
      "radio":       { "allow": ["<squad radio prefab>"] },
      "tools":       { "allow": ["<shovel prefab>", "<wire cutter prefab>"] }
    }
  }
}
```

QM categories: rifle, mg, pistol, launcher, sniper, grenade, explosive, optic, bipod, attachment, uniform, vest, helmet, backpack, radio, medical, tool, misc. Most map to the vanilla arsenal item type (`SCR_EArsenalItemType`): rifle to `RIFLE`, mg to `MACHINE_GUN`, sniper to `SNIPER_RIFLE`, launcher to `ROCKET_LAUNCHER`, grenade to `LETHAL_THROWABLE` and `NON_LETHAL_THROWABLE`, medical to `HEAL`, uniform to `TORSO`, `LEGS`, `FOOTWEAR` and `HANDWEAR`, vest to `VEST_AND_WAIST`, helmet to `HEADWEAR`. The enum has no optic, bipod, handheld radio, tool or grenade launcher: those sit in `WEAPON_ATTACHMENT` or `EQUIPMENT`, so QM tells them apart by the item's components. The mapping table is fixed in M4. A group is either an object with categories, allow, deny and max, or `derived` for ammo.

- `factionDefaults` maps a faction key, or `*`, to the profile of every role of that faction without its own `whitelist`.
- `max` limits how many of one prefab a player may carry; the take check and the inventory guard count what the player already has (built and tested in M4, 4 December 2026). Counted is every entity of the prefab in the character's storages (\`InventoryStorageManagerComponent.GetItems\`), the magazine loaded in a weapon included (\`BaseWeaponComponent.GetCurrentMagazine\`). If several groups name the same prefab, the highest value applies. A take beyond the limit is refused with the notification \`QM\_Arsenal\_Max\`; an item that arrives another way is removed. Base kits and locker loadouts may hold more, the Game Master has no limit, and crates keep showing the item because the count changes with every take.
- **Medical in two tiers (built and tested in M4, 4 December 2026):** profiles also take `medical_ifak` and `medical_medic`. `medical_ifak` releases the medical items of the IFAK list, `medical_medic` (the same as `medical`) all of them. The IFAK list is chosen on the settings page ("IFAK: medical items for every role", saved as `medicalIfak` in arsenal.json), else `medicalIfak` in whitelist.json. Without either, every medical item is in the IFAK: QM sets no list of its own (Ben, 18 December 2026; the built-in default of 4 December is gone). Injections and infusions cannot be told apart from components without mod classes, hence a list. `everyone` is one group that every profile gets in addition, for example the IFAK for all roles; its `deny` joins each profile's deny. Roles without a profile may still carry everything.
- **`arsenal.medicalKits`** in quartermaster.json (default `true`): `false` takes the medical kit (the item with `SCR_HealSupportStationComponent`, MedicalKit\_01\_base.et:77) away from everyone but the Game Master, before any profile, medics included. Base kits and locker loadouts may still contain it.
- A role with neither its own profile nor a faction default may carry everything its faction's arsenal offers. Profiles that roles.json names but whitelist.json does not define are listed once in `QM_Whitelist_Loaded`, not as errors: the default role catalog names a profile per role.
- `extraItems` (built in M4) adds items of other factions or mods to a faction's arsenal at mission start, per faction key: a source faction and category such as `"US": ["RHS_USAF:rifle", "RHS_AFRF:launcher"]`, or a prefab. Weapons bring the magazines of their source catalog that fit their wells (an RPG-7 brings its rockets); `:noammo` after an entry opts out. With it QM replaces arsenal compat mods that put one mod's items into another faction's crates, as long as the item mod lists its items in a vanilla arsenal catalog. Verified on 4 December 2026 in the QM test world with the Bundeswehr mod: "BW Mod to US Arsenal" adds 171 BW items to the 182 vanilla US items and keeps those; `"US": ["BWAR"]` adds 241 (the whole BWAR arsenal) and keeps them as well; crates, filter and hiding behave the same. Not replaced: compat mods that rebuild a faction's characters, groups or vehicles (this one also swaps the US character, group and vehicle catalogs), compat mods that join the scripts of two mods, and items no arsenal catalog lists (`QM_ExtraItems.c`). A `replace` switch that hides a faction's own items is a possible later addition.

**groups.json** (M6, next feature release, only read with `sources.groups` set to `qm`)

```json
{
  "version": 1,
  "replaceVanillaGroups": true,
  "allowPlayerGroups": false,
  "groups": [
    {
      "id": "tf_hq",
      "faction": "US",
      "name": "TF-OPZ",
      "description": "Overall command",
      "size": 3,
      "frequenciesMHz": [48.0, 32.0],
      "allowedIdentities": ["<identity-id>", "<identity-id>"]
    },
    {
      "id": "alpha",
      "faction": "US",
      "name": "Alfa",
      "description": "Rifle squad",
      "size": 20,
      "frequenciesMHz": [40.0, 49.0]
    },
    {
      "id": "reserve",
      "faction": "US",
      "name": "Rot-Vier-Eins",
      "description": "Not ready: away or sorting out the loadout",
      "size": 15
    }
  ]
}
```

- Groups appear in the vanilla group menu in file order. They are created at game start, stay when empty, and players cannot delete them.
- `replaceVanillaGroups` (default false) removes the faction's existing playable groups first. `allowPlayerGroups` (default true) set to false stops players from creating their own groups (vanilla `SetNewGroupsAllowed`, SCR\_GroupsManagerComponent.c:295). With true, empty predefined groups do not block new player groups; vanilla refuses a new group while an empty one exists (line 1379).
- `frequenciesMHz` is optional and takes any number of entries: entry 1 is the group frequency on channel 1, entry 2 goes to channel 2, and so on, for example a platoon or command net that several groups share. QM sets no limit, because the engine sets none: the number of channels comes from the radio prefab (TransceiversCount, BaseRadioComponent.c:28). Entries beyond the radio's channels are skipped and logged; a frequency outside a channel's range or off its step (GetMinFrequency, GetMaxFrequency, GetFrequencyResolution, BaseTransceiver.c:19–34) is refused with a log warning. In practice one or two entries are enough; three are for the top command groups. Without frequencies vanilla assigns a free one. Two groups with the same first frequency are allowed and logged.
- `allowedIdentities` restricts a group to the listed Identity IDs; empty or missing: open to the whole faction. QM overrides `CanPlayerJoinGroup` (SCR\_PlayerControllerGroupComponent.c:136), which both the group menu (SCR\_GroupTileButton.c:638, SCR\_GroupRequestUIComponent.c:156) and the server's join request (`RPC_AskJoinGroup`, line 946) call. The menu shows the join as unavailable and the server refuses it (`QM_Group_Refused`), so nobody is thrown out after joining. GMs are exempt; QM Muster adds the identities of its slots.
- Name and description stay as configured: if a leader change or a player edits them, QM writes them back.
- The file holds Identity IDs, so like every QM file it stays on the server and never goes into a repository.
- Coming from GTG Groups and Radios, the fields map one to one: `groupName` → `name`, `maxMembers` → `size`, `radioFrequencies` → `frequenciesMHz`, `allowedPlayerUIDs` → `allowedIdentities`, `deleteExistingGroupsOnStart` → `replaceVanillaGroups`, `allowNewGroupCreation` → `allowPlayerGroups`; `debugLogging` is `log.level`. Only one of the two may own the groups.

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
squad|alpha|Platoon 1 / Squad Alpha|size=8|spawn=QM_Spawn_North
slot|alpha|sl|<identity-id>|Ben
slot|alpha|mg|<identity-id>,<identity-id>|Max
slot|alpha|medic||
```

- The first line must be exactly `#QM-MUSTER 1`. Later lines starting with `#` are comments; empty lines are ignored.
- `squad|<squad id>|<display name>|<options>`: options are `key=value`, currently `size` and `spawn` (entity name of a spawn point). A squad ID that exists in groups.json uses that group; otherwise QM Muster creates the group.
- `slot|<squad id>|<role id>|<identity ids>|<display name>`: several Identity IDs are separated by commas, because one person can have one ID per game-platform combination. An empty ID field marks a free slot.
- Fields are separated by `|`; names may not contain `|`. Identity IDs must have UUID format.
- Unknown squads, roles and spawn points are dropped and logged.

## Configuration

quartermaster.json holds every server setting; a missing key takes its default.

The file was named `config.json` up to the test builds 0.9.x; admins mistook it for the server's own `config.json`. From 1.9.0 it is `quartermaster.json` (Ben, 9 December 2026). While `quartermaster.json` is missing, QM still reads `Quartermaster/config.json` and logs `QM_Config_OldName`, so servers set up with a test build keep working until the admin renames the file.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `version` | int | 1 | Schema version |
| `sources.roles`, `sources.kits`, `sources.itemRules`, `sources.spawn` | string | `qm` | Source of truth per subsystem: `qm` or the ID of a registered provider (`muster`, `mcf`, …) |
| `sources.groups` | string | `vanilla` | `vanilla` (the game mode or a group mod owns groups), `qm` (groups.json, M6) or a provider ID |
| `sources.itemRuleFallback` | string | `lockAll` | If the item rule source is missing: `lockAll`, `qm` or `unfiltered`. The other subsystems fall back to QM's own source |
| `gm.rights` | string or list | `all` | `all`, `none`, or a list of functions: `placeLocker`, `editLocker`, `captureLoadout`, `saveBaseKit`, `reloadMuster`, `assignSlot`, `releaseSlot`, `changeRole`, `setCostMode`, `setActiveRoles` |
| `capture.allowed` | string | `admin` | Who may capture loadouts and base kits: `admin`, `gm`, `both`, or `everyone` (test servers only) |
| `cost.mode` | string | `auto` | `auto`, `free`, `conflict`, `supplies` or `fixed`; conflict, supplies and fixed from M6 |
| `locker.defaultCooldownSec` | int | 60 | Wait time between two loadouts per player |
| `locker.slots` | int | 20 | Loadouts per locker, at most 50 (Ben, 19 December 2026); the action menu shows at most 12 of them (the slot actions of the prefab), the locker menu all |
| `locker.showLoadouts` | string | role | role: own role and open loadouts; all: every loadout of the faction |
| `locker.rolelessSeeAll` | bool | true | Players without a QM role see every loadout of their faction |
| `locker.takeAssignsRole` | bool | false | Taking another role's loadout also gives that role; role limits and role lock apply |
| `locker.menu` | bool | false | Locker menu with item list preview (M6); off: action menu only |
| `roles.limitScope` | string | `none` | Role limits: `none`, `group` or `faction` |
| `roles.lockAfterFirstChoice` | bool | true | Role lock after the first spawn, until the restart |
| `roles.reserveRole` | string | `reserve` | Role for players without a slot in ORBAT mode |
| `spawn.respawnPoints` | list | empty | Entity names of the spawn points allowed for respawns; an entry ending in \* matches a prefix (QM\_Spawn\_North\_\*); empty: every point vanilla offers |
| `spawn.joinPoints` | list | empty | Entity names of the spawn points allowed for the first spawn; empty: same as respawn |
| `spawn.radioBackpack` | string | `group` | Radio backpack spawns: `off`, `group` (own group) or `faction` |
| `radio.retuneAfterLoadout` | bool | true | After QM applies a base kit or loadout, and after a group change, the radio is tuned to the group frequencies again |
| `arsenal.guard` | string | `remove` | Take check and inventory guard: `remove` (refuse and remove), `log` (only log what would be refused or removed, for trying out rules on a live server) or `off`. Items without an arsenal entry follow `unclassified` in whitelist.json |
| `arsenal.adminCatalog` | list | empty | Prefabs added to the item database by hand |
| `arsenal.guardPickups` | bool | false | The inventory guard also checks items picked up from the ground, the dead and vehicles. Off: only newly spawned items (arsenal, loadout editor mods, locker) are checked |
| `arsenal.enemyWeapons` | string | `allow` | `block`: players may not take or pick up weapons of a hostile faction, nor their ammo, from any source (loot too, also with `arsenal.guardPickups` off). Text, not bool, because `false` reads like "enemy weapons not allowed" |
| `arsenal.enemyClothing` | string | `allow` | `block`: players may not carry uniforms, vests and helmets of a hostile faction; backpacks stay free |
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
  "sources": { "roles": "qm", "groups": "vanilla" },
  "gm": { "rights": "all" },
  "capture": { "allowed": "admin" },
  "cost": { "mode": "auto" },
  "roles": { "limitScope": "faction", "lockAfterFirstChoice": true },
  "spawn": { "respawnPoints": ["QM_Spawn_Main"], "radioBackpack": "group" },
  "arsenal": { "unclassified": "deny", "guard": "remove", "medicalKits": true, "enemyWeapons": "allow", "enemyClothing": "allow" },
  "muster": { "enabled": true, "url": "https://example.org/qm/slots.txt", "allowedDomains": ["example.org"], "intervalSec": 300 }
}
```

**Mission header** (`game.gameProperties.missionHeader` in the server config). Only flat fields, because subconfigs created there lose their defaults ([T184217](https://feedback.bistudio.com/T184217)).

| Field | Type | Overrides |
| --- | --- | --- |
| `m_sQM_CostMode` | string | `cost.mode` |
| `m_sQM_ActiveRoles` | string, comma-separated role IDs | `active` in roles.json |
| `m_sQM_RespawnPoints` | string, comma-separated entity names | `spawn.respawnPoints` |
| `m_sQM_MusterUrl` | string | `muster.url`; the domain must still be on the allowlist |
| `m_iQM_MusterIntervalSec` | int | `muster.intervalSec` |

**Precedence:** GM game settings, then mission header, then quartermaster.json, then built-in defaults. Sources, GM rights and the domain allowlist can only be set in quartermaster.json.

## Roles, spawn and restart

Roles are chosen in the vanilla deploy menu, or assigned by another role source (QM Muster, a bridge) when the admin sets one.

**Deploy menu integration:**

- At start, QM appends a fixed pool of 64 role slots (`QM_RoleSlotLoadout`) behind the vanilla loadouts in `SCR_LoadoutManager.m_aPlayerLoadouts` (protected array, via modded class), on the server and on every client in the same order. The loadout manager replicates a player's choice only as an index into this list, so slots are never added, removed or reordered at runtime. Only a slot table replicates, one line per slot: faction, role ID, name, spawn prefab, icon prefab, limit, preview prefab. The deploy menu preview shows the preview prefab (the role's characterPrefab, else the icon character), because in Conflict every role spawns the faction's player character. The pool is filled faction by faction, so a full pool drops whole factions last (logged as `QM_Roles_PoolFull`); the default catalog uses 40 slots for the four Conflict factions.
- While QM offers roles for a faction, the faction's vanilla loadouts are hidden and refused.
- The spawn prefab comes from `characterPrefab` or the faction's vanilla loadouts; the icon comes from the faction's character catalog (`iconLabel`), read by a modded `SCR_LoadoutButton.GetUIInfo`. `OnLoadoutSpawned` (server, SCR\_BaseGameMode.c:1481) applies the base kit and the role labels.
- `GetPlayerLoadoutsByGroup` is overridden. The deploy menu uses it instead of `GetPlayerLoadoutsByFaction` as soon as the player is in a group and the faction has group roles configured (SCR\_LoadoutRequestUIComponent.c:272), which the vanilla Conflict factions do; without the override, QM roles disappear for players in a group.
- **Limits and lock:** vanilla replicates every player's chosen loadout to all machines (`m_aPlayerLoadoutInfo`, SCR\_LoadoutManager.c:14), so server and client run the same check. A role is full when the connected players holding it (chosen, spawned or not) reach its limit, counted in the player's group (`group`; no group, no limit) or faction (`faction`). With `roles.lockAfterFirstChoice` the first spawn locks the player to that role until the server restarts, keyed by identity ID, or by player name on a server without backend connection, so the lock survives a reconnect.
- Role on the map (planned for 1.9.1; Ben, 9 December 2026, after the group's event: players picked their role twice, once with faction and group, once on the map). Vanilla opens the role selection menu (faction, group, role) while the player has no faction, and the map deploy menu after that (SCR\_PlayerDeployMenuHandlerComponent.c:105-119); its Continue needs a faction and a loadout (SCR\_RoleSelectionMenu.c:308). Vanilla's auto spawn (SCR\_AutoSpawnLogic.c) is no option: it picks faction, role (:47-56) and spawn point (:71) itself and skips the menus. With deploy.roleOnMap on, QM hides the role list in the role selection menu, gives the player the first free role of the faction when they join it (limits and role lock apply) so Continue works, and the player picks the real role on the map next to the spawn point, so one choice deploys. If the map offers no spawn point choice, the menus stay vanilla. The vanilla deploy menu skips unavailable loadouts (SCR\_LoadoutRequestUIComponent.c:285), so full and locked-out roles are hidden, and `CanAssignLoadout_S` refuses them on the server (`QM_Role_Refused`). Vanilla never rebuilds the list while the menu is open (`OnLoadoutsChanged` is empty, line 218); QM rebuilds it when role counts change. A GM function to lift a lock follows with the GM rights (`changeRole`, M6).

**Default catalog:** squad leader, team leader, rifleman, MG gunner, grenadier, medic, radio operator, engineer, anti-tank, marksman, each for every playable faction (`faction: "*"`). The names are vanilla string table keys, so the deploy menu shows them in every game language without QM strings. Medic and engineer carry the vanilla labels `ROLE_MEDIC` and `ROLE_SAPPER`. The admin edits or extends the catalog in roles.json; new roles need no mod update.

**Base kit, three tiers:**

1. **Automatic (default):** the spawned character keeps top, trousers, shoes and dog tags, plus the first radio, map and compass it carries; they stay where they are, and are spawned again if their container was removed. Everything else goes, including the contents of the kept clothing. Items the inventory refuses to delete (players carry `PersonalBelongings_US`) stay and are logged.
2. **Captured in game** (recommended for less experienced admins): dress at the arsenal, then choose “Save as base kit: \<role>” at the locker (`capture.allowed`). QM writes the loadout string for the player's faction into `baseKits` in roles.json.
3. **Advanced:** a loadout string in `baseKits` by hand, per faction or `*`, for example as a config mod, or a different spawn character via `characterPrefab`.

A stored kit that does not fit the character (another prefab, a broken string) falls back to the automatic kit, so nobody spawns with the full prefab gear.

**Quick bar:** the vanilla loadout string does not keep it (SCR\_PlayerArsenalLoadout.c:200–330), and the quick bar lives only on the owner's machine: `SCR_CharacterInventoryStorageComponent` fills it in `InitAsPlayer` for the controlled character (line 1341) and has no RPC for it. So after “Capture loadout” or “Save as base kit” the server asks the owner for quick slots 5–10 and stores their prefabs as `quickSlots` next to the string (loadouts.json, `baseKits` in roles.json). After an applied loadout or base kit the server sends them back and the owner puts matching items into the same slots (`StoreItemToQuickSlot`, line 378). Slots 1–4 follow the weapon slots (SCR\_InventoryMenuUI.c:395).

**Spawn rules:** spawn points are vanilla spawn points (`SCR_SpawnPoint` and everything derived from it), named by their entity name in the World Editor, for example `QM_Spawn_Main`. There is no QM spawn point prefab: mission makers keep their own prefabs and only give the point a name. (Design 1.1 planned a QM prefab with an ID; the entity name does the same without an extra prefab.)

| Situation | Behavior | Option |
| --- | --- | --- |
| First spawn | Deploy menu with role choice; only the join points are shown | `spawn.joinPoints`; empty: same as respawn |
| Respawn | Deploy menu; only the respawn points are shown | `spawn.respawnPoints`; empty: every point vanilla offers |
| Radio backpack spawn | Radio backpacks of the own group | `spawn.radioBackpack`: `off`, `group` or `faction` |
| First spawn with an ORBAT slot (M7) | At the squad's spawn point | `sources.spawn` set to `muster` |
| Role changes during the mission | Arsenal, locker and whitelist follow the new role at once; equipment stays |  |

- The client hides points the player may not use (`IsSpawnPointVisibleForPlayer`, SCR\_SpawnPoint.c:109, read by the deploy menu and the map); the server refuses them (`CanReserveFor_S`, line 195, called by SCR\_SpawnPointSpawnHandlerComponent.c:73) and logs `QM_Spawn_Refused`, so a forged request fails as well.
- An entry ending in `*` matches a prefix, for example `QM_Spawn_North_*`. A list only restricts factions that have at least one listed point, so no faction is left without a spawn. Listed names that match no point in the world are logged at start.
- Vanilla has no general first-spawn flag (only Conflict's `SCR_CampaignNetworkComponent`), so QM records who has spawned since the server start, per identity like the role lock (`OnPlayerSpawnFinalize_S`, SCR\_BaseGameMode.c:1467). The rules reach the owner through an RplProp on the player controller; an open deploy menu re-checks its list when they arrive. Clients know the entity names of world-placed points (tested 3 December 2026).
- Radio backpack spawns (`SCR_PlayerRadioSpawnPoint`, carrier from `GetPlayerID`) follow `spawn.radioBackpack`; deployed radios, player spawn points and radio vehicles keep their vanilla rules.
- Without spawn entries, QM changes nothing about spawning.

**Restart:** role choice, role lock and cooldowns last until the server restarts. Slot assignments and reservations are rebuilt from the slot list.

## Groups and radio

Vanilla already tunes a player's radio to the group frequency on spawn: `SCR_GroupsManagerComponent` registers `TunePlayersFrequency` on OnPlayerSpawned when `m_bTunePlayersRadioToGroupFrequency` is set (SCR\_GroupsManagerComponent.c:25, 1692, 1761). The attribute defaults to on, and no vanilla prefab turns it off. QM does not repeat that.

- **Retune:** vanilla only tunes at spawn. A QM base kit or locker loadout can replace the radio, and a living player can change group. With `radio.retuneAfterLoadout` QM puts every channel back on the group's frequencies, as many as the group lists and the radio has, after every applied kit or loadout and after every group change, whoever owns the groups (vanilla, a group mod or QM). As built: about one second after a kit or loadout (the new radio is registered by then) and on SCR\_AIGroup.GetOnPlayerAdded; the group comes from that event, because the player controller stores the new group ID only afterwards (SCR\_PlayerControllerGroupComponent.c:953, 958). A vanilla group has one frequency; a frequency outside the radio's range is skipped (QM\_Radio\_OutOfRange).
- **Predefined groups (M6, next feature release):** with `sources.groups` set to `qm`, QM creates the groups from groups.json at game start (`SCR_GroupsManagerComponent.CreateNewPlayableGroup`): name and description as preset text, size, frequencies and access list. Players join through the vanilla group menu; restricted groups refuse players who are not on the list, in the menu and on the server. The group API is checked in the paks before the groups are built.
- **Group mods:** with a mod such as GTG Groups and Radios, `sources.groups` stays `vanilla`. The group mod owns groups and frequencies; QM only retunes. QM\_CompatGuard warns if both would own the groups.

## Arsenal whitelist

Disallowed items are hidden in every arsenal crate and blocked on the server; a “locked” display (greyed out instead of hidden) was dropped on 4 December 2026: the hiding and the category filter make crates easier to use and faster to open, which matters on consoles. Hiding starts from `SCR_InventoryStorageBaseUI.GetAllItems()` and its override in SCR\_InventoryOpenedStorageArsenalUI; both take their prefabs from SCR\_ArsenalComponent.GetAvailablePrefabs, where QM drops hidden prefabs before any preview or slot exists (built in M4, see Crate hiding and category filter).

**Rule model:**

1. Each role points to a profile with the groups primary, secondary, ammo, attachments, clothing, equipment, radio and tools. A role without a profile uses its faction's default profile (`factionDefaults`).
2. Each group releases categories. Items are classified by their arsenal entry (`SCR_ArsenalItem.GetItemType()` and `GetItemMode()`).
3. An `allow` list restricts a group to those prefabs, for example MG3 and MG5 instead of all MGs.
4. `deny` removes single prefabs, also from released categories.
5. `max` limits how many of one prefab a player may carry, for example two AT rockets. The take check and the inventory guard count what the player already has.
6. Ammo is derived: magazines whose `BaseMagazineWell` fits a muzzle of an allowed weapon. The MG role sees belts, no rifle magazines. The magazine wells are read from the prefab sources, because `GetMagazineWell()` only works on spawned entities.
7. Items without an arsenal entry, common for mod content, follow `unclassified` in whitelist.json (default: deny) and can be added by prefab. Vanilla arsenal crates already refuse items without a catalog entry on take, so this switch matters for locker loadouts, captures and the admin catalog.

**Enforcement:**

| Path | Solution |
| --- | --- |
| Taking from an arsenal crate | Server: role check in a modded `SCR_ResourcePlayerControllerInventoryComponent.RpcAsk_ArsenalRequestItem_` before calling `super`; all five take paths of the inventory menu end in this RPC (verified in Gate 1). `ValidateItemRequest` is only the engine's distance check and cannot be hooked. Client: filter in the arsenal view |
| Vanilla save and load loadout, respawn with a saved loadout | Built in M4 (4 December 2026). A saved arsenal loadout is only used from the deploy menu (SCR\_PlayerArsenalLoadout); while the faction has QM roles, QM hides and refuses vanilla loadouts there, so the vanilla "Save loadout" crate action (SCR\_SaveArsenalLoadoutAction.c:16) is hidden too and the locker takes its place. After every spawn the server checks once what the character carries (QM\_InventoryGuard.SweepAfterSpawn, 500 ms after OnPlayerSpawnFinalize\_S) and removes what the role may not have, the surplus over max included; this covers vanilla and saved loadouts of factions without QM roles and gear other mods hand out at spawn. QM's own base kits and locker loadouts are exempt, so with QM roles the check is skipped |
| Loadouts of the QM locker | Shown by role (locker.showLoadouts) and checked again on take; role IDs unknown to the role catalog become admin warnings at server start |
| Picking up from the ground, from the dead, from vehicles | Free by default, so a rifleman can take over a fallen gunner's MG. With `arsenal.guardPickups` on, the inventory guard checks these items too |
| Items of another faction | Allowed by default. `arsenal.enemyWeapons` and `arsenal.enemyClothing` set to `block` deny them for every role in the rule model (take check, crate hiding) and let the inventory guard remove them from any source, loot included (built and tested in M4, 4 December 2026). An item counts as enemy when the player's own faction catalog does not list it (`extraItems` included) and the catalog of a faction hostile to the player's does (`Faction.IsFactionEnemy`, generated/Faction/Faction.c:18); items in no catalog, or only in neutral or friendly factions' catalogs, stay allowed, so mod content is not blocked by mistake. Weapons are rifle, mg, sniper, launcher, pistol and ammo (ammo by the same catalog test, so 5.45 mm and VOG-25 count as Soviet); clothing is uniform, vest and helmet. Grenades, explosives, medical items and backpacks stay free. An `allow` in the role profile that names the prefab wins; the Game Master is exempt |
| Loadout editor mods (Bacon Loadout Editor, WCS Loadout Editor) | They spawn items past the arsenal, so the take check never sees them. The inventory guard checks on the server every item newly spawned into a player's inventory, whatever spawned it (tested with Bacon Loadout Editor on 4 December 2026). Bacon's saved loadouts still need a test on a server with a backend: the dev server has no Identity IDs, so Bacon refuses them there |
| Removed items | Whenever the server removes an item, the player gets a notification that names it (`QM_Arsenal_Removed`). Notices that arrive while a menu is open (inventory, loadout editor) wait until every menu is closed and are shown as one hint with at most four names, the rest counted ("… and 13 more"). Parts that arrive with their weapon (fixed magazines such as a shotgun's tube, the attachments of a weapon spawned as a whole) belong to it and are never checked on their own |
| Game Master | Exempt |

**Inventory guard (built and tested in M4, 4 December 2026):**

- **Hook:** a modded `SCR_InventoryStorageManagerComponent.OnItemAdded` (:531) on the server, for player characters only. It fires for crate takes and for Bacon Loadout Editor alike.
- **New or known:** `InventoryItemComponent` is an engine class and cannot be modded, so an item has no spawn time. Instead an item becomes known once it leaves a scripted inventory (characters alive or dead, vehicles) through `ScriptedInventoryStorageManagerComponent.OnItemRemoved` (:19); arsenal crates are excluded, so their items stay new. Known items are picked up freely unless `arsenal.guardPickups` is on. The guard keeps the entity next to its RplId, because the engine hands a deleted item's RplId to a new item.
- **Known gap:** items a mission or a GM placed on the ground never left an inventory and count as new, so picking them up is checked.
- **Exempt:** QM's own loadouts (locker, base kit) for 3 s after they are applied, the Game Master, identity items.
- **Removal:** one frame later with `TryDeleteItem`, else `RplComponent.DeleteRplEntity`, as the vanilla refund does (SCR\_ResourcePlayerControllerInventoryComponent.c:684). The log line `QM_Guard_Removed` names player, prefab, category, source (crate, another mod, pickup) and reason.
- **JSON files:** optional objects are checked with `DoesObjectExist` before `StartObject`, because `JsonLoadContext` skips missing objects by default (LoadContainerContext.c:18–23) and a missing section would shift everything read after it.

**Crate hiding and category filter (built and tested in M4, 4 December 2026):**

- **Rules reach the owner at spawn.** With every spawn the server sends the player's profile (`SCR_PlayerController` RplProp `m_sQM_ItemRules`, set in `QM_SpawnService.Publish`). The owner evaluates its whole item database once with the same rule model as the server (`QM_RuleEngine.Evaluate`) and keeps an allowed set: 1,630 items in 8 ms on the dev client. Opening a crate is then a lookup, which matters most on consoles.
- **Hidden before anything is built.** Both crate views take their prefabs from `SCR_ArsenalComponent.GetAvailablePrefabs` (SCR\_InventoryStorageBaseUI.c:1481, SCR\_InventoryOpenedStorageArsenalUI.c:22) and then build one preview entity and one slot per prefab. QM marks the view while it lists, and the modded `GetAvailablePrefabs` drops hidden prefabs only then; the server and the arsenal storage manager (SCR\_ArsenalInventoryStorageManagerComponent.c:129, 147) still get the full list. A restricted role's crate builds fewer slots and opens faster (MG gunner: 170 of 381 items).
- **Other arsenal menus and weapon racks (1.9.1, Ben, 10 December 2026).** Mods with their own arsenal menu (Bacon Loadout Editor) read the vanilla `SCR_ArsenalComponent.GetFilteredArsenalItems` directly. On the client QM filters that method too, by the same precomputed allowed set (QM\_ClientRules, built once when the rules arrive, so a menu open costs one set lookup per item); calls made from inside `GetAvailablePrefabs` are left alone, so the crate keeps its own path above and its storage its full list. Not filtered: a player before the rules arrived, the server, and the Game Master only with arsenal.gmSeesAll. On the server only weapon racks (`SCR_ArsenalDisplayComponent`, which fill their slots every 4 s on the server, SCR\_ArsenalDisplayComponent.c:77 and the refresh in EOnInit) leave out what the arsenal browser switched off for everyone; a rack slot that holds such an item counts as invalid and is refilled with another item at the next refresh. Taking is still decided by the server (take check, inventory guard).
- **Game Masters and the item rules (1.9.1, Ben, 10 December 2026).** By default a Game Master follows the rules of their role like every player: crates, other arsenal menus, the take check and the inventory guard (QM\_RuleEngine.IsArsenalExempt). A title notice alone misled when an admin tested a role. `arsenal.gmSeesAll` (quartermaster.json and the settings page, off by default) brings back the old behaviour: the Game Master sees and takes everything, and the yellow popup says so. The client rules carry the flag as header field 8.
- **Weapon rack shows a role (1.9.1, Ben, 10 December 2026).** Game Master entity attribute "QM: rack shows" (QM\_RackRoleEditorAttribute, server attribute, gm.rights settings) on any entity with SCR\_ArsenalDisplayComponent: "Everything" or one role of the role slot table. With a role the rack's list (QM\_ArsenalTiming.FilterRack) keeps only what that role may take in the rack's faction (QM\_RuleEngine.ProfileOfRole: the role's whitelist profile, else the faction default), and GetSlotValid drops occupied slots that no longer fit at the next 4 s refresh; a rack with nothing left is cleared, because vanilla RefreshArsenal returns early on an empty list. The vanilla rack attributes come first: faction (SCR\_ArsenalFactionEditorAttribute) and weapon types (SCR\_ArsenalWeaponRackWeaponsEditorAttribute, SCR\_EArsenalItemType), so faction, type and role combine ("BWAR, rifles, marksman"). Results are cached per role and faction until the rule context changes. Session only, as racks have no stable ID. Picking single items per rack (up to X, through the arsenal browser with the rack as target) is kept for later (Ben).
- **Only with `arsenal.guard` `remove`**, never for the Game Master (local editor manager, `IsLimited`, SCR\_EditorManagerEntity.c:539, 841). The server check stays: a forged take is still refused.
- **Category filter:** one key steps through All, Rifles, Machine guns, Sniper rifles, Launchers, Pistols, Ammunition, Grenades, Medical, Attachments, Clothing and Equipment. A weapon group also shows the magazines whose well fits its weapons. Groups with nothing in the open crates are skipped; the filter acts at the same point as hiding, so a filtered crate builds only its few slots, and it resets when the inventory opens.
- **Text search and category bar (M6, Ben, 8 December 2026, after WCS\_LoadoutEditor):** a search field above the crate's item list hides, while the player types, every item whose name does not match; a bar lists every category the player can see in the open crates (empty ones left out), and a click jumps to that category. Ctrl+F and gamepad L3 move the highlight through the same bar, so key and mouse show the same state. Both act on the client only, at the same point as hiding (SCR\_ArsenalComponent.GetAvailablePrefabs); the server's take check stays. Built on 9 December 2026 for 1.9.1 and tested on PC: the field is the vanilla search box (WLib\_EditBoxSearch, as in the Game Master content browser) in the crate view's empty titleLayout; the view rebuilds 300 ms after the last key (0–2 ms per rebuild), Enter applies at once and ends typing, because vanilla locks the other widgets while an edit box is in write mode. While typing, the edit box keeps Ctrl+F from the inventory, so Enter comes first. Names come from the prefab (InventoryItemComponent › Attributes › ItemDisplayName › Name), translated into the game language and cached per prefab. The bar is a column of vanilla text buttons left of the crate, as wide as the longest name in the game language; the crate view clips what lies outside it, so the column hangs in the inventory menu's root and is placed by the view's screen position. Both are additions to the vanilla layout; arsenal view mods that replace the crate view (WCS\_LoadoutEditor) get neither. Still open: the console keyboard and gamepad focus on the buttons, in the first unlisted 1.9.1 build. Order in M6: after role icons, before the locker menu
- **Key:** input action `QM_ArsenalFilterNext` in `InventoryContext`, added by an override of `Configs/System/chimeraInputCommon.conf` (`ActionRefs +{…}`, the way ACE, Bacon and CERTII add theirs). Keyboard Ctrl+F (F alone equips; QM blocks equipping while Ctrl is held), gamepad left stick click, which the inventory leaves free. The navigation bar shows a QM button ("Filter" or "Filter: Machine guns") while a crate is open; QM appends it in `SCR_NavigationBarUI.FillFromConfig` (:115), so no config override is needed. The crate title shows the active group.
- **Bacon's menu** builds its list on the client from GetFilteredArsenalItems each time it opens, so the filter above covers it; no compat add-on (QM\_BaconCompat dropped, Ben, 10 December 2026).

**Item database:** at server start, and on every client, QM scans the arsenal catalogs of all loaded mods per faction and classifies every item. `arsenal.adminCatalog` adds prefabs that no catalog lists. The database is built at runtime, never as a static table.

## Loadout locker and cost modes

The locker is a QM prefab (crate or rack) with an `ActionsManagerComponent`, an `RplComponent` and, from M6, a `QM_LockerComponent` that holds the faction and the roles it serves (below). A locker offers the loadouts of the player's faction, those of the player's own role first (from 1.9.0: a player most often takes the own kit again, and other roles' kits no longer push it out of the slots), then the rest in file order, filtered by role (from 1.9.0): a loadout lists its roles in `roles` (a capture fills in the capturer's role; none = open to all). A player sees open loadouts and those of the own role; another role's loadout only with `locker.showLoadouts` `all` or, for a player without a QM role, `locker.rolelessSeeAll`; the Game Master sees all. Display and take use the same server list (`QM_LockerService.GetOffer`), so the client needs no role data. With `locker.takeAssignsRole`, taking another role's loadout gives the player the first of its roles that `QM_CanTakeRole` allows (limit, role lock), refused before payment otherwise; after the apply the server assigns the role slot like a deploy menu request (`Rpc_RequestLoadout_S`, SCR\_PlayerLoadoutComponent.c:255–285), then lock, labels and item rules follow. A locked player does not see other roles' loadouts; full roles stay visible and are refused on take, so slot numbers do not shift. From 1.9.0 the Game Master can place it ("Quartermaster locker" in the content browser): QM appends the editable prefab after the vanilla registries of the Game Master mode at runtime, without overriding a vanilla config, so the prefab index is the same on server and client (SCR\_PlacingEditorComponent.c:43, :423). From M6 the Game Master restricts it through attributes.

- **Standard (from M2):** up to 12 slot actions in the action menu, named at runtime after the offered loadouts. Actions the player may not use are hidden; on cooldown the action shows the remaining time. Taking and capturing need a one-second hold, as the vanilla “Save loadout” action does, so nobody swaps or overwrites gear by accident; the hold works the same with a controller. Players see “Take loadout: \<name>”, admins “Capture loadout” and “Save as base kit: \<role>”; the word “Save” otherwise stays with the vanilla arsenal action “Save loadout” (respawn loadout), so the two are not confused.
- **Optional menu (M6):** when the admin turns on `locker.menu`, one action, "Open locker", replaces the slot take actions and opens a menu (a vanilla configurable dialog, QM\_LockerDialog) with one offered loadout at a time: name, cost, a 3D figure dressed as in SCR\_LoadoutPreviewComponent, and the items grouped like the arsenal filter, in two columns. MenuTabLeft/MenuTabRight (Q/E, bumpers) page, DialogConfirm takes, MenuBack closes. The server sends the item list and an appearance string (character, clothing, weapons, attachments) for the loadout on screen only, and checks reach (5 m), life, faction, roles, cooldown and cost again on take. Pouches fixed to clothing (cloth nodes) are not listed, their contents are. The action menu stays the default, because it needs no extra screen; the menu works with a controller in two steps (open, take). Built in M6 and tested with vanilla US roles and the Bundeswehr mod (BWAR, COE2 Arland) on 9 December 2026.
- **Capture:** “Save loadout in QM” writes the player's gear with `SCR_PlayerArsenalLoadout.ReadLoadoutString` into loadouts.json; “Save as base kit: \<role>” writes it into `baseKits` of the player's role for the player's faction. “Overwrite loadout: \<name> (\<id>)” and “Delete loadout: \<name> (\<id>)” act on the loadout the admin last took or captured (take, adjust at the arsenal, overwrite; two actions instead of one per slot); after any change to loadouts.json the server pushes a fresh offer to every player, so slot numbers stay right. From 1.9.0 the capture asks for the name in a text field (QM\_CaptureDialog: a vanilla configurable dialog with WLib\_EditBox.layout; it suggests the role name, else the soldier type; the server trims the name to 32 characters, refuses an empty one and ignores a repeated request within 2 s), and a capture the locker cannot offer because the slots are full tells the player and logs QM\_Capture\_NotOffered. Who may do this is set by `capture.allowed`.
- **Loadout management (M6, planned for 1.9.1; Ben, 9 December 2026):** with `locker.menu` on, whoever may capture (`capture.allowed`) gets an admin view in the locker menu that lists every loadout of the faction, not only the offered ones. The admin moves a loadout up or down (the file order, which decides what the action slots show), switches it active or inactive (new field `active` in loadouts.json, default true; an inactive loadout is never offered, as with roles), renames it (the capture name dialog) or deletes it. Each change goes to the server, which checks the right again, writes loadouts.json and pushes a fresh offer to every player, so no restart is needed. Controller: the shoulder buttons page as in the player view, a second button row holds Up, Down, Active, Rename and Delete. Why: a server with many kits (13 roles, several kits each) fills the 12 slots, sorting loadouts.json by hand needs a restart, and the capture warning `QM_Capture_NotOffered` needs a place to act on.

**Settings per locker (M6):** `QM_LockerComponent` holds a faction key and a list of role IDs; both empty means the locker serves everyone, as before. A faction set: players of other factions get no offer, and the take is refused on the server. Roles set: only loadouts for at least one of them are offered, open loadouts included only when no roles are set, so a “medic locker” offers medic loadouts only; `showLoadouts` and `rolelessSeeAll` apply on top. Capture, base kit, overwrite and delete only appear at a locker that serves the player. A player who gets nothing sees a greyed-out “Locker of another faction” or “Only for other roles”, which names neither, so it gives nothing away when factions play against each other.

- **Offer per locker:** the server replicates a short state key per locker (`faction|role1,role2`); the client caches one offer per key and asks with the locker's RplId, so lockers with equal settings share one answer.
- **GM attributes:** “Locker faction” (the scenario's factions from `FactionManager.GetFactionsList`, plus “All factions”) and “Offered roles” (the distinct roles of the replicated role slot table, in table order, so server and client build the same list). QM appends them in a modded `SCR_AttributesManagerEditorComponent` (`EOnEditorInit`, `EOnEditorInitServer`, SCR\_AttributesManagerEditorComponent.c:983, :1003) to the edit mode's attribute list, at the end on every machine, so the indices match (:160, :347); no vanilla config is overridden. `gm.rights` `editLocker` is checked on write. To do for the next feature release (Ben, 10 December 2026, screenshot from the group server with many faction mods): with more than three factions the buttons of “Locker faction” overlap and long names (“Middle Eastern Armed Forces of the Russian Federation”, “Rogue (Enemy to all…)”) run into each other; two factions named “Bundeswehr” and “Civilian”/“Civilians” cannot be told apart. Fix: offer only playable factions plus the factions that already have roles in roles.json, and show the choice as a drop-down list like “Radio for every role” on the setup page once it has more than four entries; names that occur twice get their faction key appended.
- **Persistence:** vanilla persistence has no runtime rule or serializer registration, so QM keeps `$profile:Quartermaster/lockers.json`, keyed by the locker's persistence ID (`PersistenceSystem.GetId`; a GM-placed locker is tracked with `StartTracking` on its first change). It is written 2 s after a change. When the persistence system becomes active with loaded data, the stored settings are applied, again after 60 s for late lockers, and entries without a locker are pruned; a new playthrough clears the file. A dedicated server saves on shutdown and continues with `-loadSessionSave`. Other persistence mods use `QM_Api.GetLockerState` and `SetLockerState`.
- **Cooldown display:** the take actions stay performable during the cooldown and count the seconds down in their name. The vanilla action menu redraws only when the selected action's state or a name changes (SCR\_ActionMenuInteractionDisplay, `CompareNewDateWithOld`), so a disabled action that turns enabled while the player looks at it kept the crossed-out key.

Applying a loadout: vanilla `SCR_PlayerArsenalLoadout.ApplyLoadoutString` works slot by slot: items with the same prefab stay, different ones are replaced, and items in slots the loadout does not list are deleted. Old gear is fully replaced without a naked step, and items in the old backpack or vest are deleted, not dropped. QM adds what vanilla leaves out:

- Faction check before applying, as vanilla does in `OnLoadoutSpawned`.
- Character prefab check: storages are matched by class name plus the GUID of the prefab that defines them, so a loadout captured on another character prefab can fail halfway. Each loadout stores its `characterPrefab`, and QM only applies it to compatible characters.
- Storage list: reading and applying only handle the storage types in `SCR_PlayerArsenalLoadout.ARSENALLOADOUT_COMPONENTS_TO_CHECK`, which only `SCR_ArsenalManagerComponent` fills. QM fills it itself when no arsenal manager runs.
- Role labels: the string carries the character labels of the captured character, such as `ROLE_MEDIC`. QM resets them from the player's role after applying, so a captured loadout never grants another role's perks.

QM does not call ApplyLoadoutString itself but `QM_LoadoutWriter`, which rebuilds the same steps from public calls with two changes found in the M2 test: items the loadout does not list are removed before anything is added (vanilla removes them last, so a heavy rocket backpack blocked a grenadier vest), and a failed step names its slot. The current gear is saved first and put back if a step fails, so nobody is left half dressed. The result is compared with the target state and mismatches are logged.

**Cost modes:**

| Mode | Behavior |
| --- | --- |
| Auto (default) | Conflict detected (`SCR_GameModeCampaign`): like Conflict; otherwise like Free |
| Free | Always free |
| Conflict | Vanilla supply cost, taken from the stock of the Conflict base the locker stands in (inside its radius, owned by the player's faction), the same stock its arsenals use. Outside such a base the loadout is refused. QM computes it from the loadout string before applying (`SCR_PlayerArsenalLoadout.ComputeSuppliesCost`), because `GetCharacterLoadoutSupplyCost` only works on an equipped character |
| Supplies | Vanilla calculation in any scenario with supplies, for example GM missions with supply crates. The locker carries its own supply consumer and generator like a vanilla arsenal (Consumer\_Arsenal.conf and Generator\_Arsenal.conf, range 185 m) and pays from the containers in that range, a Conflict base depot included. The locker has no faction, so QM walks the containers itself and skips those a player could not use at vanilla supplies (SCR\_ResourceComponent.CanBeUsedByCharacter): another faction's stock, except a harbor. Refunds go back into the same kind of containers |
| Fixed | Fixed price per loadout (cost in loadouts.json, 0 = free), taken like Supplies from the containers in range of the locker |

1.9.0 ships Auto and Free (Auto already charges the Conflict cost); Supplies and Fixed follow in M6. Conflict, Supplies and Fixed are free when the scenario has supplies turned off (SCR\_ResourceSystemHelper.IsGlobalResourceTypeEnabled), as vanilla arsenals are. If the stock is too small, the loadout is refused with a notification, and the log names the containers in range with their stock. A cooldown (default 60 seconds) limits loadouts per player against spam and gear duplication.

## Code review, 11 December 2026

QM holds together: the frame (server decides, providers and `QM_Api`, named log steps, about 45 self-test cases) stays, two subsystems are rebuilt in the next feature release. Scope: all 24,434 script lines (Arsenal 6,386, Core 5,969, Locker 5,307, Roles 3,538, Modded 2,409, rest 825); the large dialog classes and spawn points, faces and quick slots were not read line by line, `QM_Muster` has no code yet.

| Area | Verdict | Finding |
| --- | --- | --- |
| Loadout storage | Rewrite | The vanilla loadout string is bound to slot numbers and prefab GUIDs; mod clothing slots (GRS, SHS, FORTEX) shift by soldier prefab and mod order. The string also feeds base kits (`QM_BaseKitEntry.m_sData`), costs (`QM_CostService.ComputeCost`), preview, quick slots and self-tests. |
| Item rule resolution | Rewrite | Three files fold into the profiles at load (whitelist.json, arsenal.json, quartermaster.json) plus catalogs, extra items and `unclassified`. A deny on any parent prefab wins (`QM_RuleEngine.c:121`), while the arsenal browser shows the item's own rule only (`QM_ArsenalBrowser.c:567`). "On for everyone" never reaches players without a profile. |
| Network payloads | Touch | 20 RPCs carry hand-made text formats (`;`, `~`, `\t`, versions by field count). One shared encoder and decoder, introduced where code is touched anyway. |
| Settings | Touch | Each key lives in 5 to 7 places (field, read, write, get, set, UI, log summary). With the options page redesign: one descriptor list per setting, built at runtime (no static table). |
| Dialog classes | Touch | Locker, role manager and arsenal browser dialogs exceed 1,000 lines each; split with the options page redesign. |
| Locker offer | Touch | Takes address the offer by slot number; the menu also checks the loadout name, the action menu does not. Low risk (`PushOffers` resends on every change). |
| Hard rules | Keep | No static tables (rule 3), every override of a modded vanilla class calls `super` (rule 8), one `TODO(verify-api)` left (`QM_ItemDatabase.c:398`), every `Substring` cuts short pieces only (rule 11). |

Found outside QM: the GRS catalog (`GRS_Vests.conf`) types all GRS plate carriers in Coyote (Stranddhogg, AVS, PFM, JPC-R, JPC2, PC GEN III) as `VEST_AND_WAIST`, though they wear in `LoadoutArmoredVestSlotArea`; Bacon therefore lists them among vests. The Anizay scenario pushes the PC client over the script init budget with or without QM (QM uses 232 of 4,557 functions and types, measured 11 December 2026).

## Next feature release: loadout format v2 and rule resolution

The hotfix (clothing by area type, start check for missing items, guard sweep fix) is built and tested and ships together with this release, not alone (Ben, 11 December 2026).

1. **Loadout format v2.** One `QM_LoadoutModel` replaces the text parsing: clothing by area type, storages by class, faction only on the loadout, lenient apply with a `strict` option. v1 loadouts are converted on load and kept. The model still writes a vanilla string where vanilla needs one (supply cost, other mods).
2. **One rule resolution.** One function gives each item its effective rule; the nearest rule in the prefab lineage wins, so allowing an item releases it from denies on its parents. The rule engine, arsenal browser, crate filter, Bacon list and inventory guard all ask only this function.
3. **Base kit toggles.** Buttons Map, Compass and Radio (yellow on, grey off). Map and compass are the vanilla items, radio is the one the admin picks; on also allows the item in arsenal.json over a deny there.
4. **Base kit without roles.** Setting `kits.withoutRoles` ("Base kit without roles"): defaults to on with `roles.enabled` off, greyed out with roles on; the base kit toggles sit below it. A spawn without a QM role then runs `QM_BaseKit.Apply` without a role plus the all-roles `baseKitItems`.
5. **Faction picker for styles.** QM lists every faction of the modset, also those not in the mission, so a playable faction can take another faction's uniform set (for example the BWAR Tropentarn set on the US side).
6. **Locker offer by ID.** The action menu take checks the loadout ID like the menu does.

### Built, 11 December 2026

Points 1 to 5 are built and pass the self-test (48 cases); point 6 waits for Ben's decision. Init cost after the build: 74 files, 185 classes, 939 K static memory, 240 of 4,557 functions and types (stage 1: 232).

| Point | How it is built |
| --- | --- |
| Loadout format v2 | `QM_LoadoutModel` (node: prefab, slot, clothing area; storage: class, index, nodes). loadouts.json and `baseKits` in roles.json hold a `gear` object; `data` (the vanilla string) is converted on load and kept for one release, so a server can go back to 1.9.6. Capture still runs through vanilla `ReadLoadoutString` and converts. Cost sums the catalog supply cost per item as `SCR_PlayerArsenalLoadout.ComputeSuppliesCost` does (`SCR_PlayerArsenalLoadout.c:594-620`); the self-test checks it equals vanilla. Locker preview and figure read the model. |
| Lenient apply | Default (Ben, 11 December 2026): an item that cannot be put on (prefab not loaded, no room) is skipped with its subtree, named in `QM_Locker_Applied` ("skipped N") and counted in a player notice (`QM_Locker_Skipped`). `locker.strictApply` ("Strict loadouts", default off) restores all or nothing with the old gear back. Base kits follow the same setting. The target/actual check leaves skipped items out. |
| One rule resolution | `QM_RuleEngine.ResolveLineage`: the first prefab in the lineage named by an allow or deny decides, allow wins on the same level. Profiles, players without a profile ("on for everyone" now reaches them, `m_NoProfileAllow`), browser state, crate filter, derived ammunition and the guard use it; "Why is this off?" names the deciding parent. |
| Base kit toggles | `kits.map`, `kits.compass`, `kits.radio` (default on), one vanilla multi-select button box on the settings page (as `SCR_ArsenalEnabledTypesEditorAttribute`, flags 1, 2, 4). Off: the automatic kit drops the item; radio off also drops radios from `baseKitItems`. Switching on writes every catalogued map or compass (`SCR_MapGadgetComponent`, `SCR_CompassComponent`) or the setup radio as on for everyone into arsenal.json. |
| Base kit without roles | `kits.withoutRoles` (default on), a class of its own so `roles.enabled` greys it out (`SetAttributeEnabled` matches the exact class, `SCR_AttributesManagerEditorComponent.c:744`). Hook: `QM_BaseGameMode.OnPlayerSpawnFinalize_S`; skipped for QM role slots and possessed characters (as `SCR_BaseGameMode.c:1479`). |
| Faction picker for styles | The camouflage question lists the faction's own sets, then the sets of every mission faction and every faction of the editor faction manager (sorted keys), as "KEY: set"; values "KEY |
| Locker offer by ID | Open: the action menu take runs in `ScriptedUserAction.PerformAction` on the server with the slot index only; checking the ID needs an extra RPC. Risk stays low because `PushOffers` resends the offer on every change. |

Open question: `kits.withoutRoles` defaults to on, so a server that runs with roles off gets the base kit instead of the scenario's gear after the update.

After this release: "Repair loadout" on top of the model, then the options page redesign (settings descriptors, dialog split).

Also after 1.9.7 (Ben, 11 December 2026): check the server log error "'SCR\_BaseResupplySupportStationComponent' needs a entity catalog manager!" (2 per start on Conflict Arland). It comes and goes between runs, also with FORTEX Framework alone and without QM, and is not linked to the SCR\_EntityCatalog attribute fix. Find out whether it is a start-order race in vanilla or caused by a mod, and whether QM plays a part.

### As built for 1.9.7 (11 December 2026)

Stage 1 and stage 2 ship together in 1.9.7. The self-test passes all cases; Ben tested every point below on the Fsch server.

| Area | As built | Evidence |
| --- | --- | --- |
| Loadout format | `gear` object in loadouts.json and roles.json, `data` string kept for one release; lenient apply skips missing items, `locker.strictApply` restores all-or-nothing | self-test model round trip; US loadout on a USSR soldier 63/63 items |
| Mod clothing slots | clothing goes to a free slot of its area type when the saved number does not fit | `QM_Locker_Applied` "moved: …" |
| Rule resolution | nearest rule along the prefab lineage wins; browser, crates, racks, guard share it | self-test inherited allow |
| Check after apply | up to as many extra items as were skipped count as expected (a container's default content in their place) | Fsch PrSchütze, GRS admin pouch |
| Take actions | the action sends name and ID of the loadout the player saw; `QM_LockerService.OfferMatches` refuses a changed slot | self-test `QM_SelfTest_TakeCheck` |
| Base kit | `kits.withoutRoles`, `kits.map`, `kits.compass`, `kits.radio` | self-test kit toggles |
| Uniforms | `camo.override` + `camo.sets` in quartermaster.json, replicated as one line on the loadout manager; `QM_Camo.Map` applied in `SCR_FactionPlayerLoadout.GetLoadoutResource` (no role) and in the role slot table (roles); roles.json is no longer rewritten | self-test camo override; Ben 11 December |
| Setup page | two dropdowns per faction (uniform faction, set); the set list refills live through a modded `SCR_DropdownEditorAttributeUIComponent`; the override row greys the camo rows | Ben 11 December |
| Deploy preview | with roles off and `kits.withoutRoles` on, the preview strips the soldier to base clothing (`QM_BaseKit.StripPreview`) | Ben 11 December |

**Performance, measured with the Fsch modset (self-test `QM_SelfTest_SetupTiming`, `QM_SelfTest_ApplyTiming`):**

- Setup page data for 6 factions: 14 ms. Reloading the QM files: 50 ms with 17 loadouts, 106 ms with 100; it grows with the number of loadouts. "Save and close" therefore reloads files only when roles or radio changed; a uniform change applies in memory and does not resend the extra items to the clients.
- Applying the biggest loadout (191 items): 54 ms the first time (prefabs load), 32 ms after that; vanilla's `SCR_PlayerArsenalLoadout.ApplyLoadoutString` takes 39 ms for the same gear. The cost is the engine spawning the items, not QM.
- `QM_Config_Reloaded` and `QM_Config_Applied` log their time in ms.

**Outside QM, found while testing:** Russian Armed Forces Core lists three soldiers in its USSR character catalog that do not exist (`Character_MA-VMF`, `Character_Sailor_Armed`, `Character_Sailor_Unarmed`), which throws in the Game Master content browser; the author gives no contact. The GRS catalog files plate carriers such as GRS\_Stranddhogg as `VEST_AND_WAIST`, so Bacon lists them under vests.

## QM Muster

**Layer 1 as built (22 December 2026):** `QM_MusterGroups` registers as groups provider `muster`; QM Core reaches groups only through `QM_GroupProvider` (sources.groups, default `vanilla`). At game start, after the vanilla predefined groups exist (SCR\_BaseGameMode.c:824-825 invokes OnGameStart, SCR\_GroupsManagerComponent.c:1771 creates them there), it reads `$profile:Quartermaster/groups.json` and builds each group with CreateNewPlayableGroup (:1252), set up as SCR\_GroupPreset.SetupGroup does (SCR\_GroupPreset.c:41-53), kept when empty (SetCanDeleteIfNoPlayer false, as :256). replaceVanillaGroups removes the scenario's empty groups of the same factions (DeleteGroupDelayed :721); allowPlayerGroups false calls SetNewGroupsAllowed(false) (:295). Access: the server's join check CanPlayerJoinGroup (SCR\_PlayerControllerGroupComponent.c:136, called by RPC\_AskJoinGroup :946) asks the provider and refuses with notice QM\_Group\_NotOnList; GetFirstNotFullForFaction (:1328, used for automatic placement at :1112, :1165) skips groups with an access list. Clients keep the vanilla answer, the server decides; the menu does not grey out restricted groups yet. Frequencies: QM\_Radio asks the provider for every channel. Self-test QM\_SelfTest\_MusterGroups (in QM Muster, -qmSelfTest).

QM Muster reads a slot list from an admin-defined HTTPS URL and assigns squad, role and spawn point by Game Identity ID. It registers as provider `muster`; the admin points `sources.roles`, and if wanted `sources.groups` and `sources.spawn`, to it. The list is treated purely as data and is never executed.

**Fetching and security:**

- HTTPS only, and only domains from `muster.allowedDomains`.
- Up to 1 MB, the limit of the engine's REST interface; QM checks the size first and parses in chunks over several frames.
- A file that is too large or invalid is rejected entirely, never truncated. The last valid list stays active and the error goes to the log.
- Strict format: header line, fixed field count, allowed characters, checked ID format.
- Small blast radius: the list can only assign existing roles, squads and spawn points, and it never grants admin or GM rights. Every change goes to the log as a diff.
- Names are sanitized before display and logging, for example from formatting characters.
- Privacy: the list contains Identity IDs and names. It belongs on an own web server or an unlisted URL, not on a public paste service. The admin is responsible for protecting the source.

The list is read at start, every `muster.intervalSec` seconds and when a GM presses “Reload slot list”. On a change only role and squad assignments are updated; equipment stays.

**Behavior:**

| Situation | Default | Option |
| --- | --- | --- |
| Player without a slot | Reserve role: base kit only, everything locked in the arsenal, no locker |  |
| Empty slots | Stay empty | Free for latecomers, or free role choice |
| Role limits | Off | Maximum per role, per group or per faction |
| Slot holder missing or leaving | Slot stays reserved until they return | Free: another player switches in or the GM assigns |
| GM functions | As set in `gm.rights`; without an entry the GM may do everything | Only selected functions, or none |

**Identity:** the server reads the Game Identity ID with `SCR_PlayerIdentityUtils.GetPlayerIdentityId`, which wraps `BackendApi`. The ID is only reliable after `OnPlayerAuditSuccess`, so QM assigns slots and decides the first spawn only after that event, as the vanilla spawn logic does. On a dedicated server without backend connection the ID is empty (the vanilla name fallback only applies outside dedicated mode, SCR\_PlayerIdentityUtils.c:20); QM then keys by player name and logs it. One person can have several IDs, one per game-platform combination, so a slot accepts several. The player history records every ID with first and last visit, account name, display name, platform and previous names; QM never deletes it.

## User interface

QM uses vanilla menus wherever they exist: every player action takes at most two steps with a controller. The only own screen, the locker menu, is optional. Every screen works with mouse and keyboard and with a gamepad, and every text comes from the string table.

| Place | What the player sees |
| --- | --- |
| Deploy menu | QM roles appear as vanilla loadout entries with the faction's role icons. Full or locked roles are hidden; only allowed spawn points are shown |
| Group menu | Vanilla; predefined groups (M7) appear like any other group |
| Locker (standard) | Up to 12 action menu entries named after the offered loadouts; unusable entries are hidden, on cooldown the entry shows the remaining time |
| Locker menu (M6, optional) | Left: loadouts allowed for the role, with cost and cooldown. Right: preview as an item list grouped by primary, secondary, ammo, attachments, clothing, equipment, radio and tools. Bottom: cost line and “Take loadout”. To do for the next feature release (Ben, 10 December 2026, group server after a clean start): with no loadout saved for a role, nobody can become that role at the locker, only in the deploy menu or through the Game Master. The menu therefore also lists each role of the player's faction that has no locker loadout, as “Role: \<name>” with its base kit (captured, else the soldier prefab, plus baseKitItems) in the preview; taking it assigns the role (limits and role lock as for the deploy menu) and applies the base kit. Saved loadouts come first, as today. |
| Arsenal crates | Disallowed items are absent; a search field and a category column (click, Ctrl+F, gamepad L3) narrow the rest (from 1.9.1; 1.9.0 has the category step on Ctrl+F and L3) |
| Game Master | Locker attributes “Locker faction” and “Offered roles”; player context actions “Assign slot”, “Release slot”, “Change role”; game settings “Cost mode” and “Active roles”; action “Reload slot list”. Each one checks `gm.rights` |
| Notifications | Short vanilla hints for refusals, removed items, role changes and GM results |

## Logging, notifications and string keys

Every message has one key that serves as string key for players and as code in the log, so a log line can be matched to what a player saw.

- **Key scheme:** `QM_<Area>_<Name>`, areas `Locker`, `Role`, `Roles`, `BaseKit`, `Spawn`, `Arsenal`, `Cost`, `Group`, `Source`, `Compat`, `Muster`, `Gm`, `Capture`, `Config`, `SelfTest`. Placeholders `%1`, `%2` in the order of the parameters.
- **Log lines** are English only: `[QM][<level>][<area>] <key>: <message>`. They never contain chat or display names unsanitized.
- **Player texts** come from `translations/qm_strings.csv`.

| Key | Shown to | When |
| --- | --- | --- |
| `QM_Locker_Applied` | Player | Loadout equipped |
| `QM_Locker_Cooldown` | Player | Cooldown still running (`%1` seconds) |
| `QM_Locker_ApplyFailed`, `QM_Locker_ApplyMismatch` | Player, admin log | Applying failed and the old gear was restored; actual gear differs from the loadout |
| `QM_Cost_NotEnoughSupplies`, `QM_Cost_NoStock` | Player | Stock too small (`%1` needed, `%2` available); no stock in range |
| `QM_Capture_Saved`, `QM_Capture_NotAllowed` | Admin or GM | Loadout saved (`%1`); capture not allowed |
| `QM_BaseKit_Saved`, `QM_BaseKit_NoRole` | Admin or GM | Base kit saved for role `%1`; the player has no QM role |
| `QM_Role_Refused` | Admin log | The server refused a full or locked role |
| `QM_Role_Locked` | Admin log | Player locked to a role until the restart |
| `QM_Roles_PoolFull` | Admin log | The role pool is full; the named factions get no QM roles |
| `QM_Arsenal_Blocked` (M4) | Player | Take refused by the server |
| `QM_Arsenal_Removed` (M4) | Player | The server removed an item (`%1`) and why |
| `QM_Notice_More` (M4) | Player | End of a long item list in a notice: %1 and %2 more |
| `QM_Guard_Removed` (M4) | Admin log | The inventory guard removed an item, or would have with arsenal.guard set to log: player, prefab, category, source, reason |
| `QM_Whitelist_Loaded`, `QM_Whitelist_Invalid` (M4) | Admin log | Profiles, faction defaults and unclassified at start, plus profiles named but not defined; an unknown category or a malformed group |
| `QM_Spawn_Refused` (M3) | Admin log | The server refused a spawn point the player may not use |
| `QM_Source_Missing` | Admin log | A configured source is not registered; fallback used |
| `QM_Compat_Detected` (M4) | Admin log | A known neighbour mod is loaded, with a hint |
| `QM_Muster_Reloaded`, `QM_Muster_Rejected` (M7) | GM, admin log | Slot list loaded (`%1` slots, `%2` changes); rejected, last valid list stays |
| `QM_Gm_NotAllowed` (M6) | GM | Function not permitted by `gm.rights` |
| `QM_Config_Invalid` | Admin log | File invalid, defaults or last valid state used (`%1` file) |
| QM\_Group\_Refused (M7) | Player | Join refused: the group is restricted (%1 group) |
| `QM_Spawn_Rules` | Admin log | Spawn lists and radio backpack mode at start; unknown names in the lists as `QM_Config_Invalid` |
| `QM_Radio_Retuned`, `QM_Radio_OutOfRange` | Admin log | Radio retuned after a loadout or group change (channels and kHz); a group frequency outside the radio's range was skipped |
| `QM_QuickSlots_Saved`, `QM_QuickSlots_Failed` | Admin log | Quick bar stored with a loadout or base kit; not stored |
| `QM_Source_Registered`, `QM_Source_Selected`, `QM_Source_Duplicate` | Admin log | A provider registered; a provider other than qm is in charge; a provider ID was taken twice |

## Localization, versioning, license and repository

**Localization:** English is the default; the game picks the client language. The source is `translations/qm_strings.csv` (UTF-8, one column per game language, the 13 languages Arma Reforger offers). English is the source, German is reviewed, the others are drafts until a native speaker reviews them. At build time the CSV becomes the `.st` string table, with a small script or the Workbench tool [StringTable Importer & Merge](https://reforger.armaplatform.com/workshop/61B361DAAC593B43); the tool is not a dependency for players. Translators edit the CSV on GitHub and open a pull request.

**Versioning:** the same scheme as WCS. All add-ons share one number and are released together.

| Phase | Number | Meaning |
| --- | --- | --- |
| Development | 0.x.y | x = last finished milestone, y = fix |
| First release | 1.9.0 | First two numbers = Reforger version (major.minor), here 1.9; the last number counts QM releases on it |
| Further releases | 1.9.1, 1.9.2 … | Every QM release, features or fixes, raises the last number. Planned features name no version number, only "next feature release" or "later" (Ben, 10 December 2026), so a hotfix in between does not move them |
| Next Reforger update | for example 1.10.0 | Follows the new Reforger version, the last number starts again at 0 |

When Reforger moves to 2.0, QM follows with 2.0.0. Planned work is named by milestone (M6, M7), because its release number depends on the Reforger version and on fixes released before it. `QM_Api.VERSION` counts separately and only rises on breaking API changes.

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
├── QM_Muster/      add-on, with M7
├── QM_MCFCompat/   add-on, parked (M8)
├── translations/   qm_strings.csv
├── docs/           DESIGN.md, API.md, admin guide, example configs
├── CHANGELOG.md
├── CLAUDE.md
├── DISCLAIMER.md
├── LICENSE
└── README.md
```

- `.meta` files are committed; they carry the GUID of every resource.
- Ignored: `resourceDatabase.rdb` (Workbench rebuilds it), `ref/` (vanilla scripts copied for lookup, owned by Bohemia), `testdata/` (real Identity IDs, local server profiles), logs.
- Development runs on Ben's CachyOS machine; Workbench and Claude Code share the project folder, and Claude Code handles Git.

## Testing and acceptance criteria

A milestone is done when every criterion in its row holds on the named environment.

- **Peer Tool:** daily, in Workbench.
- **Dev server:** a local Linux dedicated server next to Workbench, with the test world “QM test (Arland)” until 1.9.0, which no longer ships it (Ben, 9 December 2026: it showed in every scenario list); since then vanilla Game Master Arland, where the self-test opens a faction as a Game Master would; later the group's server. Needed for REST, real Identity IDs, `$profile` files and the group's modset.
- **Self-test:** `-qmSelfTest` runs capture, file round trip, cost, apply and base kit cases on the server without players.
- **Test evenings:** at least four testers, short sessions from M2, regular sessions from M4.
- **Console testers:** every test evening includes at least one console player with a controller. A milestone with player-facing UI is only done when that player uses it without explanation.
- **Test builds:** consoles only load mods from the Workshop, so test builds go up as [unlisted](https://community.bistudio.com/wiki/Arma_Reforger:Publishing_Process) Workshop versions (0.x).

| Milestone | Done when |
| --- | --- |
| M1 Prototype (done, 2 December 2026) | In Peer Tool, one slot action fully replaces the gear of an equipped character, on host and client; a loadout from another character prefab applies or is refused cleanly; role labels reset; the modded take RPC refuses a forged take. Gate 1 is decided and recorded |
| M2 Locker MVP (done) | 12 slots from loadouts.json; capture writes valid JSON; faction filter and cooldown work; cost modes Auto and Free work; mismatches after applying are logged; a player joining in progress sees the right action names; a test evening with four players shows no gear duplication |
| M3 Roles and spawn rules | Roles appear in the deploy menu, also for players in a group in Conflict, and server and client show the same role per slot; all three base kit tiers work; the quick bar survives capture and apply; limits per group and per faction; role lock, also across a reconnect; only the allowed spawn points show for first spawn and respawn, and the server refuses others; radio backpack option; the radio is on the group frequency after a base kit and after a locker loadout; role and kit provider interfaces in place; a restart resets role choice, lock and cooldowns |
| M4 Arsenal whitelist | Item database built from vanilla and the group's modset; the MG profile shows no rifles and no rifle magazines; optics, bipods, radios and tools are classified; `max` and faction default profiles work; the server refuses a forged take; a disallowed item taken through a loadout editor mod (Bacon) is removed by the inventory guard and named to the player; a shotgun keeps its tube magazine; picking up stays free unless `arsenal.guardPickups` is on; with `arsenal.enemyWeapons` on "block", a US player cannot pick up a Soviet MG or its ammo, with `arsenal.enemyClothing` on "block" no Soviet uniform; the GM is exempt; item rule provider interface in place; the budget probe shows no noticeable loss of free init budget. Done on 4 December 2026 on the dev server (test world with the Bundeswehr mod and RHS); not tested: a shotgun's tube magazine, because no mod in the test or group modset has a shotgun |
| M5 Release 1.9.0 | All strings in English and German complete; README, admin guide, docs/API.md and example configs; full test on the dev server with the group's modset; the Game Master can place the locker; Workshop pages; tag v1.9.0 |
| M6 Locker 1.0 and cost modes | Locker menu with item list preview on mouse, keyboard and gamepad; cost modes Supplies and Fixed; the GM chooses the offered loadouts of a placed locker; capture rights as configured; GM-only roles; the GM can lift a role lock; QM settings page in the Game Master, saved with the vanilla "Save and close" (1.9.2); text search and a category bar in arsenal crates; role icon in the player list; loadout management in the locker menu for admins (order, active or inactive, rename, delete); reloading the QM files at runtime; the setup assistant on the QM settings page; the role manager; face choice in the locker menu; the Quartermaster arsenal with QM icon and content browser filter (QM\_CSICompat moved to the next feature release with the vehicle limits; all of these done for 1.9.1 and tested on the dev server by 10 December 2026). In 1.9.0 (8 December 2026): the cost modes, settings per locker (faction and roles instead of single loadouts), capture rights, GM-only roles, lifting the role lock and the role icon. Groups, planned for the next feature release (moved from M7, Ben, 10 December 2026): with sources.groups on qm, the groups from groups.json exist from the start with their frequencies and stay when empty; with GTG Groups and Radios loaded and sources.groups on vanilla, QM does not touch groups; a player not on a group's list (Identity UUIDs) cannot join it, neither in the menu nor by a forged request; with allowPlayerGroups off nobody creates own groups; the radio follows a group change; group provider interface in place |
| M7 QM Muster and groups | Fetch only from allowed HTTPS domains; invalid or oversized lists are rejected and the last valid list stays; a 1 MB list parses without a noticeable hitch; several IDs per slot; reserve role; reserved slots; history updated, never deleted; spawn provider interface in place (the groups moved to M6, next feature release) |
| M8 QM MCF-Compat (parked) | MCF registered as source for roles, kits, item rules and groups; a missing MCF source falls back as configured; MCF without the bridge only logs a hint |

**Checklist for a test evening:**

1. Note server version, modset, QM version and the config used; assign roles to the testers.
2. Run the scenario of the milestone, for example in M2: every tester takes three loadouts in a row, one joins in progress, one tries again during the cooldown.
3. From M3: two testers try to take the same limited role; one reconnects and must get the locked role back; after a locker loadout the radio is still on the group frequency.
4. From M4: if the modset has a loadout editor mod (Bacon, WCS), every tester tries to take an item their role must not have through it; the server must remove it and the player must see which item. One tester picks up a fallen player's weapon, once with `arsenal.guardPickups` off and once on. With `arsenal.enemyWeapons` and `arsenal.enemyClothing` on "block", a tester tries to pick up an enemy weapon, its ammo and an enemy uniform.
5. Write down expected and observed result per step.
6. Filter the server log for `[QM]` and attach it to one GitHub issue per finding.
7. Decide at the end whether the milestone is done.

## Roadmap

&#91;embedded content: Roadmap · 8 milestones, 2 gates\]

M1 to M5 are done, each well under its lower estimate; M4 was finished on 4 December, more than a week before its plan. On 8 December the M6 work finished by then went into 1.9.0, after three unlisted test builds on the Workshop; 1.9.0 now waits only for the test in a larger round. The plan assumes 40 hours per week until 10 January, holidays off, about 200 hours; at the pace so far M6 and M7 fit before that date too. There is no fixed release date: 1.9.0 ships when M5 is done. The item list menu, the settings page, text search and a category bar in arsenal crates and QM\_CSICompat follow in M6, QM Muster and predefined groups in M7. QM MCF-Compat (M8) is parked behind Gate 2, a query API in MCF.

## Risks and prototype checks

The biggest risk was Gate 1, which is why M1 was a prototype and not a feature. Gate 1 passed on 2 December 2026 on a local dedicated server with a real client: a loadout captured on the MG character applied to the light anti-tank character with all 41 items in place, and the modded take RPC refused machine guns for the client. The character swap fallback is not needed.

| Risk | Effect | Mitigation |
| --- | --- | --- |
| A loadout fails on a character prefab other than the one it was captured on | Partial gear after applying | Character prefab stored and checked per loadout; own loadout writer restores the old gear on failure; Gate 1 passed |
| Deploy menu list differs between server and client | Players spawn with a different role than they picked | Fixed pool of role slots in the same order everywhere; only the slot table is replicated |
| Captured loadout carries the specialist labels of its author | Players gain another role's perks | Labels reset from the role after every applied loadout |
| Loadout editor mods in the modset | Whitelist bypassed | Inventory guard removes disallowed items on the server, whatever spawned them (M4); QM\_CompatGuard names the mods at start |
| Loadout editor mods cache the arsenal at start | Bacon misses QM's extra items when QM finishes later (Bacon reads them 33 ms after the arsenal manager's init) | An "arsenal ready" and an "arsenal changed" event in QM\_Api; since 1.9.1 Bacon rebuilds its list from the filtered vanilla method each time its menu opens, so arsenal changes reach it without a restart; no compat add-on (dropped, Ben, 10 December 2026) |
| Unpacked add-ons on Linux servers | With a packed mod that uses lower-case scripts/, the server silently drops QM's unpacked Scripts/ folder (dev server only; Workshop paks are not affected) | Dev server loads QM through a symlink tree with lower-case folder names; the packed QM is tested on the Linux server before 1.9.0 |
| Inventory quirks (items listed twice, items that refuse deletion, asynchronous operations) | Duplicated or missing items | De-duplicated item lists, undeletable items kept and logged, target and actual check after applying |
| Arsenal hiding breaks with game updates or other inventory mods | Players see disallowed items; the server still blocks them | Small hook via `GetAllItems`; the server check stays; tests with the group's modset |
| Mod items without or with wrong arsenal categories | Items missing or wrongly allowed | Default deny, admin catalog, category mapping fixed in M4 |
| Two mods own the same subsystem (groups with GTG, roles and kits with MCF) | Duplicate groups, overwritten frequencies, conflicting kits | One source per subsystem; `sources.groups` defaults to `vanilla`; QM\_CompatGuard hints |
| The public API changes | Mods that dock on break after a QM update | Versioned `QM_Api`, only additive changes after 1.9.0, breaking changes announced in the changelog |
| API changes between Reforger updates | Breakage after an update | Few and small modded classes; tests before each release; `gameVersion` in loadouts.json |
| Script init budget of large modsets | Server does not start | No static tables; budget probe in M4 and M5. M4 probe (4 December 2026, test modset RHS, Bacon, two test mods and five ACE modules): the dedicated server's compile line "Module: Game; ... used N K of static memory" read with and without QM: 29,895 K without, 30,227 K with QM, +332 K (+1.1 %), +44 files, +96 classes; compile time +45 ms, within run-to-run noise (vanilla alone varied by 67 ms). The engine's limit is not known, so the probe gives QM's cost, not the headroom. Group modset (the event server's 7 mods, 142 with dependencies, 8,531 script files): 48,269 K without, 48,599 K with QM, +330 K (+0.7 %); compile time 1,985 ms without, 2,073 ms with QM. The server started the group's PvE scenario with QM and reached the game state |
| Empty Identity ID on servers without backend connection | Locks and slots keyed wrong | Role lock falls back to the player name (as built); QM Muster needs a backend and logs it |
| Slot list manipulated at the source | Wrong roles and squads | HTTPS and allowlist, small blast radius, diff in the log; the admin protects the source |
| Several Identity IDs per person | Player lands in the reserve role | Several IDs per slot; the history shows all IDs |
| MCF offers no API | M8 blocked | Happened (3 December 2026): M8 parked; QM runs standalone; the provider interfaces keep the door open |
| Add-on versions do not match | Errors at start | One shared version number; QM Muster checks the QM Core version at start |
| Console players find the controls too complex | Players avoid the system, as happened with a large custom menu before | Vanilla menus, two-step rule, optional locker menu, a console tester at every test evening |

**Verified:**

- Gate 1 (2 December 2026): a loadout captured on another character prefab applies with all items; the modded `RpcAsk_ArsenalRequestItem_` takes effect on the dedicated server.
- Specialist labels only speed actions up (checked in the paks); a sapper builds faster in game.
- Roles in the deploy menu, automatic and captured base kits, role lock across a reconnect (3 December 2026, local dedicated server).
- 3 December 2026, local dedicated server: join and respawn lists; radio retune after a loadout and after a group change (predefined groups with 40.0 and 45.0 MHz); quick bar kept with loadouts and base kits; role and kit providers with fallback on a missing source.

**Open:**

- M3: role limits, the radio backpack spawn (`spawn.radioBackpack: group`) and a group change with two players.
- M4: is `GetAllItems` enough for hiding, and does it get along with the inventory mods in the modset? Which categories do items from GRS, WCS and the Bundeswehr mod get? How much init budget is free before and after the switch to DCO\_AI? The engine hook for the inventory guard. Found on 4 December 2026 with the group's modset: hiding works with it and in the Bundeswehr crates, because it acts in SCR\_ArsenalComponent. WCS\_LoadoutEditor replaces the inventory layout and the arsenal view (WCS\_InventoryMain.layout, WCS\_LoadoutEditor\_InventoryOpenedStorageArsenalUI): the QM category filter and its button are gone (Ctrl+F does nothing), and the WCS text search lists items QM hides (a G36 for the MG role). Taking them stays blocked by the server check and the inventory guard. Open: a WCS compat add-on (only with the author's permission) or a note that QM and WCS\_LoadoutEditor do not fit; the group drops WCS\_LoadoutEditor.
- M7: the group API (`CreateNewPlayableGroup`, preset names, second radio channel, how a client learns which restricted groups it may join); can the display name from name mods be read from the character? Does `RestContext.SetHeaders` work at runtime against the slot list server? Does Workbench resolve QM Muster → QM Core from one repo folder?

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
- [GTG Groups and Radios (Workshop)](https://reforger.armaplatform.com/workshop/686CC0D56EB1031E)
- [Milsim Creator Framework wiki (GitHub)](https://github.com/olmopje/milsim-creator-framework/wiki)
- [Milsim Creator Framework Identity (Workshop)](https://reforger.armaplatform.com/workshop/6A50E40BA3B94B09-MilsimCreatorFramework-ID)
- [Milsim Creator Framework Core (Workshop)](https://reforger.armaplatform.com/workshop/6A50E40BA3B94A4F-MilsimCreatorFramework-Core)
- [Arma Public License Share Alike (Bohemia Interactive)](https://www.bohemia.net/en/licenses/arma-public-license-share-alike)
