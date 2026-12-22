# Quartermaster public API

QM is built so other mods can dock on (design: Integration and extension points). This page describes what a mod
can call today. Everything is server side unless noted.

- Entry point: `QM_Api` (QM_Core/Scripts/Game/QM/Api/QM_Api.c).
- Version: `QM_Api.VERSION` (currently 1). After QM 1.9.0 the API only grows; a breaking change raises
  `VERSION` and is announced in CHANGELOG.md.
- A mod that uses the API depends on QM Core. QM Core never depends on it.

## Providers: feed QM

Each subsystem has one source of truth, chosen by the admin in `quartermaster.json`:

```json
"sources": { "roles": "qm", "kits": "qm", "itemRules": "qm", "itemRuleFallback": "lockAll" }
```

| Subsystem | Base class | QM's own source (`qm`) | Available since |
| --- | --- | --- | --- |
| `roles` | `QM_RoleProvider` | roles.json | M3 |
| `kits` | `QM_KitProvider` | `baseKits` in roles.json | M3 |
| `itemRules` | `QM_ItemRuleProvider` | whitelist.json | M4 |
| `groups`, `spawn` | follow with M7 | | |

To provide a source:

1. Derive from the base class and override its methods. Enforce Script has no interfaces, so the base classes
   have default bodies; new methods are only ever added with a default.
2. Register before the game starts, for example in a modded `SCR_BaseGameMode.OnGameStart` before `super`, or in
   a component's `OnPostInit`:

   ```c
   QM_Api.RegisterProvider("roles", "mymod", new MyMod_RoleProvider());
   ```

3. The admin sets `sources.roles` to `mymod`.

If the configured source is not registered when QM first needs it, QM logs `QM_Source_Missing` and uses its own
source. Item rules are the exception: `sources.itemRuleFallback` decides, so a missing rule source never opens the
arsenal by accident. `lockAll` (default) refuses every item, `qm` uses whitelist.json, `unfiltered` lets every
role take the faction's whole arsenal.

**QM_RoleProvider**

| Method | Purpose |
| --- | --- |
| `void GetRoles(notnull array<ref QM_Role> outRoles)` | The role catalog in deploy menu order. Faction `*` means every playable faction. |
| `QM_Role FindRole(string roleId)` | One role; the default searches `GetRoles`. |

**QM_KitProvider**

| Method | Purpose |
| --- | --- |
| `QM_BaseKitEntry GetBaseKit(notnull QM_Role role, string factionKey)` | The base kit (loadout string) for a role and faction; `null` means QM's automatic kit. |
| `bool CanStoreBaseKits()` | Whether admins may save kits into this source at the locker. Default `false`. |
| `QM_BaseKitEntry StoreBaseKit(role, factionKey, characterPrefab, data)` | Stores a captured kit. |

**QM_ItemRuleProvider**

| Method | Purpose |
| --- | --- |
| `QM_RuleProfile GetProfile(int playerId, QM_Role role, string factionKey)` | The profile that applies to the player; `role` is `null` with a vanilla loadout. `null` means no role limits: the faction's arsenal applies. |

A provider builds `QM_RuleProfile` objects itself: `m_sId`, groups (`QM_RuleGroup` with `m_aCategories`, `m_Allow`
by prefab GUID and `m_mMax`), `m_Deny` by GUID and `m_bDerivedAmmo`. Category names are the `QM_ItemCategory`
constants. QM asks on every check, so keep the profiles and return the stored object. The global switches
(`arsenal.medicalKits`, `arsenal.enemyWeapons`, `arsenal.enemyClothing`, `arsenal.unclassified`) and the Game
Master exemption stay with QM.

QM still enforces everything in the world, whatever the source: the deploy menu slots, role limits and lock, the
kit on spawn, the locker and its costs, crate hiding, the take check and the inventory guard.

## Queries

| Call | Returns |
| --- | --- |
| `QM_Api.GetSource(subsystem)` | ID of the provider in charge (`qm` for QM's own) |
| `QM_Api.GetRoleId(playerId)` | The player's QM role ID, empty for a vanilla loadout |
| `QM_Api.GetRole(playerId)` | The player's `QM_Role`, or `null` |
| `QM_Api.GetRoles(outRoles)` | The catalog of the role source in charge |
| `QM_Api.GetLockedRoleId(playerId)` | The role the player is locked to until the restart, or empty |
| `QM_Api.GetLockerState(locker)` | The settings of a locker (faction and roles) as one short string, empty for an unrestricted locker. For persistence mods that store it with their own data |
| `QM_Api.SetLockerState(locker, state)` | Server: restores a string from `GetLockerState`; `false` if the entity is no QM locker or the string cannot be read. Treat the string as opaque |

## Events

All are `ScriptInvokerBase` instances; insert a method with the matching signature.

| Event | Signature | Raised when |
| --- | --- | --- |
| `QM_Api.GetOnRoleSpawned()` | `(int playerId, string roleId)` | A player spawned in a QM role |
| `QM_Api.GetOnRoleLocked()` | `(int playerId, string roleId)` | A player was locked to a role until the restart |
| `QM_Api.GetOnRoleChanged()` | `(int playerId, string roleId)` | A player got a new role without respawning (a locker loadout of another role, `locker.takeAssignsRole`) |
| `QM_Api.GetOnBaseKitApplied()` | `(int playerId, string roleId, bool success)` | The base kit was applied at spawn |
| `QM_Api.GetOnLoadoutApplied()` | `(int playerId, string loadoutId, bool success)` | A locker loadout was applied |
| `QM_ConfigReload.GetOnReload()` | `(QM_ReloadReport report)` | "Reload QM files": read your own files again and add each name to `m_aLoaded`, or to `m_aRefused` if it kept its old state |

Item events (refused, removed) follow with the arsenal whitelist (M4).
