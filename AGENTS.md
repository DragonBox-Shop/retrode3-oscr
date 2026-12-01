# Retrode3 OSCR: Entwicklungs- und Integrationsregeln

Dieses Repository enthaelt `retrode3-cli`, `retrode3-corectl`,
die Linux-HAL, Core-ABIs und dynamische Sanni-basierte `.so`-Cores.
OS-/Debian-/Web-Integration gehoert nach `DragonBox-Shop/retrode3`,
Kernel/Timing nach `retrode3-kernel`, U-Boot nach `retrode3-uboot`,
Hardwareunterlagen nach `retrode3-hardware`.

## Branch- und Tag-Politik

- **`develop` ist der gemeinsame Entwicklungsbranch fuer alle Cores.**
  Neue und unfertige Funktionen und Experimente werden dort entwickelt;
  ein beliebiger HEAD muss weder kompilieren noch funktionieren. Andere
  Entwickler duerfen den neuesten HEAD nicht als stabile Basis annehmen.
- **Tags markieren abgeschlossene, grundlegend gepruefte gemeinsame
  Commits.** Jeder Tag bezieht sich auf den gesamten Quellbaum, nicht
  auf einen einzelnen Plugin-Fortschritt. Vorher soll der betreffende
  Stand baubar und fuer seinen zugesagten Umfang getestet sein. Noch
  nicht vollstaendig hardwaregetestete Funktionen duerfen Fehler haben,
  duerfen aber keine unkontrollierten Cartridge-/RAM-/Flash-Writes erlauben.
  Tags unveraenderlich halten; bevorzugt annotierte Tags.
- **Debian-Pakete aus exakt fixierten Branch-Commits bauen.** Der
  explizite Paketlauf verwendet `develop` fuer testing und `master` fuer
  stable; Tags sind nur fuer Images erforderlich. Das OS-Repository fixiert
  den OSCR-Commit und Sanni-Submodul-SHA, bei Images auch den Tag.
- Nach Paket-/Hardware-/Rollbacktests den **exakt getesteten Commit**
  nach `master` uebernehmen, nicht den inzwischen weiterentwickelten
  `develop`-HEAD. `master` ist stets funktionsfaehig und freigegeben.
  Moeglichst Fast-Forward auf denselben getesteten Commit; keine ungeprueften
  Squash-/Merge-Effekte oder Force-Pushes auf `master`.
- **Keine dauerhaften Feature- oder Plugin-Branches.** Kurzlebige
  Spezialbranches nur wenn technische Isolation wirklich noetig ist,
  z. B. eine gefaehrliche Bus-Aenderung oder ein fremder PR. Danach
  in `develop` integrieren und nach Pruefung aufraeumen.
- Dokumentiert unterscheiden: laufende Entwicklung, abgeschlossener Tag,
  gebautes Debian-Paket, hardwaregetestetes Release und veroeffentlichtes
  Kundenimage. Ein Tag allein ist **noch keine `master`-Freigabe**.

## Tests, Sicherheit, Source-Verantwortung

- Entwicklungsfunktionen moeglichst direkt ueber den normalen
  Benutzerablauf (Paket-Update, Web-Probe, Read) zum Hardwaretest
  bereitstellen. Keine manuellen Testschalter oder separaten Laborpfade
  als Standard, wenn der regulaere Ablauf sicher implementierbar ist.
  Unbekannte Hardwarevarianten und unsichere Schreibzugriffe weiterhin
  blockieren; Hardwareabnahme bleibt Voraussetzung fuer master.

- Vor einem Tag/Release im vollstaendigen lokalen Checkout
  `./tools/preflight-ci.sh` sowie die jeweils betroffenen Mock-/Core-
  und Staging-Tests ausfuehren. Zwischencommits auf `develop` duerfen
  unfertig sein, auch mit roten Checks; Fehlschlaege nicht verschleiern
  oder CI durch `continue-on-error` deaktivieren.
