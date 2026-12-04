# Translating Quartermaster

All player texts live in `qm_strings.csv` (UTF-8). One row per text, one column per language.
The columns are the 13 languages Arma Reforger offers, in the order of the game's settings menu:
`en_us`, `fr_fr`, `it_it`, `de_de`, `es_es`, `cs_cz`, `pl_pl`, `ru_ru`, `ja_jp`, `ko_kr`, `pt_br`, `zh_cn`, `uk_ua`.
Languages the game does not offer (for example Norwegian, Swedish, Turkish) cannot be shown in game.

## Status

| Language | Status |
| --- | --- |
| English (`en_us`) | source text |
| German (`de_de`) | reviewed by the team |
| all others | first draft by Claude, **needs review by a native speaker** |

## Rules

1. Never change the `key` column or the column headers.
2. Keep every placeholder: `%1` and `%2` are replaced in game (a name, a number). They may move inside the sentence, but each one must appear exactly as often as in English.
3. Keep texts short. They appear in the action menu and in hints, also on console screens.
4. "Quartermaster" is the mod name; translate it only if your language has a well-known military term the players would expect (German uses "Quartiermeister", French "Intendant").
5. Use the terms of the game in your language, for example the word the game uses for "supplies".
6. Save as UTF-8. If you edit in a spreadsheet, export as CSV with comma separator and UTF-8.

## How to send changes

Edit the CSV on GitHub and open a pull request, or send the file to Ben. One language per pull request makes the review easier.

## How the texts get into the game

`tools/qm_strings.py` checks the CSV (columns, keys, placeholders) and writes the runtime string tables the game reads, `QM_Core/Language/qm_localization.<language>.conf`. Run it after every change to the CSV and commit the tables with it; `tools/qm_strings.py --check` only reports whether they are up to date. The tables are created once in Workbench (String Editor, File > New) and registered in the project options; the script only fills them. `QM_Core/Language/qm_localization.st` stays empty on purpose: the CSV is the source, and every entry in a `.st` file carries an object ID that Workbench assigns. Do not run "Build runtime tables" in the String Editor, it would overwrite the tables with the empty `.st`.
