# Quartermaster (QM)

Role-based loadouts and arsenal control for Arma Reforger: free, group- and faction-agnostic, with no dependencies on other mods.

> **Status:** in development (0.x). Nothing is on the Workshop yet. The design (version 1.1) lives in [docs/DESIGN.md](docs/DESIGN.md).

## Add-ons

| Add-on | What it does | Depends on |
| --- | --- | --- |
| **QM Core** | Role selection in the vanilla deploy menu, base kit on spawn, role-based whitelist for in-world arsenal crates (disallowed items are hidden and blocked on the server), loadout locker via the action menu, cost modes Auto and Free (Conflict, Supplies and Fixed from 9.1.0) | Arma Reforger |
| **QM Muster** (from 9.2.0) | Reads a plain-text slot list (ORBAT) from an admin-defined HTTPS URL and assigns squad and role by Game Identity ID; player history | QM Core |
| **QM MCF-Compat** (backlog) | Optional bridge to the Milsim Creator Framework: admins choose "QM standalone", "MCF primary" or an explicit advanced mode | QM Core, MCF |

QM Core detects at runtime whether MCF is loaded. It never references MCF directly, so servers without MCF do not need it.

## Principles

- **Agnostic:** works with vanilla and modded factions; items from loaded mods are discovered automatically and released by the admin.
- **Server-authoritative:** every loadout, check and cost is applied on the server; the client only hides what it may not take.
- **No dependencies:** QM Core needs nothing but Arma Reforger.
- **Console first:** vanilla menus wherever possible; every player action takes at most two steps with a controller.
- **Small footprint:** no statically initialized tables, to keep the script init budget free for large modsets.

## Do I still need arsenal compat mods?

Usually not. Mods such as "BW Mod to US Arsenal" only put one mod's items into another faction's crates. QM does that through `extraItems` in `whitelist.json`, for example `"US": ["BWAR"]` or `"US": ["BWAR:rifle", "BWAR:optic"]`, and adds the role whitelist on top. Weapons bring their matching ammunition.

- **Condition:** the item mod lists its items in a vanilla arsenal catalog (the usual way). Items no arsenal catalog lists cannot be added yet.
- **Still needed:** compat mods that rebuild a faction's soldiers, groups or vehicles, and compat mods that join the scripts of two mods.
- **Arsenal view mods** such as WCS_LoadoutEditor replace the crate view: hiding and the server check still work, the QM category filter does not.

## Requirements

- Arma Reforger 1.9 or later
- Dedicated server for the full feature set (QM Muster needs outbound HTTPS)

## Configuration

Server files live in `$profile:Quartermaster/` (`config.json`, `loadouts.json`, `roles.json`, `whitelist.json`, `player-history.json`). The full reference is in [docs/DESIGN.md](docs/DESIGN.md), section Configuration.

## Versioning

Versions follow the same scheme as WCS: `<Reforger minor>.<feature>.<patch>`. The first release for Reforger 1.9 is `9.0.0`; features count `9.1.0`, fixes `9.1.1`; the next Reforger update starts a new first number. During development: `0.x.y`. See [CHANGELOG.md](CHANGELOG.md).

## Translations

English is the default, German the first translation. All strings live in [translations/qm_strings.csv](translations/qm_strings.csv) (UTF-8, one row per key, one column per language). To add or fix a language, edit the CSV on GitHub and open a pull request; no Workbench needed.

## License and disclaimer

Licensed under the [Arma Public License Share Alike (APL-SA)](LICENSE). QM is a hobby project provided "as is"; see [DISCLAIMER.md](DISCLAIMER.md).

---

## Deutsch

Quartermaster (QM) bringt rollenbasierte Loadouts und eine Arsenal-Whitelist nach Arma Reforger: kostenlos, gruppen- und fraktionsagnostisch, ohne Abhängigkeit zu anderen Mods. QM Core regelt Rollenwahl, Basisausrüstung, Arsenal-Filter, Loadout-Kiste und Kosten; QM Muster liest eine Slotliste per URL; QM MCF-Compat ist die optionale Brücke zum Milsim Creator Framework. Arsenal-Compat-Mods, die nur Items einer Mod in die Kisten einer anderen Fraktion bringen, braucht es mit QM meist nicht mehr: Das erledigt `extraItems` in `whitelist.json`, solange die Mod ihre Items in vanilla-Arsenal-Katalogen führt. Compat-Mods für Soldaten, Gruppen, Fahrzeuge oder Skripte bleiben nötig. Englisch ist die Standardsprache, Deutsch die erste Übersetzung. Lizenz: APL-SA. Haftungsausschluss: [DISCLAIMER.md](DISCLAIMER.md).