- `third_party/oscr-firmware` ist ein gepinntes Original-Submodul.
  Sannis Lesesequenzen niemals stillschweigend umschreiben. Algorithmus-
  und Mapper-Aenderungen erfordern Review der HAL-/Bus-Sicherheit.
- Alle Hardwareoperationen ueber typisierte HAL und Kernel-Treiber;
  kein unkontrolliertes Einschalten von Spannung, Schreibfunktionen,
  SRAM/Flash oder Mapper-Registeroperationen. Slot-Sense beweist nur
  Belegung, keine Kartuschen- oder Spannungsidentitaet.
- Tests an echter Hardware vor Freigabe betroffener Funktionen:
  reprasentative Spiele, Groessen/CRC32, Timing, Spannungen und
  Save-Backups dokumentieren. Mock-CI ersetzt keine physische Pruefung.
- Alle Hardwarejobs (auch Probe, Save/Flash und Verify) muessen ueber
  den gemeinsamen BusLock laufen. Dieser haelt neben flock den
  `/dev/retrode3-bus-session`-FD fuer die gesamte Operation; keine
  Controller-Polls zwischen Bloecken oder Hardwareprofilen. Ohne
  Kernel-Session keine Hardwareoperation. CLI, Kernel und udev gemeinsam
  aktualisieren. Siehe [aktuellen Hardware-Handoff](https://github.com/DragonBox-Shop/retrode3-kernel/blob/develop/docs/RETRODE3-HARDWARE-HANDOFF.md).
- CLI besitzt NDJSON-Protokoll, Registry, Fortschritt, Abbruch,
  Checksummen, Ausgabe und gemeinsame Bus-Sperre. Cores melden ihre
  Features/Selektionsschemata dynamisch ueber die v3-ABI und
  validieren jede Auswahl beim Probe/Read erneut.
- Neue oder ungetestete Plugin-Funktionen duerfen nicht allein durch
  Datenbankeintraege Sicherheitsfreigaben oder Cartridge-Writes erhalten.
  Unbekannte/ambige Layouts benoetigen explizite Auswahl.

## Verbindliche Upstream-/HAL-Architektur fuer alle OSCR-Cores

- Sannis gepinnter Originalquellcode bleibt unveraendert und ist die
  einzige fachliche Quelle fuer systemspezifische Lese-, Mapper-,
  Bankwechsel-, Save- und Flash-Algorithmen. Keine parallelen,
  manuell nachimplementierten OSCR-Algorithmen in Retrode3-Cores.
- Jeder Core wird reproduzierbar aus dem gepinnten Originalquellcode
  generiert bzw. gegen diesen gebaut. Extraktion, Quelltransformation,
  Kompatibilitaetsschichten und Build-Schritte automatisieren und im
  Repository versionieren. Generierte Quellen nie von Hand bearbeiten.
  Neue Upstream-Mapper und Algorithmen sollen ohne erneute manuelle
  Portierung uebernommen werden koennen.
- Plattformunterschiede zentral in der typisierten Linux-HAL bzw.
  Kompatibilitaetsschicht abbilden: Bus-/Registerzugriffe, Timing,
  Spannung, AVR-Abstraktion, Block-I/O, Storage und Fortschritt.
  Retrode3-Adapter verantworten Core-ABI, Erkennung, Auswahl,
  Metadaten, Sicherheitsfreigaben und Integration; sie ersetzen
  keine Upstream-Lesealgorithmen. Datenbankimporte ebenfalls aus
  gepinnten Originaldaten automatisieren; lokale Ergaenzungen separat
  versionieren und nach Moeglichkeit upstream anbieten.
- **Ausnahme nur bei technischer Notwendigkeit:** Wenn HAL oder
  automatisierte allgemeine Transformation nicht ausreichen, ist ein
  minimaler, separat versionierter Quellpatch zulaessig. Begruendung,
  betroffene Upstream-Revision, Umfang und Regressionstest dokumentieren.
  Der Build muss erst die Originalquelle automatisch transformieren
  und danach die Patches in deterministischer Reihenfolge auf die
  generierte Arbeitskopie anwenden. Niemals das Original-Submodul
  patchen oder den generierten Code manuell pflegen. Patches bei
  Upstream-Updates pruefen und entfernen, sobald sie entbehrlich sind.
- Bei geaenderten Quellankern, unerwarteten Transformationen oder nicht
  exakt anwendbaren Patches muss der Build mit klarer Diagnose abbrechen.
  Keine stillen Fallbacks auf alte generierte Dateien oder ungepruefte
  Ersatzalgorithmen. Generator und Patch-Anwendung in CI pruefen.
- Automatische Uebernahme ist keine automatische Hardwarefreigabe:
  Upstream-Faehigkeiten, Retrode3-Sicherheitsfreigabe und Hardware-
  Teststatus getrennt verwalten. Ungepruefte Register-/RAM-/Flash-
  Zugriffe bleiben gesperrt. Bestehende Sicherheitsregeln gelten weiter.
- Bestehende manuelle Doppelimplementierungen schrittweise durch
  automatisch erzeugte Originalroutinen ersetzen; erst nach passenden
  Regressionstests und Hardwarevergleich entfernen. Gilt fuer
  saemtliche bestehenden und zukuenftigen OSCR-Cores, nicht nur NES.

## Verbindlicher Upstream-Timing- und Bus-Audit

- Bei der Integration neuer Mapper/Familien bereits deren verwendete
  Upstream-Hardwareprimitive und notwendige Signalreihenfolgen pruefen.
  Nach Abschluss der NES-Mapper-Integration und vor der entsprechenden
  Release-Freigabe einen vollstaendigen, familienuebergreifenden Audit
  durchfuehren. Dasselbe Prinzip gilt fuer alle weiteren OSCR-Cores.
- Referenz ist der exakt gepinnte Sanni-Quellstand einschliesslich
  Hardware-/Port-Makros, Delay-Implementierung, AVR-Takt und
  relevanter Board-Variante. Gegen den tatsaechlich ausgefuehrten
  Retrode3-Pfad vergleichen: Generator/Patches, HAL, Kernel,
  Device Tree, GPIO-Polaritaeten und aktive schnelle/Fallback-Pfade.
- Nicht nur Registeradressen und Daten vergleichen, sondern auch
  Signalflanken und Reihenfolge, Setup-/Hold-Zeiten, Pulsbreiten,
  maximale Unterbrechungen, Adress-/Datenbus-Richtung, OE/WE,
  ROMSEL/M2, PPU-Zugriffe, Slot-/Power-/Reset-Zustaende sowie
  Verhalten zwischen einzelnen Block- und Systemaufrufen.
  Scheduler, IRQs, GPIO-Latenz und Batching beruecksichtigen.
  Insbesondere NES: kurze M2-Low-Phasen bei resetempfindlichen
  Mappern (Metal Storm/SMD133); nicht nur den aktiven Schreibpuls.
- Jede notwendige Upstream-Abweichung mit Grund, betroffenen
  Mappern/Varianten und Test dokumentieren. Nicht pauschal AVR-Zyklen
  nachbilden: schnellere Transfers sind erlaubt, wenn elektrische
  Anforderungen, Signalreihenfolge und Zustandsverhalten erhalten
  bleiben. Ungeklaerte kritische Abweichungen vor Freigabe beheben
  oder den betroffenen Pfad explizit sperren.
- Soweit moeglich automatisierte Vergleichstraces der logischen
  Busoperationen und Regressionstests fuer gemeinsame Primitive
  erstellen; elektrische Timing-Messungen mit Logikanalysator oder
  Oszilloskop an repraesentativen Hardwarefamilien priorisieren.
  Quellcode-Vergleich/Mock-Trace ist kein Beweis realer Pulsbreiten.
- Audit-Matrix pro Familie/Variante versionieren: Upstream-Revision,
  Kernel-Revision, Primitive, Abweichungen, Mess-/Testnachweise,
  offene Punkte. Status getrennt ausweisen (Code geprueft,
  Mock-geprueft, elektrisch gemessen, Cartridge-CRC bestaetigt,
  nicht physisch getestet). Fehlende Testmodule nicht als bestandene
  Hardwaretests ausgeben. Repraesentative Tests sollen gemeinsame
  Primitive und besonders empfindliche Varianten abdecken;
  bestehende Hardwareabnahme- und Sicherheitsregeln bleiben gueltig.

## Neue Plugin-Cores: Debian-Paket ist Pflicht

- **Jeder neue Core fuer ein Release braucht `packaging/cores/<id>.core`
  im OSCR-Git**, mit `id`, `name`, `version`, `slot`. Das `id` muss
  dem Dateinamen entsprechen (Kleinbuchstaben, Ziffern, Bindestriche).
  Beispiel: `packaging/cores/gba-md.core`.
- In `Makefile.migration` den **`stage-<id>-module`-Target** anlegen.
  Er muss unter `build/migration/stage/usr/lib/retrode3/cores-available/`
  sowohl `<id>.so` (echtes MIPS32EL-Modul, kein Mock) als auch die
  zum Git-Rezept bytegleiche `<id>.core` bereitstellen.
- **Kein neues Plugin in festen Paketlisten nachtragen.**
  `stage-all-shared-cores` und der Paket-Builder sollen die
  `packaging/cores/*.core`-Rezepte dynamisch entdecken und aus jedem
  validierten Paar `retrode3-core-<id>.deb` erzeugen. Fehlendes Target
  oder fehlende/ungueltige Dateien muessen den Build abbrechen.
- Das dynamische Meta-Paket `retrode3-cores` soll die neuen Plugin-
  Pakete automatisch als Abhaengigkeiten aufnehmen, damit bestehende
  Geraete sie via APT-Upgrade erhalten. Die Umstellung ist noch in
  separaten Entwicklungs-PRs; vor dem Release auf Fertigstellung testen.
- Core-/ABI-, Staging- und Hardwaretests nicht vergessen. Pakete
  **duerfen Cores nie automatisch aktivieren**; `cores-enabled` bleibt
  eine explizite Entscheidung. Unfertige Experimente ohne Freigabe
  bekommen keine Datei in `packaging/cores/`.
- Paketkandidaten aus fixierten OSCR-Commits bauen; Image-Tags bleiben Pflicht.
  Der Buildserver pullt/fetcht nur und pusht keine Git-Aenderungen.

## Verbindliche Runtime-Pfade

- CLI: `/usr/bin/retrode3-cli`
- Root-verwalteter Core-Schalter: `/usr/sbin/retrode3-corectl`
- Cores: `/usr/lib/retrode3/cores-available/<id>.{so,core}`
- Core-Aktivierung: `/etc/retrode3/cores-enabled/<id>.so`
- Bus-Lock: `/run/lock/retrode3/bus.lock`; Verzeichnis durch
  **SysV init**, nicht systemd-tmpfiles, im OS-Repository anlegen.

Kein Legacy-Reader unter `/usr/local/bin/oscr` oder
`retrode3-read/dump/info` wiederherstellen. Das Web darf nur
die zentrale CLI und eingeschraenkte Verwaltungshelfer nutzen.

## Fachliche Quellen statt alter Status-Duplikate

- [Projektstatus und Hardwaretests](docs/PROJECT-STATUS.md)
- [Aktueller Bus-/SRAM-/Hotplug-Handoff](https://github.com/DragonBox-Shop/retrode3-kernel/blob/develop/docs/RETRODE3-HARDWARE-HANDOFF.md)
- [Branches, Tags und Releases](docs/branching-and-builds.md)
- [Generische v3-Cartridge-Auswahl](docs/generic-cartridge-selection-v3.md)
- [NES-Mapper und Hardware-Grenzen](docs/NES-MAPPER-STATUS.md)
- [Bauanleitung/Staging](Makefile.migration)

Diese Dokumente koennen historische Testergebnisse enthalten.
Vor Entwicklungsentscheidungen stets aktuelle Git-Revisionen,
Quellcode und reale Testergebnisse gegeneinander pruefen.
