# Quartermaster public API

QM is built so other mods can dock on (design: Integration and extension points). This page describes what a mod
can call today. Everything is server side unless noted.

- Entry point: `QM_Api` (QM_Core/Scripts/Game/QM/Api/QM_Api.c).
- Version: `QM_Api.VERSION` (currently 1). After QM 9.0.0 the API only grows; a breaking change raises
  `VERSION` and is announced in CHANGELOG.md.
- A mod that uses the API depends on QM Core. QM Core never depends on it.

## Providers: feed QM

Each subsystem has one source of truth, chosen by the admin in `config.json`:

```json
"sources": { "roles": "qm", "kits": "qm" }
```

| Subsystem | Base class | QM's own source (`qm`) | Available since |
| --- | --- | --- | --- |
| `roles` | `QM_RoleProvider` | roles.json | M3 |
| `kits` | `QM_KitProvider` | `baseKits` in roles.json | M3 |
| `itemRules`, `groups`, `spawn` | follow with M4 and M7 | | |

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
source.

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

QM still enforces everything in the world, whatever the source: the deploy menu slots, role limits and lock, the
kit on spawn, the locker and its costs.

## Queries

| Call | Returns |
| --- | --- |
| `QM_Api.GetSource(subsystem)` | ID of the provider in charge (`qm` for QM's own) |
| `QM_Api.GetRoleId(playerId)` | The player's QM role ID, empty for a vanilla loadout |
| `QM_Api.GetRole(playerId)` | The player's `QM_Role`, or `null` |
| `QM_Api.GetRoles(outRoles)` | The catalog of the role source in charge |
| `QM_Api.GetLockedRoleId(playerId)` | The role the player is locked to until the restart, or empty |

## Events

All are `ScriptInvokerBase` instances; insert a method with the matching signature.

| Event | Signature | Raised when |
| --- | --- | --- |
| `QM_Api.GetOnRoleSpawned()` | `(int playerId, string roleId)` | A player spawned in a QM role |
| `QM_Api.GetOnRoleLocked()` | `(int playerId, string roleId)` | A player was locked to a role until the restart |
| `QM_Api.GetOnBaseKitApplied()` | `(int playerId, string roleId, bool success)` | The base kit was applied at spawn |
| `QM_Api.GetOnLoadoutApplied()` | `(int playerId, string loadoutId, bool success)` | A locker loadout was applied |

Item events (refused, removed) follow with the arsenal whitelist (M4).
