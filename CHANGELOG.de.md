# Änderungsprotokoll

Alle wichtigen Änderungen an Quartermaster, auf Deutsch. Maßgeblich ist das englische [CHANGELOG.md](CHANGELOG.md); bei Abweichungen gilt es.
Das Format folgt [Keep a Changelog](https://keepachangelog.com/de/1.1.0/).
Versionen: `<Reforger-Major>.<Minor>.<Release>` (erstes Release `1.9.0` für Reforger 1.9; jedes weitere Release erhöht die letzte Zahl), `0.x.y` während der Entwicklung.
Alle Add-ons (QM Core, QM Muster, QM MCF-Compat) haben dieselbe Versionsnummer und erscheinen gemeinsam.
Config-Schlüssel, Dateinamen und Log-Kennungen bleiben im Original, damit du sie in der [Admin-Anleitung](docs/ADMIN.md) findest.

## [Unreleased]

### Hinzugefügt

- **Quartermaster - Muster** (neues Add-on auf QM Core), erster Teil: feste Gruppen aus `groups.json` mit Namen, Beschreibungen, Größen und mehreren Funkfrequenzen, angelegt beim Spielstart. Mit `"sources": {"groups": "muster"}` in quartermaster.json. `replaceVanillaGroups` entfernt die leeren Gruppen des Szenarios, `allowPlayerGroups` sperrt neue Spielergruppen, `allowedIdentities` lässt nur gelistete Spieler beitreten (der Server lehnt alle anderen mit einem Hinweis ab, und Vanilla teilt niemanden von sich aus in eine solche Gruppe ein). Das Funkgerät eines Spielers wird auf alle Frequenzen der Gruppe gestellt, so viele Kanäle es hat. Die Namen überstehen einen Wechsel des Gruppenführers, die Frequenzen der Datei bleiben für andere Gruppen gesperrt, und beim Fortsetzen eines Spielstands entstehen die Gruppen nicht doppelt.
- **Quartermaster - Vehicles** (neues Add-on auf QM Core): Fahrzeuge je Fraktion und Rolle mit Limits, aus `vehicles.json`. Eine Regel nennt Fahrzeuge per Prefab (samt abgeleiteten) oder per Pfadteil, die Rollen, die sie anfordern dürfen, und wie viele je Fraktion gleichzeitig existieren dürfen. Der Server prüft am Fahrzeugdepot; ein abgelehnter Spieler bekommt einen Hinweis. Fahrzeuge des Game Masters und der Mission bleiben unberührt. Die Limits zählen weiter, wenn der Server einen Spielstand fortsetzt, und „Reload QM files“ liest auch vehicles.json neu.
- **Quartermaster - CSI Compat** (neues Add-on für QM Core und Coalition Squad Interface): Die Trupp-Anzeige von CSI zeigt die QM-Rolle (Funker, Pionier, PzAbw, Scharfschütze, Grenadier, MG, Sanitäter, aus dem `iconLabel` der Rolle), statt sie aus der Ausrüstung zu raten. Nach einem Gruppenwechsel und bei jedem Spawn wird sie wieder gesetzt.
- **Quartermaster - CMA Compat** (neues Add-on für QM Core, arbeitet mit Congos Mission Architect): Mit `"sources": { "roles": "cma" }` in der quartermaster.json übernehmen CMAs Rollen-Kits das Deploy-Menü statt der QM-Rollen; die eigenen Loadouts der Fraktionen und das Vanilla-„Ausrüstung speichern“ (mit CMAs „/ role kit“) kommen zurück, und das Arsenal folgt der QM-Rolle, die zum Kit passt. Der Standard `qm` behält die QM-Rollen, CMAs Kits bleiben bei Fraktionen mit QM-Rollen ausgeblendet.
- `sources.groups` in quartermaster.json (Standard `vanilla`: Szenario oder Gruppen-Mod verwalten die Gruppen, wie bisher).

### Geändert

- quartermaster.json: Auswahlwerte werden ohne Rücksicht auf Groß- und Kleinschreibung gelesen (`"LOG"` wirkt wie `"log"`), und die Log-Zeile `QM_Config_Loaded` nennt jede Einstellung. Intern ist jede Einstellung einmal in einer Tabelle beschrieben, aus der sie gelesen, geprüft, geschrieben und geloggt wird.

## [1.9.11] - 2026-12-23

Hotfix: Abzeichen und andere Gegenstände mit eigenem Arsenal-Typ ihrer Mod erscheinen in den Kisten, die Kategorieleiste bei per Doppelklick geöffneten Kisten, Gegenstände ohne Arsenal bei ausgeschalteten QM-Rollen.

[Behoben] Kisten führen auch Gegenstände, deren Arsenal-Typ nur ihr Mod kennt, etwa die Dienstgrad-, Verbands- und Namensabzeichen des Bundeswehr-Mods. Keine Vanilla-Kiste zeigt so einen Typ, deshalb waren die Gegenstände in QM freigegeben und fehlten trotzdem in den Kisten. QM ordnet sie jetzt danach ein, was sie sind: Abzeichen erscheinen in jeder Kiste mit Kleidung, unter „Clothing“. Sanitäts- und Waffenkisten bleiben ohne sie, und die Regeln der Rolle gelten wie für jeden anderen Gegenstand.

[Behoben] Die Kategorieleiste erscheint auch neben einer Arsenal-Kiste, die im Inventar per Doppelklick geöffnet wurde, und verschwindet, wenn diese Kiste geschlossen wird.

[Behoben] Bei ausgeschalteten QM-Rollen bleiben Gegenstände, die kein Arsenal führt (etwa die Animations-Items von BON Action Animations), auch nach dem ersten Serverstart erlaubt. QM hatte "unclassified": "deny" selbst in die neue whitelist.json geschrieben und später für eine Vorgabe des Admins gehalten.

[Geändert] Die Kategorieleiste an Arsenalkisten zeigt in eckigen Klammern, wie viele Gegenstände jede Kategorie hat.

## [1.9.10] - 2026-12-19

Feature-Release: Munition für die ganze Fraktion und für getragene Waffen, eine Prüfseite und zwei Ansichten im Arsenal-Browser, Fraktionen und Rollen beim Speichern eines Loadouts, ein Bearbeiten-Dialog für gespeicherte Loadouts, die IFAK-Auswahl auf der Einstellungsseite, bis zu 50 Loadouts je Spind.

[Hinzugefügt] Einstellung „Arsenal: Munition erlaubt für“ (arsenal.ammo): welche Munition eine Rolle über die Kategorien ihres Profils hinaus nehmen darf. „Rollenwaffen“ ist die bisherige Regel, Munition für die Waffen der eigenen Rolle. „+ Getragene“ gibt zusätzlich Munition für jede Waffe frei, die der Spieler trägt, auch aufgehobene samt ihrer Aufsätze: 40 mm für ein aufgehobenes Gewehr mit Granatwerfer. „+ Fraktion“ gibt zusätzlich Munition für jede Waffe frei, die irgendeine Rolle der Fraktion nehmen darf, so kann ein Munitionsträger Raketen für den Panzerabwehrschützen tragen. „Alles“ gibt jede Munition jeder Fraktion frei, auch feindliche. Ein Verbot auf der Munition gilt immer. Auch mit QM-Rollen aus wirkt die Einstellung: „+ Getragene“ begrenzt Munition auf die der eigenen Fraktion plus Munition für getragene Waffen, „Alles“ hebt die Sperre für feindliche Munition auf; „Rollenwaffen“ ist dann ausgegraut, und „+ Fraktion“ lässt alles wie bisher. Neuer Standard ist „+ Fraktion“: Server, die die alte Regel wollen, stellen „Rollenwaffen“ ein. Gewünscht von einem Spieler der Fsch-Gruppe nach einer Mission (keine 40 mm für ein aufgehobenes G36 mit AG40, Panzerfaust-3-Raketen nur für die Panzerabwehr-Rolle).

[Hinzugefügt] „Feindliche Waffen (Kiste und Beute)“ (`arsenal.enemyWeapons`) hat einen dritten Wert, „Nur aufheben“ (`pickup`): Feindwaffen und ihre Munition kommen nie aus der Kiste, aber jeder darf sie vom Boden, von Toten und aus Fahrzeugen aufheben, egal welche Rolle. „Arsenal: feindliche Waffen/Kleidung“ heißen jetzt „Feindliche Waffen/Kleidung (Kiste und Beute)“, weil sie schon immer auch für Beute galten.

[Hinzugefügt] Einstellungsseite „IFAK: Sanitätsitems für alle Rollen“: ein Knopf je Sanitätsitem der geladenen Mods, bei jedem Öffnen neu gelesen. Der Game Master wählt, welche alle Rollen außer dem Sanitäter nehmen dürfen; der Sanitäter nimmt alle. Gespeichert als „medicalIfak“ in arsenal.json, vor whitelist.json; ausgegraut, solange QM-Rollen aus sind.

[Hinzugefügt] „Loadout in QM speichern“ fragt, für welche Fraktionen das Loadout ist (eine Flagge je Fraktion der Mission, spielbar oder nicht) und für welche Rollen (ein Knopf je aktiver QM-Rolle der gewählten Fraktionen oder „Alle Rollen“; die eigene Rolle ist vorausgewählt), jeweils mehrere; eine Zeile nennt die Auswahl. Bisher galt ein Loadout immer für die eigene Fraktion und die aktuelle Rolle.

[Hinzugefügt] Arsenal-Browser: eine Prüfseite. Schalter werden vorgemerkt und als „vorgemerkt“ markiert; beim Verlassen des Browsers zeigt die Seite je Ziel (Fraktionsarsenal, jedes Rollenprofil) und Mod, was sich ändert und welche Items neu in die Kisten einer Fraktion kommen. „Übernehmen“ speichert arsenal.json und schickt die Regeln einmal, „Verwerfen“ nimmt die Schalter zurück. Ersetzt die Wartezeit von 1 s.

[Geändert] Der Arsenal-Browser beginnt bei den Fraktionen: Fraktion > Mod > Kategorie > Item, mit an/gesamt je Mod. Auf der ersten Liste schaltet RB (E) auf Mod > Fraktion um; diese Ansicht zeigt an/gesamt je Fraktion für eine Mod.

[Geändert] Spind-Menü, Verwalten: F (Y am Controller) öffnet den Speicherdialog für das angezeigte Loadout, um Name, Fraktionen und Rollen in einem Schritt zu ändern; ersetzt „Umbenennen“ und das Durchschalten der Rolle. Rollen ohne Knopf im Dialog (inaktiv oder einer nicht gezeigten Fraktion) bleiben am Loadout, außer man wählt „Alle Rollen“.

[Geändert] Spinde bieten bis zu 50 Loadouts an (`locker.slots`, jetzt standardmäßig 20). Das Aktionsmenü zeigt weiterhin höchstens 12, das Spind-Menü (`locker.menu`) alle. Eine quartermaster.json, in der schon `"slots": 12` steht, behält 12.

[Geändert] QMs eingebaute IFAK-Liste (Verband, Tourniquet, Morphin, ACE-Grundsachen) entfällt: Bis der Game Master auf der Einstellungsseite wählt (oder whitelist.json „medicalIfak“ nennt), dürfen Rollen mit medical_ifak jedes Sanitätsitem nehmen.

[Geändert] GM-Einstellungen: Eine dritte Seite „QM-Loadouts“ enthält IFAK, Grundausstattung, Speichern und Spind-Einstellungen, so bleibt die Hauptseite mit ACE Medical kurz. „QM-Rollen“ mit seinen drei Einstellungen steht oben auf der Seite „QM-Setup“.

[Geändert] Die Einstellungsseiten sind nach Bereichen sortiert: Rollen, Grundausstattung, QM-Kiste, Arsenal, Spawn und Funk, Zugriff und GM-Rechte. Einstellungen, die von der darüber abhängen, sind mit dem Vanilla-Pfeil eingerückt und ausgegraut, solange diese aus ist, etwa „Grundausstattung: Funkgerät“ unter „Grundausstattung: Items“ und die Prüfung von Aufgehobenem unter dem Inventar-Wächter.

[Geändert] Die Funkgerät-Auswahl ist von der Setup-Seite auf die Einstellungsseite gezogen, unter „Grundausstattung: Items“, als „Grundausstattung: Funkgerät“; sie ist ausgegraut, solange der Knopf „Funkgerät“ aus ist. Auf der Setup-Seite heißt „10 Standard-Rollen“ jetzt „Reset auf 10 Standard-Rollen“.

[Geändert] QM-Einstellungsseite: Jede Einstellung nennt zuerst ihren Bereich („QM-Kiste:“, „Rollen:“, „Arsenal:“, „Funk:“, „Spielerliste:“, „Spawn:“), und Auswahlwerte nennen, was sie auswählen. Bisher boten „Angezeigte Ausrüstungen“ und die neue Munitionseinstellung beide „Eigene Rolle“ und „Ganze Fraktion“, was beim Test verwechselt wurde. Außerdem „Admins + GMs“ statt „Beide“, „Nur Admins“, „Alle Spieler“.

[Geändert] loadouts.json und roles.json speichern nur noch „gear“: Der Vanilla-Loadout-Text („data“) steht nicht mehr daneben; eine ältere Datei verliert ihn beim nächsten Speichern, sobald er umgewandelt ist.

[Geändert] „Loadouts reparieren“ zeigt zuerst, was es tun würde (die Loadouts, die Items verlieren, mit ihren Namen, und was es aufräumt), und repariert erst mit „Reparieren“. Es entfernt jetzt auch Namenseinträge von Items, die ein Loadout nicht mehr enthält, und das alte Feld „data“ neben einem lesbaren „gear“; QM vor 1.9.7 kann solche Loadouts dann nicht mehr lesen, loadouts.json.bak behält die alte Datei.

[Geändert] Das Wächter-Log nennt das Kisten-Item, mit dem ein entferntes Teil kam (etwa die Platten einer Weste).

[Behoben] Große Modsets und Gruppen: Spind-Angebot, Vorschau, Verwalten-Liste, Arsenal-Browser, Rollenverwaltung und Schnellleiste werden wie die Item-Regeln in Teilen übertragen, lange Listen kommen nicht mehr abgeschnitten an.

[Behoben] Speicherdialog: Erreicht der Name die Zeichengrenze, speichert und schließt der Dialog nicht mehr.

[Behoben] Der Inventar-Wächter entfernt keine Einbauteile mehr, die im Inventar unsichtbar sind und nicht gezogen werden können, etwa das Fach der GRS-Rucksäcke und -Backpanels („GRS: Bags Storage Component“), wenn sie mit ihrem Rucksack, ihrer Weste oder Kleidung ankommen, auch wenn der Arsenal-Browser sie für alle ausgeschaltet hat. Sichtbare Teile wie Schutzplatten prüft er wie bisher.

## [1.9.9] - 2026-12-12

Feature-Release: Itemauswahl im Arsenal nach Herkunft, Loadouts für mehrere Fraktionen, durchgreifende Schalter, Loadout-Reparatur, ausgegraute abhängige Einstellungen, Unterstützung für BON Action Animations, Waffenaufsätze nach Aufsatztyp.

[Behoben] Auf einem Modset gespeicherte Loadouts verloren auf einem anderen Waffenaufsätze. Mods, die Aufsatzslots hinzufügen (AttachmentFramework, RIS Laser Attachments, Tactical Animation Overhaul und andere), nummerieren die Slots einer Waffe neu: Der Mündungsfeuerdämpfer des M16, auf Vanilla in Slot 4 gespeichert, sitzt auf so einem Modset in Slot 10. QM leerte Slot 10, konnte den Dämpfer nicht in Slot 4 setzen und ließ das Gewehr ohne (QM_Locker_ApplyMismatch: missing FlashHider_M16). Waffenaufsätze richten sich jetzt nach ihrem Aufsatztyp, so wie Kleidung nach ihrem Bereichstyp: Ein Aufsatz bleibt in dem Slot, der schon dasselbe Prefab trägt, sonst kommt er in einen Slot, der seinen Typ nimmt; Teile ohne Typ behalten ihre Slotnummer. Der Bericht beim Nehmen nennt jede Verschiebung. Geprüft mit allen Gewehren, MGs und Scharfschützengewehren von Vanilla, BWAR und RHS Status Quo (690 Waffen, Slotnummern absichtlich vertauscht).

[Hinzugefügt] „Loadouts reparieren“ im Quartiermeister-Dialog der Game-Master-Werkzeugleiste: Nimmt jedes Item, dessen Mod nicht geladen ist, samt Inhalt aus allen Loadouts, behält loadouts.json.bak und nennt jede Änderung im Log (QM_Loadout_Repaired). Bisher wurden solche Items nur bei jedem Nehmen übersprungen. Das Verschieben eines Items, das nicht in seinen Platz passt, folgt später.

[Geändert] Arsenal-Itemauswahl, Kaskade: Ein Schalter im Fraktionsarsenal gilt jetzt für jede Rolle darunter. „An“ gibt das Item für jede Rolle frei, auch über die Kategorien einer Rolle hinweg (bisher füllte „An“ nur die Kiste, und die Kategorien einer Rolle konnten das Item weiter ausblenden, wie bei den Funkgeräten für Schützen auf dem Gruppenserver); „Aus“ sperrt es für jede Rolle. So ein Schalter setzt zurück, was einzelne Rollen für die geschalteten Items eingestellt haben, außer die neue Einstellung „Rollen-Ausnahmen behalten“ (arsenal.preserveRoleOverrides, Standard aus) ist an; das Log nennt die Rollen (QM_Browser_OverridesCleared). Ein Schalter für eine Rolle bleibt eine Ausnahme für diese Rolle.

[Hinzugefügt] Einstellung „Items von BON Action Animations“ (arsenal.compatBonItems, Standard an), auf der QM-Einstellungsseite nur sichtbar, solange BON Action Animations geladen ist: Seine Animations-Items bestehen jede Item-Regel, der Inventar-Wächter entfernt sie nicht mehr, mit QM-Rollen an oder aus.

[Geändert] QM-Einstellungsseite: Einstellungen, die nur mit eingeschalteten QM-Rollen wirken (Geltungsbereich der Rollenlimits, Rolle auf der Karte, Rollensperre, Nehmen weist die Rolle zu, welche Loadouts der Locker zeigt), sind ausgegraut, solange „QM-Rollen“ aus ist, und „Aufgehobene Items prüfen“, solange „Inventar-Wächter“ auf „Aus“ steht, so wie Vanilla die Respawn-Zeit ausgraut, wenn Respawn aus ist.

[Hinzugefügt] Loadouts für mehrere Fraktionen: „faction“ in loadouts.json nimmt eine Liste mit Kommas („BWAR, US“) oder „*“ für jede Fraktion. Der Locker bietet das Loadout jeder genannten Fraktion an und legt es für die Fraktion des Nehmenden an; die Verwaltungsansicht zeigt die Fraktionen hinter dem Namen. Gefunden auf dem Fsch-Server: Die Einheit spielt in einem Szenario als BWAR und in einem anderen als US, umbenannt in „Bundeswehr“, und ihre 15 BWAR-Loadouts wurden US-Spielern nicht angeboten.

[Hinzugefügt] Arsenal-Itemauswahl: Jedes Item nennt die Fraktionen, deren Kataloge es führen („· US, USSR“), und die Items einer Kategorie sind nach Herkunft sortiert: zuerst die eigenen Items der gewählten Fraktion, dann jede andere Fraktion, dann Items ohne Fraktion. Fraktionen, denen Spieler nicht beitreten können, sind als „nicht spielbar“ markiert, damit niemand die Items der falschen Fraktion schaltet.

[Behoben] Mit ausgeschalteten QM-Rollen wurden Items, die in keinem Arsenalkatalog stehen (Hilfs-Items von Mods wie die Animations-Items von BON Action Animations), abgelehnt und vom Inventar-Wächter entfernt. Ohne Profil sind sie jetzt erlaubt, außer whitelist.json setzt „unclassified“ selbst. Die „everyone“-Freigaben und -Sperren aus whitelist.json gelten jetzt auch für Spieler ohne Profil.

## [1.9.8] - 2026-12-12

Hotfix: „Alle an / aus“ in der Arsenal-Itemauswahl schaltet eine Kategorie wieder aus.

[Behoben] „Alle an / aus“ in der Arsenal-Itemauswahl konnte eine Kategorie nicht ausschalten, wenn darin Items angeschaltet, aber noch nicht in den Kisten der Fraktion waren: Jeder Druck schickte wieder „an“. Solche Items zählen jetzt als angeschaltet, der zweite Druck schaltet die ganze Kategorie aus und nimmt die hinzugefügten Items wieder aus den Kisten.

[Behoben] Ein Item, das in die Kiste einer anderen Fraktion kommt, nimmt jetzt seinen Katalogeintrag mit Arsenal-Daten. Vanilla führt manche Items doppelt, einmal ohne Arsenal-Daten (das GP-25 steht im US-Inventarkatalog nur mit Supply-Kosten), und QM nahm den ersten Eintrag und gab auf („is in no arsenal catalog and cannot be added yet“). Items, die die Zielfraktion selbst ohne Arsenal-Daten führt, wie das GP-25 bei US, lassen sich weiterhin nicht hinzufügen; das folgt in einem späteren Release.

## [1.9.7] - 2026-12-11

Loadouts, die Mod-Kleidung und fehlende Mods überstehen, Item-Regeln, die der Prefab-Vererbung folgen, und Uniformen jeder Fraktion für jeden Spawn.

[Behoben] Loadouts mit Kleidung aus Mods, die eigene Plätze am Soldaten anlegen (GRS, SHS, FORTEX und andere), ließen sich an einer anderen Soldatenart oder nach geänderter Mod-Reihenfolge nicht nehmen: „… passt nicht an die gespeicherte Stelle“. Diese Plätze werden je Soldat und Mod-Reihenfolge durchnummeriert, die gespeicherte Nummer zeigte deshalb auf einen Platz anderer Art. Kleidung kommt jetzt in einen freien Platz ihrer Art; das Server-Log nennt jedes umgesetzte Item (`QM_Locker_Applied`, „moved: …“).

[Behoben] Seit 1.9.0 verhinderte Quartermaster, dass einige Kataloge des Spiels geladen werden („Unknown class 'SCR_EntityCatalog'“ im Server-Log, 7-mal): die Versorgungsbehälter, die man im Inventar trägt, und die Waffen auf Dreibeinen von US, USSR und FIA. Im ersten davon sucht das Inventar getragene Versorgungsbehälter. Mods mit derselben Korrektur, etwa FORTEX Framework, verdeckten den Fehler, wenn sie nach Quartermaster geladen wurden. Alle Kataloge werden wieder geladen; die übrigen Kataloge des Spiels bleiben unverändert.

[Behoben] Die Aktionen „Ausrüstung nehmen“ an einer Kiste nahmen das Loadout, das beim Eintreffen der Anfrage auf dem Platz lag. Änderte sich das Angebot dazwischen (ein Loadout gespeichert, überschrieben oder gelöscht), konnte ein Spieler ein anderes Loadout bekommen als das gewählte. Die Aktion schickt jetzt das Loadout mit, das der Spieler gesehen hat, wie das Kisten-Menü; liegt auf dem Platz ein anderes, wird nichts genommen, der Spieler bekommt einen Hinweis und sieht das neue Angebot (`QM_Locker_OfferChanged`).

[Hinzugefügt] Mit ausgeschalteten Rollen und `kits.withoutRoles` an zeigt die Vorschau im Deployment-Menü den Soldaten mit der Grundausstattung, mit der er spawnt: ohne Gewehr, Helm, Weste und Rucksack. Mit Rollen an zeigt sie wie bisher den Soldaten der Rolle.

[Geändert] Der Reiter der Setup-Seite heißt jetzt „QM-Setup“ und die Funkgerät-Zeile „Funkgerät für alle Spieler“: Uniformen und Funkgerät gelten auch für Spawns ohne Rolle. „Speichern und schließen“ zählt keine neu aufzunehmenden Loadouts und Grundausstattungen mehr: Ein Loadout sitzt auch auf dem Soldaten eines anderen Sets oder einer anderen Fraktion vollständig, wie der Self-Test jetzt prüft (US-Loadout auf einem USSR-Soldaten).

[Behoben] Nach dem Nehmen eines Loadouts mit übersprungenem Item bekamen Spieler zusätzlich „Einige Teile der Ausrüstung konnten nicht angelegt werden.“: Eine Weste oder ein Rucksack hatte die eigene Standardtasche dorthin gelegt, wo das übersprungene Item gespeichert war. Bis zu so viele zusätzliche Items, wie übersprungen wurden, gelten jetzt als erwartet; das Server-Log nennt sie (`QM_Locker_Applied`, „in place of … skipped item(s)“).

[Geändert] Das Öffnen der Szenario-Eigenschaften im Game Master lässt den Server nicht mehr stocken: Die QM-Setup-Seite las für jede ihrer Zeilen die Uniform-Sets aller Fraktionen neu und jeden Funkgerät-Namen 17-mal (etwa 600 ms je Öffnen mit einem großen Modset, jetzt etwa 25 ms). Auch „Speichern und schließen“ auf der Setup-Seite ist schneller: Wenn sich nur Uniformen geändert haben, lädt Quartermaster roles.json, whitelist.json und loadouts.json nicht mehr neu (auf einem Server mit 100 Loadouts kostete das etwa 100 ms in einem Frame) und schickt die Extra-Items des Arsenals nicht mehr erneut an alle Spieler. Das Server-Log nennt die Dauer jedes Neuladens und Anwendens (`QM_Config_Reloaded`, `QM_Config_Applied`).

[Hinzugefügt] Beim Serverstart schreibt Quartermaster jedes Loadout ins Log, das Items enthält, die keine geladene Mod mitbringt (`QM_Loadout_ItemsMissing`, mit den Namen der Items). So erfährt es der Admin vor dem ersten Spieler an der Kiste. Die Loadouts werden weiter angeboten.

[Geändert] Ein Loadout mit Items, die sich nicht anlegen lassen (ihre Mod ist nicht geladen oder es ist kein Platz), wird jetzt trotzdem genommen: Alles andere wird angelegt, der Spieler bekommt einen Hinweis mit dem Loadout, der Zahl und den Namen der übersprungenen Items („Nicht angelegt (1, Mod nicht geladen oder kein Platz): …“), und das Server-Log nennt sie (`QM_Locker_Applied`, „skipped …“). Dasselbe gilt für Grundausstattungen. Die neue Einstellung `locker.strictApply` („Strenge Loadouts“, Standard aus) stellt das alte Verhalten wieder her: Das Loadout wird ganz oder gar nicht angelegt.

[Geändert] loadouts.json und roles.json speichern jedes Loadout und jede Grundausstattung als lesbares `gear`-Objekt (die Items, ihre Plätze und Speicher) statt nur als Loadout-Text des Spiels. Vorhandene Dateien werden beim ersten Start umgewandelt; der alte `data`-Text bleibt für ein Release daneben stehen, damit ein Server noch auf 1.9.6 zurückgehen kann. Versorgungskosten und die Item-Liste im Kisten-Menü kommen aus `gear`.

[Hinzugefügt] Grundausstattung ohne Rollen: Bei ausgeschalteten QM-Rollen können Spieler trotzdem die QM-Grundausstattung statt der vollen Ausrüstung des Szenarios bekommen (Einstellung `kits.withoutRoles`, „Grundausstattung ohne Rollen“, standardmäßig an; ausgegraut, solange Rollen an sind). Sie spawnen mit ihrer Kleidung, den unten gewählten Items und den `baseKitItems` für alle Rollen.

[Hinzugefügt] Items der Grundausstattung: Drei Schaltflächen auf der Einstellungsseite, Karte, Kompass und Funkgerät (`kits.map`, `kits.compass`, `kits.radio`, alle standardmäßig an), entscheiden allein, ob eine Grundausstattung Karte, Kompass und Handfunkgerät hat: Aus gibt keines, auch wenn baseKitItems eines nennt; An gibt genau eines (das aus baseKitItems, sonst das eigene des Soldaten, sonst das erste aus dem Arsenal der Fraktion), eine Karte in baseKitItems kommt also nicht mehr doppelt. baseKitItems ist für alles andere da. Einschalten schaltet das Item auch im Arsenal für alle ein, selbst wenn eine Regel an anderer Stelle es sperrt.

[Hinzugefügt] Uniformen auf der Setup-Seite, in zwei Schritten je spielbarer Fraktion: „Uniform-Fraktion (US)“ wählt, wessen Uniformen die Fraktion trägt (die eigenen oder die einer beliebigen Fraktion des Modsets, auch einer, die nicht in der Mission ist), „Uniform-Set (US)“ eines der Sets dieser Fraktion (zum Beispiel Bundeswehr-Tropentarn auf US-Seite). Beides sind Auswahllisten, lange Listen laufen nicht mehr über. Darüber schaltet „Fraktions-Uniformen überschreiben“ (`camo.override`, standardmäßig aus) die Auswahl ein: Jeder Spawn der Fraktion kommt als passender Soldat des Sets, mit QM-Rolle und auch ohne (Grundausstattung), und das Deployment-Menü zeigt diesen Soldaten. Die Soldaten behalten ihre Fraktion. Aus bringt die Soldaten des Szenarios und der Rollen zurück; die Auswahl bleibt in `camo.sets` gespeichert. Die Seite schreibt die Soldaten der Rollen nicht mehr in die roles.json um. Eine andere Uniform-Fraktion füllt die Set-Liste darunter sofort mit deren Sets.

[Geändert] Item-Regeln folgen der Prefab-Vererbung: Die nächstliegende Regel gewinnt. Ein eingeschaltetes Item ist freigegeben, auch wenn ein Eltern-Prefab gesperrt oder ausgeschaltet ist (zum Beispiel GRS_Stranddhogg_Coyote unter gesperrtem GRS_Stranddhogg_Base), und ein ausgeschaltetes bleibt gesperrt, auch wenn ein Eltern-Prefab erlaubt ist. Arsenal-Auswahl, Kisten, Waffenständer, andere Arsenal-Menüs und der Inventarwächter zeigen und prüfen dasselbe Ergebnis. „Warum ist das aus?“ nennt das Eltern-Prefab, dessen Regel entschieden hat.

[Geändert] Für alle eingeschaltete Items gewinnen bei Spielern ohne Profil (Rollen aus oder kein Whitelist-Profil) jetzt auch gegen ein Aus auf ihrem Eltern-Prefab.

## [1.9.6] - 2026-12-10

Feature-Release: QM-Rollen lassen sich abschalten. Mit `roles.enabled` aus ist Quartermaster eine einfache Arsenal-Steuerung: Der Game Master legt in der Arsenal-Auswahl fest, was in den Kisten liegt, für alle, ohne Rollen, Profile oder JSON-Arbeit. Units, die Rollen wollen, behalten sie wie bisher. Außerdem: Lange Loadouts funktionieren wieder, der Game Master sieht, warum ein Loadout scheitert, das Arsenal lässt sich in einem Schritt freigeben, und die Arsenal-Auswahl sortiert Items unter der richtigen Mod ein.

[Behoben] Loadouts mit mehr als etwa 8.000 Zeichen (zum Beispiel ein volles Sanitäter-Loadout) ließen sich nicht nehmen: „Die Ausrüstung konnte nicht angelegt werden“, im Server-Log stand „loadout string is not readable“. Der Text wurde nach 8191 Zeichen abgeschnitten. Loadouts werden jetzt in jeder Länge vollständig gelesen.

[Hinzugefügt] Lässt sich ein Loadout nicht nehmen, sieht der Game Master den Grund in einem Satz: ein Item, das es auf diesem Server nicht gibt, weil seine Mod nicht geladen ist (mit dem Namen des Items), ein Item, das nicht passt, ein Loadout für eine andere Soldatenart oder eine andere Fraktion. Spieler sehen weiter die kurze Meldung; der vollständige Bericht steht im Server-Log (`QM_Locker_ApplyFailed`).

[Hinzugefügt] loadouts.json merkt sich die Dateinamen der Items jedes Loadouts (`itemNames`), geschrieben beim Speichern und beim Laden auf einem Server, der die Mods hat. Bestehende Loadouts bekommen sie beim ersten Start mit 1.9.6.

[Hinzugefügt] Arsenal freigeben: Der Quartiermeister-Dialog in der Werkzeugleiste hat den neuen Knopf „Arsenal freigeben“. Er schaltet jedes Item für alle an, für alle Fraktionen, für die Seite der gewählten Fraktion (die mit ihr befreundeten Fraktionen) oder nur für die gewählte Fraktion, und entfernt für diese Items die Rolleneinstellungen der Arsenal-Auswahl. Ein zweiter Schritt nennt die Fraktionen und fragt, bevor sich etwas ändert; arsenal.json wird mit Sicherung gespeichert. Die Rollenkategorien aus whitelist.json gelten weiter.

[Hinzugefügt] Loadout-Verwaltung: „Rolle ändern“ legt fest, für welche Rolle ein Loadout ist, eine Rolle der Fraktion nach der anderen und dann alle Rollen. Die Verwaltungsansicht zeigt die Rolle jedes Loadouts.

[Hinzugefügt] Einstellung `roles.enabled` („QM-Rollen“ auf der Einstellungsseite, Standard an). Aus: keine QM-Rollen; das Einsatzmenü zeigt die Rollen des Szenarios, Spieler spawnen ohne QM-Grundausrüstung, jeder Spieler darf jedes Item nehmen außer den für alle ausgeschalteten, und die Kiste bietet jedes Loadout der Fraktion an, ohne eine Rolle zu vergeben. Wieder angeschaltet, gelten die Rollen ab dem nächsten Spawn.

[Behoben] Die Arsenal-Auswahl hat viele Items unter einer Mod einsortiert, die sie nur verändert (zum Beispiel Vanilla-Magazine unter SHS Modular Framework). Ein Item steht jetzt unter der Mod, in der seine Datei liegt; Items, die von Vanilla-Prefabs erben, bleiben unter ihrer eigenen Mod. Die Schalter in arsenal.json bleiben erhalten.

[Geändert] Fraktionsnamen tragen ihren Schlüssel, zum Beispiel „Bundeswehr (BWAR)“, in der Arsenal-Auswahl, der Rollenverwaltung und der Einrichtungsseite, weil eine Mission zwei Fraktionen denselben Namen geben kann.

## [1.9.5] - 2026-12-10

1.9.4, noch einmal veröffentlicht. Nach dem Upload von 1.9.4 hat der Workshop Quartermaster an dedizierte Server in keiner Version mehr ausgeliefert („Addon has dependencies which are not supported on any platform!“); der Inhalt ist derselbe wie in 1.9.4.

[Behoben] Dedizierte Server können Quartermaster wieder herunterladen und starten.

## [1.9.4] - 2026-12-10

Kisten und Loadout-Editoren zeigen wieder Items, auch wenn in der Arsenal-Auswahl viele Items ausgeschaltet sind. Fahrzeug-Limits, Extra-Items pro Spieler und das Coalition Squad Interface kommen im nächsten Feature-Release.

[Behoben] Waren in der Arsenal-Auswahl etwa 480 oder mehr Items ausgeschaltet, sahen Spieler gar keine Items mehr: Kisten blieben leer, und der Bacon Loadout Editor meldete „This Arsenal doesn't seem to have items!“. Die Item-Regeln für jeden Spieler wurden beim Spieler nach 8191 Zeichen abgeschnitten, dem Rollenprofil fehlten so die erlaubten Kategorien. Die Regeln kommen jetzt vollständig an, egal wie viele Items ausgeschaltet sind.

[Geändert] Die Item-Regeln gehen in Teilen an den Spieler. Das Server-Log nennt ihre Länge (`QM_Rules_Sent`), das Log des Spielers, was ankam (`QM_Rules_Received`) und warum Items verborgen sind (`QM_Rules_Survey`); das Server-Log zeigt beim Start dieselbe Zählung für das Standardprofil, so lassen sich beide vergleichen.

## [1.9.3] - 2026-12-10

Das Kisten-Menü öffnet auch ohne Ausrüstungen. Fahrzeug-Limits, Extra-Items pro Spieler und das Coalition Squad Interface rücken auf 1.9.4.

[Behoben] Mit `locker.menu` fehlte „Kiste öffnen“ an Kisten ohne gespeicherte Ausrüstung, Spieler kamen so nicht an die Gesichtswahl. Das Menü öffnet jetzt auch dort, sagt, dass noch keine Ausrüstung gespeichert ist, und bietet die Gesichtswahl und, wer speichern darf, die Verwaltung.

[Behoben] Der Filter im Inhaltsbrowser und der Attribut-Reiter der Kiste hießen seit 1.9.2 „QM-Hauptkonfiguration“; sie heißen wieder „Quartiermeister“.

[Behoben] Die Spieleinstellungen zeigen „QM-Hauptkonfiguration“ vor „QM-Setup (Rollen)“.

## [1.9.2] - 2026-12-10

Die Game-Master-Seiten speichern sich selbst. Fahrzeuglimits, Extra-Items pro Spieler und das Coalition Squad Interface rutschen auf 1.9.3.

[Geändert] Das Vanilla-„Speichern und schließen“ der Spieleinstellungen schreibt jetzt quartermaster.json auf dem Server (alte Datei als `quartermaster.json.bak`). Der Knopf „Auf Server speichern“ im Quartiermeister-Dialog der Toolbar entfällt: Er wurde leicht übersehen, und nur live geänderte Werte gingen verloren.

[Geändert] Auch die Setup-Seite wird mit „Speichern und schließen“ übernommen; die Zeile „Setup anwenden“ entfällt. Die Seite öffnet mit dem aktuellen Stand (der Tarnsatz, den die Rollen der Fraktion nutzen, das aktuelle Funkgerät), und nur Antworten, die davon abweichen, werden geschrieben.

[Geändert] roles.json.bak wird einmal pro Mission geschrieben, bei der ersten Änderung über die Setup-Seite oder die Rollenverwaltung; ein zweites Speichern behält so die Datei, wie sie vor der ersten Änderung war.

[Geändert] Die beiden Seiten heißen „QM-Hauptkonfiguration“ (quartermaster.json) und „QM-Setup (Rollen)“ (roles.json), damit der Reiter sagt, welche Datei er ändert.

[Hinzugefügt] `spawn.radioBackpack` und die Game-Master-Rechte (`gm.rights`, je ein Schalter für Spinde bearbeiten, Rollen ändern und QM-Einstellungen; nur für Admins) auf der Seite QM-Hauptkonfiguration.

[Behoben] Das Übernehmen der Setup-Seite liest quartermaster.json nicht mehr neu ein. Bisher gingen dadurch Einstellungen verloren, die auf der Hauptkonfiguration nur live geändert waren.

## [1.9.1] - 2026-12-10

Einrichtung im Game Master, das Kisten-Menü und das Quartiermeister-Arsenal.

[Hinzugefügt] Textsuche in Arsenalkisten: Ein Suchfeld über der Itemliste blendet jedes Item aus, dessen Name den Text nicht enthält, in der Sprache des Spiels; sie lässt sich mit dem Kategoriefilter kombinieren. Die Kiste baut sich neu auf, sobald man beim Tippen kurz innehält; Enter übernimmt die Suche sofort und gibt die Maus zum Nehmen frei.

[Hinzugefügt] Kategorieleiste in Arsenalkisten: Eine Spalte links neben der Kiste mit einem Knopf je Kategorie mit Items in den offenen Kisten („Alle“, „Gewehre“, „Munition“ usw.); ein Klick wählt sie, Strg+F oder L3 verschiebt die Markierung durch dieselbe Leiste.

[Hinzugefügt] Kisten-Menü (`locker.menu` in der quartermaster.json, standardmäßig aus): Eine Aktion, „Kiste öffnen“, öffnet ein Menü, das jeweils eine Ausrüstung zeigt, mit Name, Kosten, einer 3D-Figur des Soldaten in dieser Ausrüstung und den Items, gruppiert wie im Arsenalfilter. Q/E, die Schultertasten oder die Pfeile blättern durch die Ausrüstungen, Enter oder A nimmt eine. Ist das Menü an, fallen die Aktionen „Ausrüstung nehmen“ an der Kiste weg; Speichern, Grundausstattung, Überschreiben und Löschen bleiben.

[Hinzugefügt] Quartiermeister-Einstellungen im Game Master: Der Vanilla-Dialog der Spieleinstellungen bekommt eine Seite „Quartiermeister“ mit den einfachen Werten der quartermaster.json (Kostenmodus, Kisten-Menü, Arsenal-Wache, feindliche Waffen und Kleidung, Rollensperre, Rechte zum Speichern und mehr); Änderungen gelten sofort. Ein Knopf „Quartiermeister“ in der Editor-Werkzeugleiste bietet „Auf Server speichern“ (schreibt die quartermaster.json, die alte bleibt als `.bak`) und „QM-Dateien neu laden“ (liest alle QM-Dateien ohne Neustart neu; eine Datei mit Fehler wird nicht geladen, der alte Stand bleibt). Wer sie sieht: `gm.settingsAccess` (Standard `admin`, `both` zusätzlich Game Master mit dem Recht `settings`, oder `none`).

[Hinzugefügt] Setup-Seite „Quartiermeister-Setup“ daneben: der Rollenkatalog (eigene Rollen behalten oder die 10 Standard-Rollen) und, je spielbarer Fraktion mit mehreren Tarnmustern im Soldatenkatalog, das Tarnmuster (zum Beispiel Bundeswehr Flecktarn oder Tropentarn, US Regular oder Green Berets). „Setup anwenden“ schreibt die roles.json (die alte als `roles.json.bak`), wählt für jede Rolle den passenden Soldaten nach Namen, lädt sie sofort und meldet, wie viele gespeicherte Ausrüstungen auf geänderten Soldaten liegen. „Funkgerät für alle Rollen“ ist eine Auswahlliste mit jedem Handfunkgerät aus den Arsenalen der geladenen Mods (zum Beispiel dem MPU5 mit GRS); das gewählte Funkgerät ersetzt das, mit dem die Soldaten spawnen, und wird auf die Gruppenfrequenz gestimmt.

[Hinzugefügt] `arsenal.sidearmForAll`: Jedes Whitelist-Profil darf Pistolen nehmen.

[Hinzugefügt] Game-Master-Attribut „QM: Ständer zeigt“ an Waffenständern: Man wählt eine Rolle, und der Ständer zeigt nur, was diese Rolle in der Fraktion des Ständers nehmen darf; den Rest tauscht er binnen weniger Sekunden aus. Zusammen mit den Vanilla-Attributen Fraktion und Waffentypen ergibt das zum Beispiel einen Ständer mit Bundeswehr-Gewehren für Scharfschützen. Gilt bis zum Neustart.

[Hinzugefügt] `arsenal.gmSeesAll` (standardmäßig aus): Ist es an, sieht und nimmt ein Game Master jedes Item; aus gelten für den Game Master die Regeln seiner Rolle wie für jeden Spieler.

[Hinzugefügt] `deploy.roleOnMap` (standardmäßig an): Spieler wählen ihre Rolle nur einmal, auf der Karte beim Spawnpunkt. Beim Fraktionsbeitritt wird die erste freie Rolle vorausgewählt, das erste Einsatzmenü fragt nicht mehr nach der Rolle. Ist keine Rolle frei, erscheint die Liste wie bisher.

[Hinzugefügt] `baseKitItems` in der roles.json: Items, die jeder Spieler einer Rolle (oder aller Rollen, auf oberster Ebene) zusätzlich zur Grundausstattung bekommt, mit Anzahl und Fraktion, zum Beispiel Karte, Kompass und das Funkgerät der Einheit. Ein Item ohne Platz meldet das Log als `QM_BaseKit_NoRoom`.

[Hinzugefügt] Ausrüstungsverwaltung im Kisten-Menü für alle, die Ausrüstungen speichern dürfen: „Verwalten“ (Ansicht-Taste, Tab) zeigt jede Ausrüstung der Fraktion, auch ausgeschaltete; man verschiebt sie in der Angebotsreihenfolge nach oben oder unten, schaltet sie aus oder ein, benennt sie um oder löscht sie (zweimal drücken). Die loadouts.json bekommt das Feld `active`; die Kisten aller Spieler aktualisieren sich sofort.

[Hinzugefügt] Arsenal-Browser im Game Master („Arsenal-Itemauswahl“ im Quartiermeister-Dialog der Werkzeugleiste): jedes Item aus den Arsenalkatalogen der geladenen Mods, sortiert nach Mod, dann Fraktion, dann Kategorie, dann Item. Ein Item, eine Kategorie oder eine ganze Mod lässt sich je Fraktion für alle oder für ein Whitelist-Profil (Y) an- oder ausschalten. „An“ für alle legt das Item in die Kiste der Fraktion und überlässt die Wahl den Rollenprofilen; „an“ für ein Profil gibt es für diese Rolle frei. Ein Item, das die Kiste der Fraktion noch nicht hat, kommt mit passender Munition hinein. Jeder Schalter gilt sofort und wird in einer neuen Datei gespeichert, der `arsenal.json`, die QM über die whitelist.json legt (die QM nie umschreibt). „Standard“ (R3, V) gibt das Item an die whitelist.json zurück und nimmt Items, die der Browser hinzugefügt hat, wieder aus der Kiste. Eine Suche (Menü, X) filtert nach Name oder Dateiname, in einer Kategorie oder über die ganze Mod, und „Alle an/aus“ schaltet dann alle Treffer; V (R3) gedrückt halten setzt alle angezeigten Items auf die Whitelist zurück. Das gewählte Item erscheint wie im Arsenal; ein angeschaltetes Item, das trotzdem aus ist (`[!]`), nennt die Regel, die es sperrt. Mit Controller bedienbar. Aus der whitelist.json entfernte Zusatz-Items verschwinden jetzt auch bei „QM-Dateien neu laden“ aus den Kisten, statt bis zum Neustart zu bleiben.

[Hinzugefügt] Rollenverwaltung im Game Master („Rollenverwaltung“ im Quartiermeister-Dialog der Werkzeugleiste, Menü-Taste oder X): die Rollen der roles.json in der Reihenfolge des Einsatzmenüs. Hoch und runter wählen eine Rolle, A (Enter) bearbeitet sie: Name (eintippen), Fraktion oder alle Fraktionen, Symbol im Einsatzmenü, Limit, Soldat (aus dem Soldatenkatalog der Fraktion; bei einer Rolle für alle Fraktionen je Fraktion, LB/RB wählen die Fraktion), nur durch Game Master, aktiv, mit dem Soldaten rechts als Vorschau. Links und rechts ändern einen Wert. „Arsenal-Items dieser Rolle“ öffnet die Arsenal-Itemauswahl mit dem Profil der Rolle. Y (F) legt eine neue Rolle als Kopie der gewählten an, direkt darunter, mit eigener Kopie des Arsenal-Profils; X (R) schaltet eine Rolle an oder aus; LB/RB (Q/E) verschieben sie; R3 (V) zweimal gehalten löscht sie. Gespeicherte Spind-Loadouts, die nur zur gelöschten Rolle gehören, werden abgeschaltet, nicht gelöscht. Jede Änderung landet sofort in der roles.json (die erste einer Mission behält `roles.json.bak`) und erreicht jeden Spieler binnen einer Sekunde; Spieler behalten ihre Ausrüstung, Spieler einer gelöschten Rolle verlieren die Rolle.

[Hinzugefügt] Gesichtsauswahl im Kisten-Menü: „< Gesicht 3/9 >“ unter der Figur (Steuerkreuz oder Pfeiltasten) wechselt Gesicht und Hautfarbe innerhalb der Fraktion; gilt sofort und nach jedem Spawn, gemerkt je Spieler und Fraktion in `faces.json`. `locker.faceChoice` (Einstellungsseite, Standard an) schaltet sie ab.

[Hinzugefügt] Die Figur im Kisten-Menü und in der Rollenverwaltung dreht sich mit dem rechten Stick oder per Maus-Ziehen.

[Hinzugefügt] Quartiermeister-Arsenal für den Game Master: eine Holz-Waffenkiste mit „QUARTERMASTER / ARSENAL“ auf dem Deckel, mit Vanilla-Arsenal und QM-Kiste darauf; Kisten-Fraktion und Arsenal-Fraktion sind eine Einstellung. Ohne Fraktion bekommt jeder Spieler das Sortiment seiner eigenen Fraktion, so wie die Kiste allen Fraktionen dient.

[Hinzugefügt] Neue QM-Kisten und QM-Arsenale haben unter „Angebotene Rollen“ alle Rollen angehakt; der Game Master hakt ab, was eine Kiste nicht anbieten soll. Alle angehakt gilt als jede Rolle, auch für später hinzugefügte.

[Hinzugefügt] QM-Symbol im Game Master: Werkzeugleisten-Knopf, die beiden Einstellungsseiten, die QM-Kisten im Inhaltsbrowser und auf der Karte und eine eigene Kategorie „Quartiermeister“ in den Eigenschaften von Kisten, Arsenalen, Waffenständern und Spielern.

[Hinzugefügt] Filter „Quartiermeister“ im Inhaltsbrowser (bei den übrigen Eigenschaften, ganz oben): zeigt QM-Kiste und QM-Arsenal ohne Textsuche.

[Hinzugefügt] Mit `arsenal.gmSeesAll` aus gilt ein Game Master auch an der Kiste als Spieler: nur die Loadouts seiner Rolle, und das Loadout einer anderen Rolle bringt deren Rolle mit (`locker.takeAssignsRole`).

[Hinzugefügt] Andere Arsenal-Menüs zeigen nur erlaubte Items: Menüs, die das Vanilla-Arsenal nach seinen Items fragen (zum Beispiel der Bacon Loadout Editor), listen auf dem Rechner jedes Spielers nur, was seine Rolle nehmen darf, wenn `arsenal.guard` auf `remove` steht. Vanilla-Waffenständer geben ein für alle abgeschaltetes Item binnen weniger Sekunden ab.

[Geändert] „Ausrüstung aufnehmen“ heißt jetzt „Ausrüstung in QM speichern“, in allen 13 Sprachen.

[Geändert] Game Master folgen den Item-Regeln ihrer Rolle wie jeder Spieler (Kisten, andere Arsenal-Menüs, Inventarwächter); bisher sahen und nahmen sie alles. `arsenal.gmSeesAll` stellt das alte Verhalten wieder her.

[Geändert] Handfackeln zählen im Arsenalfilter und in der whitelist.json als Ausrüstung (Kategorie `misc`), nicht mehr als Pistolen: Ein Profil, das `pistol` erlaubt, erlaubt keine Handfackeln mehr.

[Behoben] Bundeswehr-Soldaten in Tropentarn (3FT) spawnten mit der automatischen Grundausstattung ohne Karte und Kompass. Die Ursache liegt in der Bundeswehr-Mod: Ihre 3FT-Soldaten legen die Hosentaschen-Items in den Stauraum der Flecktarn-Hose, deshalb spawnt das Spiel keines davon. Mit `baseKitItems` lassen sie sich ergänzen.

[Behoben] Eine von QM geschriebene roles.json behält Soldaten-Prefabs als lesbare Pfade statt nackter GUIDs.

## [1.9.0] - 2026-12-09 (erstes Workshop-Release)

Das erste öffentliche Release von QM Core. Es enthält alles Folgende, auch die Entwicklungsversionen 0.1.0 bis 0.4.0.

Die Einstellungsdatei heißt `quartermaster.json`, damit sie nicht mit der `config.json` des Servers verwechselt wird. Ein Server, der einen Testbuild (0.9.x) mit `Quartermaster/config.json` lief, läuft weiter: QM liest den alten Namen, solange `quartermaster.json` fehlt, und meldet `QM_Config_OldName`; benenne die Datei um.

[Hinzugefügt] Kostenmodi `conflict`, `supplies` und `fixed` für `cost.mode`. `supplies` berechnet den Vanilla-Preis aus Supply-Kisten im Umkreis von 185 m um die QM-Kiste, in jedem Szenario, zum Beispiel in Game-Master-Missionen; `fixed` berechnet den Preis `cost` aus der loadouts.json, aus denselben Kisten. Dabei zählen nur Kisten der eigenen Fraktion, ohne Fraktion oder am Hafen, wie bei Spielern an Vanilla-Supplies. Sind Supplies im Szenario abgeschaltet, sind sie gratis, wie Vanilla-Arsenale.

[Hinzugefügt] Die QM-Kiste hat wie ein Vanilla-Arsenal einen Supply-Verbraucher und -Erzeuger (dieselben Configs, 185 m Reichweite).

[Hinzugefügt] Einstellungen je Kiste: Eine Kiste kann nur eine Fraktion bedienen und nur Ausrüstungen bestimmter Rollen anbieten. Der Game Master stellt das in den Attributen der Kiste ein („Fraktion der Kiste“, „Angebotene Rollen“), Missionsbauer am `QM_LockerComponent` im World Editor. Spieler einer anderen Fraktion sehen nur ausgegraut „Kiste einer anderen Fraktion“, ohne den Namen der Fraktion; wer wegen der Rollen nichts bekommt, sieht „Nur für andere Rollen“. Aufnehmen, Grundausstattung, Überschreiben und Löschen gibt es nur an einer Kiste, die den Spieler bedient.

[Hinzugefügt] Änderungen des Game Masters an Kisten überstehen einen Server-Neustart, der den Spielstand lädt (`-loadSessionSave`); gespeichert in `$profile:Quartermaster/lockers.json`.

[Hinzugefügt] `gm.rights` in der quartermaster.json: `all`, `none` oder eine Liste von Funktionen; `editLocker` steht für die Attribute der Kiste, `changeRole` für die Rolle eines Spielers.

[Hinzugefügt] API: `QM_Api.GetLockerState` und `SetLockerState`, damit andere Persistenz-Mods die Einstellungen der Kiste speichern können.

[Hinzugefügt] Rollen vom Game Master: Das Attribut „QM-Rolle“ am Soldaten eines Spielers gibt ihm sofort eine Rolle und hält ihn darin, bis der GM „Freie Wahl“ wählt; das hebt auch die Rollensperre auf. `gmOnly` in der roles.json verbirgt eine Rolle im Einsatzmenü, bis der Game Master sie vergibt, zum Beispiel Kommandant oder Pilot. `gm.rights`-Funktion `changeRole`.

[Hinzugefügt] Die Spielerliste zeigt für jeden Spieler das Icon seiner QM-Rolle, dasselbe wie im Einsatzmenü, statt des Icons des Fraktions-Soldaten, das sich alle QM-Rollen teilen. `ui.playerListRoles` in der quartermaster.json: `faction` (Standard, wie Vanilla), `all` oder `off`.

[Hinzugefügt] Auf der Kiste steht vorne und auf dem Deckel QUARTERMASTER statt EQUIPMENT, in der Schablonenschrift des Spiels.

[Hinzugefügt] Der Game Master kann die Kiste platzieren („Quartiermeister-Kiste“ im Content Browser), in jedem Spielmodus; Szenarien können sie weiterhin im World Editor setzen. QM fügt sie den platzierbaren Objekten des Game Masters hinzu, ohne Vanilla-Configs zu überschreiben, sodass Ergänzungen anderer Mods erhalten bleiben.

[Hinzugefügt] Spielertexte kommen jetzt aus der String-Tabelle der Mod, in allen 13 Sprachen des Spiels (Deutsch geprüft, die anderen Entwürfe); vorher sah jeder Spieler den englischen Ersatztext.

[Hinzugefügt] Kisten-Loadouts pro Rolle: `roles` in loadouts.json nennt die Rollen, für die ein Loadout gedacht ist, und „Ausrüstung aufnehmen“ trägt die Rolle des Aufnehmenden ein. Standardmäßig bietet die Kiste einem Spieler die Loadouts seiner Rolle und offene Loadouts ohne `roles` an; Spieler ohne QM-Rolle und der Game Master sehen alle. Der Server prüft beim Nehmen erneut.

[Hinzugefügt] `locker.showLoadouts` (`role` oder `all`), `locker.rolelessSeeAll` und `locker.takeAssignsRole` in `quartermaster.json`. Mit `takeAssignsRole` bekommt, wer das Loadout einer anderen Rolle nimmt, auch diese Rolle, mit Rollenlimits und Rollensperre wie im Einsatzmenü; `QM_Api.GetOnRoleChanged()` meldet das.

[Hinzugefügt] Wer ein Kisten-Loadout nimmt, bekommt auch die Magazine aufgefüllt, die schon am richtigen Platz stecken; vorher blieb ein halb leeres Magazin halb leer (Vanilla behält Items, deren Prefab schon passt).

[Hinzugefügt] Kisten-Loadouts im Spiel ändern oder entfernen: Nach dem Nehmen eines Loadouts sieht, wer aufnehmen darf, „Ausrüstung überschreiben“ (die aktuelle Ausrüstung ersetzt es, Name und Rollen bleiben) und „Ausrüstung löschen“.

[Hinzugefügt] `allow` und `deny` in der whitelist.json gelten auch für jedes Prefab, das vom genannten erbt: ein Eintrag für ein Eltern-Prefab gibt alle Kinder frei, zum Beispiel die Animations-Items von BON Action Animations (`AnimationPlayerItem_Base.et`), die der Inventarwächter mit `unclassified: deny` entfernte.

[Hinzugefügt] „Ausrüstung aufnehmen“ fragt den Namen der Ausrüstung in einem Textfeld ab (höchstens 32 Zeichen). Vorgeschlagen wird die QM-Rolle, ohne Rolle der Soldatentyp; bisher bekam eine Aufnahme ohne Rolle einen Vanilla-Platzhaltertext als Namen. Auf der Konsole öffnet das Feld die Bildschirmtastatur.

[Hinzugefügt] Die Kiste listet die Ausrüstungen der eigenen Rolle zuerst, danach die übrigen in Dateireihenfolge; mit `locker.showLoadouts: all` drängen die Kits anderer Rollen die eigenen nicht mehr aus den 12 Plätzen. Eine gespeicherte Ausrüstung, die nicht in die Plätze passt, bringt jetzt eine Meldung an den Spieler und `QM_Capture_NotOffered` im Log, statt stillschweigend in der Kiste zu fehlen.

[Hinzugefügt] Admin-Anleitung (`docs/ADMIN.md`) mit allen Einstellungen von 1.9.0, den Log-Prüfungen und bekannten Grenzen, dazu Beispiele für `quartermaster.json`, `roles.json` und `whitelist.json` in `docs/examples/`.

[Geändert] Während der Wartezeit bleiben die Nehmen-Aktionen aktiv und zählen die Sekunden im Namen herunter („Ausrüstung nehmen: Grenadier (12 s)“); wer zu früh drückt, bekommt „Bitte … Sekunden warten.“ Vorher konnte die ausgegraute Taste nach der Wartezeit durchgestrichen bleiben, bis man wegschaute.

[Entfernt] Das Entwicklungsszenario „QM test (Arland)“ gehört nicht mehr zur Mod und taucht so nicht mehr in den Szenariolisten von Servern und Spielern auf. QM läuft in jedem Szenario; zum schnellen Ausprobieren eignet sich ein Vanilla-Game-Master-Szenario.

[Behoben] Der erste Start legt jetzt auch `whitelist.json` an, ohne Regeln: Hilfezeilen erklären `profiles`, `factionDefaults` und `extraItems`, Admins müssen also nicht mehr das Beispiel kopieren, um die Datei zu finden. Eingeschränkt wird erst, wenn Profile eingetragen sind (`QM_Whitelist_Created`).

[Behoben] Direkt nach dem Spawn konnte die Kiste bis zu 30 Sekunden keine Ausrüstungen zeigen, auch nicht die der eigenen Rolle: Der Server berechnete das Angebot, bevor der neue Charakter dem Spieler zugeordnet war. Er schickt es jetzt eine halbe Sekunde später und protokolliert es (`QM_Locker_OfferSent`).

[Behoben] Game-Master-Szenarien, die ohne spielbare Fraktion starten (Vanilla Game Master Arland, viele PvE-Szenarien), boten keine QM-Rollen an: QM veröffentlichte seine Rollen einmal beim Start, für die Fraktionen, die dann spielbar waren. Jetzt kommen die Rollen einer Fraktion dazu, sobald der Game Master sie spielbar macht (`QM_Roles_FactionPlayable` im Log); Fraktionen, die schon im Einsatzmenü stehen, behalten ihren Platz, sodass sich keine Rolle eines Spielers ändert.

[Behoben] Der Wächter entfernt keine fest verbauten Teile von Kleidung mehr, zum Beispiel Taschen, Holster und Feldflaschenhalter einer ALICE-Weste. Kein Arsenal-Katalog führt sie, daher galten sie mit `unclassified: deny` als unbekannte Items; jetzt gehören sie zu dem Stück, mit dem sie kommen. Das gilt auch für die Teile in den Ausrüstungsplätzen einer Weste (Magazintaschen, Buttpack, Erste-Hilfe-Tasche, Bajonettscheide des Vanilla-US-Soldaten), die direkt am Soldaten hängen; auf dem Gruppenserver wurden sie bei jedem Spawn eines Spielers ohne QM-Rolle entfernt.

[Behoben] Mit `capture.allowed` auf `gm` oder `both` dürfen Game Master jetzt Ausrüstungen aufnehmen, überschreiben und löschen; vorher nur eingeloggte Admins. Der Standard ist jetzt `both`; bestehende quartermaster.json-Dateien behalten ihren Wert.

[Behoben] Erstes Einsatzmenü: Q/E (LB/RB am Controller) blättern durch die Seiten der Rollenliste. Die Liste zeigt 6 Rollen pro Seite, vorher waren Rollen ab der siebten dort nicht erreichbar. Zwei Knöpfe unten zeigen die Tasten und lassen sich auch anklicken.

[Behoben] Die Vorschau im Einsatzmenü zeigt den Charakter der jeweiligen Rolle. In Conflict spawnt jede Rolle als Spielercharakter der Fraktion, deshalb zeigte die Vorschau jede Rolle als Schützen. Jetzt zeigt sie den `characterPrefab` der Rolle, sonst den Charakter, von dem ihr Icon stammt.

[Behoben] Wer das Spiel selbst hostet (oder in Workbench testet), bekam das automatische Basis-Kit statt des Rollen-Kits: Die Waffe in der Hand ließ sich direkt nach dem Spawn nicht austauschen. Das Basis-Kit des Hosts folgt jetzt eine Sekunde später. Der Abgleich nach dem Anlegen meldet auf so einem Host nicht mehr jedes Item als fehlend und überzählig.

[Behoben] Ein Kisten-Loadout scheitert nicht mehr, wenn ein Waffenslot ein Item verweigert, etwa die Granate im Unterlauf-Granatwerfer, solange er nach einem Schuss noch nachlädt: Das Item kommt ins Inventar, der Rest des Loadouts wird angelegt, und 2 Sekunden später wird das Item in die Waffe gesteckt.

[Behoben] Ein bezahltes Kisten-Loadout, das nicht angelegt werden kann (der Spieler behält seine bisherige Ausrüstung), gibt die Supplies zurück.

[Behoben] Die String-Tabellen von QM haben einen eigenen Eintrag im Projekt statt den des Spiels: Vorher nahmen sie den Platz des Spiel-Eintrags ein, was bei manchen Mod-Kombinationen Spieltexte verdecken konnte.

## [0.4.0] - 2026-12-04 (M4 Arsenal-Whitelist)

[Hinzugefügt] Item-Datenbank: Beim Start liest QM die Arsenal-Kataloge aller Fraktionen der Mission (Vanilla und Mods) und ordnet jedes Item einer QM-Kategorie zu, bei Waffen und Magazinen mit Magazinschacht. Das Server-Log zeigt eine Zusammenfassung (`QM_Items_Scanned`).

[Hinzugefügt] Zusätzliche Arsenal-Items pro Fraktion: `extraItems` in `$profile:Quartermaster/whitelist.json` bringt Items anderer Fraktionen oder Mods in die Arsenalkisten einer Fraktion, ohne Compat-Mod. Ein Eintrag ist ein Fraktionsschlüssel (deren ganzes Arsenal), `fraktion:kategorie` (zum Beispiel `RHS_USAF:optic`) oder ein einzelnes Prefab. Quellfraktionen, die nicht in der Mission sind, liest QM aus dem Editor-Fraktionsmanager der geladenen Mods, sodass RHS-Items auch in einer Vanilla-Mission mit US/USSR verfügbar sind.

[Hinzugefügt] Waffen aus `extraItems` bringen ihre passende Munition mit (Magazine, Gurte, Raketen und Granaten, die in eine Mündung der Waffe passen). Mit `:noammo` am Eintrag kommen nur die Waffen, zum Beispiel `RHS_AFRF:launcher:noammo`.

[Hinzugefügt] Item-Regeln pro Rolle: `profiles` und `factionDefaults` in `whitelist.json`. Das Feld `whitelist` einer Rolle nennt ihr Profil; ein Profil gibt Kategorien pro Gruppe frei (`primary`, `secondary`, `ammo`, `attachments`, `clothing`, `equipment`, `radio`, `tools`), eingegrenzt mit `allow` und `deny`; `"ammo": "derived"` erlaubt die Magazine der erlaubten Waffen. Ohne Profil darf eine Rolle nehmen, was das Arsenal ihrer Fraktion bietet.

[Hinzugefügt] Arsenalkisten verweigern Items, die die Rolle nicht nehmen darf, und nennen sie dem Spieler.

[Hinzugefügt] Inventarwächter: Der Server entfernt neu erzeugte Items, die die Rolle nicht tragen darf, egal woher sie kommen (zum Beispiel von einer Loadout-Editor-Mod wie dem Bacon Loadout Editor), und nennt sie dem Spieler. Aufheben vom Boden, von Toten und aus Fahrzeugen bleibt frei, außer `arsenal.guardPickups` ist an. `arsenal.guard` in `quartermaster.json`: `remove` (Standard), `log` (nur protokollieren, was entfernt würde) oder `off`. Der Game Master und QMs eigene Loadouts sind ausgenommen.

[Hinzugefügt] Arsenalkisten blenden die Items aus, die die Rolle nicht nehmen darf (bei `arsenal.guard` `remove`). Die Regeln jedes Spielers werden einmal nach dem Spawn ausgewertet, dadurch öffnen sich Kisten für eingeschränkte Rollen schneller.

[Hinzugefügt] Sanitätsmaterial außerhalb der Arsenal-Kataloge (zum Beispiel aus Mods) wird als `medical` erkannt: Verbrauchsmaterial mit Heilwirkung und Sanitätstaschen. Die Feldflasche bleibt `misc`.

[Hinzugefügt] Nach jedem Spawn prüft der Server einmal, was der Charakter trägt, und entfernt, was die Rolle nicht haben darf (Vanilla oder gespeicherte Arsenal-Loadouts, Ausrüstung, die andere Mods beim Spawn verteilen). QMs eigene Grundausstattungen und Kisten-Loadouts sind ausgenommen.

[Hinzugefügt] Die Vanilla-Kistenaktion zum Speichern des Loadouts ist ausgeblendet, solange die Fraktion des Spielers QM-Rollen hat: QM ersetzt das gespeicherte Loadout im Einsatzmenü durch seine Rollen, Speichern bewirkte also nichts. Nutze stattdessen die Quartiermeister-Kiste.

[Hinzugefügt] `arsenal.enemyWeapons` und `arsenal.enemyClothing` in `quartermaster.json` (`allow` als Standard, `block`): sperren Waffen samt Munition sowie Uniformen, Westen und Helme einer feindlichen Fraktion für jede Rolle, aus jeder Quelle, auch aufgehobene Beute (auch bei ausgeschaltetem `arsenal.guardPickups`). Ein Item gilt als feindlich, wenn der Katalog der eigenen Fraktion es nicht führt und der einer feindlichen Fraktion schon; ein `allow` im Rollenprofil, das das Prefab nennt, hat Vorrang. Kisten blenden diese Items aus.

[Hinzugefügt] `max` in den Gruppen von `whitelist.json` begrenzt, wie viele Exemplare eines Prefabs eine Rolle tragen darf, zum Beispiel `"max": { "<Splittergranaten-Prefab>": 2 }`. Gezählt wird alles, was der Charakter trägt, auch ein Magazin in der Waffe. Wer mehr aus der Kiste nehmen will, bekommt eine Meldung; ein Item, das auf anderem Weg kommt (andere Mods, Aufheben bei `arsenal.guardPickups`), wird entfernt. Grundausstattungen und Kisten-Loadouts dürfen mehr enthalten; der Game Master hat kein Limit.

[Hinzugefügt] Sanitätsmaterial aufgeteilt in IFAK und Sanitäter: Die Profilkategorie `medical_ifak` gibt die IFAK-Items frei (Verband, Tourniquet, Morphin; mit ACE auch Epinephrin, Chest Seal, NCD-Kit, King LT, Sauerstoffmaske, Riechsalz), `medical_medic` (wie `medical`) gibt alles Sanitätsmaterial frei. `whitelist.json` nimmt die IFAK-Liste aus `medicalIfak` (fehlt sie, gilt eine eingebaute Liste) und eine Gruppe `everyone`, die jedes Profil bekommt, zum Beispiel `{ "categories": ["medical_ifak"] }`.

[Hinzugefügt] `arsenal.medicalKits` in `quartermaster.json` (Standard `true`): `false` nimmt die Sanitätstasche (Medic Bag) für alle Rollen außer dem Game Master aus jedem Arsenal. Verbände, Tourniquets und anderes Sanitätsmaterial bleiben.

[Hinzugefügt] Kategoriefilter in Arsenalkisten: Strg+F (Gamepad: linken Stick drücken) schaltet durch Alle, Gewehre, Maschinengewehre, Scharfschützengewehre, Raketenwerfer, Pistolen, Munition, Granaten, Sanität, Anbauteile, Kleidung und Ausrüstung. Eine Waffengruppe zeigt auch die Munition, die zu ihren Waffen passt; eine Gruppe, deren Waffen alle ausgeblendet sind, wird übersprungen. Gruppen ohne Items in der Kiste werden übersprungen; der Filter setzt sich zurück, wenn das Inventar öffnet. Ist der Spieler Game Master und würden Kisten Items ausblenden, zeigen Kistentitel und Filterknopf „GM: voller QM-Zugriff“; wirst du Game Master oder hörst damit auf, sagt dir ein Popup, was Kisten zeigen.

[Hinzugefügt] Item-Regeln aus anderen Mods: `sources.itemRules` in `quartermaster.json` wählt einen registrierten `QM_ItemRuleProvider` (siehe docs/API.md); QM setzt die Regeln weiterhin in Kisten, bei der Entnahmeprüfung und im Inventarwächter durch. Fehlt die genannte Quelle, entscheidet `sources.itemRuleFallback`: `lockAll` (Standard, jedes Item verweigert), `qm` (whitelist.json) oder `unfiltered`.

[Hinzugefügt] Lose Zweibeine (zum Beispiel das RHS-Harris-Zweibein) gelten als `bipod` statt `attachment`, sodass ein Profil sie einzeln freigeben kann; die Filtergruppe Anbauteile zeigt sie weiterhin.

## [0.3.0] - 2026-12-03 (M3 Rollen und Spawn-Regeln)

[Hinzugefügt] `roles.json` in `$profile:Quartermaster/`, beim ersten Start mit dem Standardkatalog angelegt (Truppführer, Teamführer, Schütze, MG-Schütze, Grenadier, Sanitäter, Funker, Pionier, Panzerabwehr, Zielfernrohrschütze; Fraktion `*` = jede spielbare Fraktion).

[Hinzugefügt] QM-Rollen ersetzen die Vanilla-Loadouts einer Fraktion im Einsatzmenü, auch für Spieler in einer Gruppe in Conflict. Bis zu 64 Rollenplätze; die Namen nutzen die Rollentexte des Spiels und erscheinen so in jeder Spielsprache.

[Hinzugefügt] Grundausstattung beim Spawn: `baseKits` (ein Loadout-String pro Fraktion) pro Rolle in `roles.json`, sonst automatisch: Oberteil, Hose, Schuhe, Funkgerät, Karte und Kompass des gespawnten Charakters; alles andere wird entfernt.

[Hinzugefügt] Rollenkennzeichen: `vanillaRole` gibt dem Charakter das Spezialistenkennzeichen des Spiels (Sanitäter: `ROLE_MEDIC`, Pionier: `ROLE_SAPPER`), auch nach einem Loadout aus der Kiste.

[Hinzugefügt] Icons im Einsatzmenü pro Rolle aus dem Charakterkatalog der Fraktion (`iconLabel`).

[Hinzugefügt] Rollenlimits (`roles.limitScope`: `none`, `group`, `faction`; `limit` pro Rolle in `roles.json`) und Rollensperre nach dem ersten Spawn (`roles.lockAfterFirstChoice`, standardmäßig an, bleibt über Reconnects bis zum Serverneustart). Volle oder gesperrte Rollen verschwinden aus dem Einsatzmenü, das sich jetzt auch im geöffneten Zustand aktualisiert; der Server verweigert sie ebenfalls.

[Hinzugefügt] Kistenaktion „Als Grundausstattung speichern: <Rolle>“: Admins (`capture.allowed`) speichern ihre aktuelle Ausrüstung als Grundausstattung ihrer Rolle für ihre Fraktion.

[Hinzugefügt] Spawn-Regeln (`spawn` in `quartermaster.json`): `respawnPoints` und `joinPoints` nennen die Entity-Namen der Vanilla-Spawnpunkte, die Spieler für Respawns und für ihren ersten Spawn seit dem Serverstart nutzen dürfen (`*` am Ende passt auf ein Präfix, etwa `QM_Spawn_North_*`). Einsatzmenü und Karte zeigen nur diese Punkte, der Server verweigert andere (`QM_Spawn_Refused`). Eine Fraktion ohne einen gelisteten Punkt behält alle ihre Punkte. Ohne Listen ändert sich nichts. Das Missionsheader-Feld `m_sQM_RespawnPoints` überschreibt `respawnPoints`.

[Hinzugefügt] Spawns am Funkrucksack (`spawn.radioBackpack`): `group` (Standard, nur das Funkgerät eines Mitglieds der eigenen Gruppe), `faction` (Vanilla) oder `off`. Aufgestellte Funkgeräte, Spieler-Spawnpunkte und Funkfahrzeuge behalten ihre Vanilla-Regeln.

[Hinzugefügt] Funk-Neueinstellung (`radio.retuneAfterLoadout`, standardmäßig an): Nach einer Grundausstattung oder einem Kisten-Loadout und nach dem Wechsel in eine andere Gruppe wird das Funkgerät wieder auf die Gruppenfrequenz gestellt (Vanilla stellt nur beim Spawn ein). Funktioniert mit Vanilla-Gruppen und mit Gruppen-Mods, die diese nutzen.

[Hinzugefügt] Schnellleiste: „Ausrüstung aufnehmen“ und „Als Grundausstattung speichern“ merken sich auch die Items in den Schnellplätzen 5–10 (`quickSlots` in `loadouts.json` und `roles.json`); nach dem Loadout oder dem Spawn mit Grundausstattung liegen sie wieder auf denselben Plätzen. Der Vanilla-Loadout-String speichert die Schnellleiste nicht.

[Hinzugefügt] Öffentliche API für andere Mods (`QM_Api`, docs/API.md): Rollen- und Ausstattungsquellen können aus einer anderen Mod kommen (`sources.roles`, `sources.kits` in `quartermaster.json`, Standard `qm`); Abfragen für Rolle und Sperre eines Spielers; Ereignisse für Rollen-Spawn, Rollensperre, angewendete Grundausstattung und angewendetes Loadout. Ist eine eingestellte Quelle nicht registriert, wird das protokolliert (`QM_Source_Missing`) und QM nutzt die eigene.

## [0.2.0] - 2026-12-02 (M2 Loadout-Kiste)

[Hinzugefügt] `quartermaster.json` und `loadouts.json` in `$profile:Quartermaster/`, beim ersten Start mit Standardwerten angelegt, eingerückt geschrieben.

[Hinzugefügt] Kiste mit bis zu 12 Plätzen: „Ausrüstung nehmen: <Name>“ bietet die Loadouts der Fraktion des Spielers an; „Ausrüstung aufnehmen“ speichert die aktuelle Ausrüstung in `loadouts.json` (wer erfassen darf: `capture.allowed`).

[Hinzugefügt] Abklingzeit pro Spieler (`locker.defaultCooldownSec` oder `cooldownSec` pro Loadout).

[Hinzugefügt] Kostenmodi Auto und Free: In Conflict zieht Auto die Vanilla-Versorgungskosten vom Vorrat der Basis ab, in der die Kiste steht (die Basis muss der Fraktion des Spielers gehören); außerhalb einer Basis wird das Loadout verweigert.

[Hinzugefügt] Spielerhinweise als Hints, Texte auf Englisch und Deutsch.

[Hinzugefügt] Startparameter `-qmSelfTest`: serverseitiger Selbsttest ohne Spieler.

[Behoben] Das Loadout einer anderen Rolle zu nehmen (Grenadier auf einem leichten Panzerabwehrschützen) brach auf halbem Weg ab und ließ den Charakter halb angezogen zurück. QM entfernt jetzt zuerst nicht gelistete Items, bevor neue hinzukommen, nennt den fehlgeschlagenen Platz im Log und stellt die vorherige Ausrüstung wieder her, wenn ein Schritt scheitert.

[Entfernt] M1-Testregel, die Maschinengewehre in Arsenalen verweigerte.

## [0.1.0] - 2026-12-02 (M1 Prototyp)

[Hinzugefügt] Loadout-Anwendung: erfasst Vanilla-Loadout-Strings und wendet sie auf dem Server über die aktuelle Ausrüstung an, mit Fraktionsprüfung, Prüfung des Charakter-Prefabs, Zurücksetzen des Rollenkennzeichens und einem Soll-Ist-Vergleich.

[Hinzugefügt] Test-Kiste als Prefab mit „Ausrüstung aufnehmen“ und „Ausrüstung nehmen“ (1 Sekunde halten).

[Hinzugefügt] Serverseitige Entnahmeprüfung im Arsenal (`RpcAsk_ArsenalRequestItem_`), M1-Testregel: keine Maschinengewehre.

[Hinzugefügt] Testszenario „QM test (Arland)“ für einen lokalen dedizierten Server.

[Geprüft] Gate 1 auf einem lokalen dedizierten Server mit echtem Client bestanden: Ein auf einem Charakter-Prefab erfasstes Loadout lässt sich mit allen Items auf ein anderes anwenden; die Entnahmeprüfung verweigert auf dem Server.

[Hinzugefügt] Repository-Grundgerüst: README, Lizenzhinweis, Haftungsausschluss, Änderungsprotokoll, Git-Einstellungen, CLAUDE.md, Übersetzungstabelle.

[Hinzugefügt] Design 1.1 in docs/DESIGN.md (1.0 eingefroren am 1. Dezember 2026; 1.1 ergänzt Console-first-Bedienung, den API-Abgleich mit den Vanilla-Skripten und den Release-Umfang 9.0.0 = M1 bis M5).
