# Quartermaster (QM)

Role-based loadouts and arsenal control for Arma Reforger: free, group- and faction-agnostic, with no dependencies on other mods.

> **Status:** 1.9.9 is on the Workshop: [Quartermaster - Core](https://reforger.armaplatform.com/workshop/6B036E23C9D5EFD9-QuartermasterCore) (arsenal item selection by origin faction, loadouts for several factions, cascading arsenal switches, "Repair loadouts", BON Action Animations support, weapon attachments kept across modsets; see the [changelog](CHANGELOG.md)). Next feature releases: arsenal and loadouts (a review page, role choice when saving, a view by faction), then QM Muster with groups and radios, and vehicle limits. The design (version 1.2) lives in [docs/DESIGN.md](docs/DESIGN.md).

## Add-ons

| Add-on | What it does | Depends on |
| --- | --- | --- |
| **QM Core** | Role selection in the vanilla deploy menu, base kit on spawn, role-based whitelist for in-world arsenal crates (disallowed items are hidden and blocked on the server), loadout locker via the action menu (placed in the World Editor or by the Game Master, settings per locker for faction and roles), roles given by the Game Master, role icons in the player list, cost modes Auto, Free, Conflict, Supplies and Fixed | Arma Reforger |
| **QM Muster** (later release) | Reads a plain-text slot list (ORBAT) from an admin-defined HTTPS URL and assigns squad and role by Game Identity ID; player history | QM Core |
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
- **Arsenal view mods** such as WCS_LoadoutEditor replace the crate view: hiding and the server check still work, the QM search field and category bar do not.

## Requirements

- Arma Reforger 1.9 or later
- Dedicated server for the full feature set (QM Muster needs outbound HTTPS)

## Configuration

Server files live in `$profile:Quartermaster/` (`quartermaster.json`, `roles.json`, `whitelist.json`, `loadouts.json`). Setup, every key and the log checks are in the [admin guide](docs/ADMIN.md), with example files in [docs/examples/](docs/examples/). Other mods plug in through the provider interfaces in [docs/API.md](docs/API.md).

## Versioning

Versions: `<Reforger major>.<minor>.<release>`. The first two numbers follow the Reforger version, the last counts QM releases on it: the first release for Reforger 1.9 is `1.9.0`, every further release (features or fixes) raises the last number (`1.9.1`, `1.9.2`), and the next Reforger update starts again, for example `1.10.0`. During development: `0.x.y`. See [CHANGELOG.md](CHANGELOG.md).

## Translations

QM ships all 13 game languages: English is the source, German is reviewed, the other languages are drafts that native speakers are welcome to correct. All strings live in [translations/qm_strings.csv](translations/qm_strings.csv) (UTF-8, one row per key, one column per language). To fix a language, edit the CSV on GitHub and open a pull request; no Workbench needed. Rules: [translations/README.md](translations/README.md).

## License and disclaimer

Licensed under the [Arma Public License Share Alike (APL-SA)](LICENSE). QM is a hobby project provided "as is"; see [DISCLAIMER.md](DISCLAIMER.md).

---

## Deutsch

Quartermaster (QM) bringt rollenbasierte Loadouts und eine Arsenal-Whitelist nach Arma Reforger: kostenlos, gruppen- und fraktionsagnostisch, ohne Abhängigkeit zu anderen Mods. QM Core regelt Rollenwahl, Basisausrüstung, Arsenal-Filter, Loadout-Kiste (im World Editor oder vom Game Master platziert) und Kosten; QM Muster liest eine Slotliste per URL; QM MCF-Compat ist die optionale Brücke zum Milsim Creator Framework. Arsenal-Compat-Mods, die nur Items einer Mod in die Kisten einer anderen Fraktion bringen, braucht es mit QM meist nicht mehr: Das erledigt `extraItems` in `whitelist.json`, solange die Mod ihre Items in Vanilla-Arsenal-Katalogen führt. Compat-Mods für Soldaten, Gruppen, Fahrzeuge oder Skripte bleiben nötig. QM spricht alle 13 Sprachen des Spiels; Englisch ist die Quelle, Deutsch ist geprüft. Admins finden alles Nötige in der [Admin-Anleitung](docs/ADMIN.md) (Englisch); alle Änderungen auf Deutsch stehen im [Änderungsprotokoll](CHANGELOG.de.md). Lizenz: APL-SA. Haftungsausschluss: [DISCLAIMER.md](DISCLAIMER.md).
