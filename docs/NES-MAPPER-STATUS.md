# NES-Mapping: aktueller Entwicklungsstand und Chat-Handoff

## Timing-/Bus-Audit: Transfergrenzen (2026-11-29)

- Kernel develop 5c44004: normaler PRG/CHR-Read hinterlaesst definierten Bus-Idle; NES-Handle bei erkannter Entnahme invalidiert.
- CE-Gating/M2 am Cartridge und Zusatz-/RD-Puls beim PRG-Lesen bleiben Messaufgaben. 50-ms-Detect-Poll ist kein lueckenloser Hotplug-Schutz.
- CLI-Lock und release/nes_close geprueft. [Audit-Matrix](NES-TIMING-AUDIT.md) enthaelt Build-/Testreihenfolge und offene Freigabepunkte.
- Naechster Schritt: native Builds und Regressionstests, dann Zielhardware. Master unveraendert.

## Timing-/Bus-Audit: Pulse/Reset (2026-11-29)

- Kernel develop db49aec: ROMSEL vor M2 am Ende erfolgreicher Puls-Writes deaktivieren; PPU-Strobes vor Adressaenderung beim Cleanup freigeben; GPIO-Guards erweitert.
- Pulse/Reset-Quellcode abgeglichen; bestehende Resetlogik und Dauer unveraendert. Fehlerregression fuer Modi 12/17/18/19 ohne Fallback ergaenzt.
- Native Builds/Tests und Messung am Cartridge offen; CE-Gating zwischen Systemaufrufen naechster Auditpunkt. Master unveraendert.

## Timing-/Bus-Audit: Buskonflikte (2026-11-29)

- Drei reproduzierbare Upstream-Patches: busConflict je Bank neu setzen, fehlenden passenden ROM-Wert als Fehler behandeln, 2/30-Fixed-Bank-Suche auf $C000-$FFFF begrenzen. Keine ungesicherten Fallback-Writes.
- Mock erfasst auch abgewiesene Schreibversuche; Regression fuer spaeten Suchfehler bei 94/66 und erste Suchfehler erweitert.
- 39 Patchanker sequenziell statisch gegen gepinnten Quellcode geprueft. Native Tests und Hardwaremessungen offen; kein Kernel-Change.

## Timing-/Bus-Audit: VRC/Namco (2026-11-29)

- VRC4b/d (25.1/25.2): kanonische physische Register aus Submapper statt kombinierter Adressaliase. Keine neue Geometrie.
- Namco 175/340 (210): ueberfluessigen N163-CHR-RAM-Init entfernt; Namco 163 (19/532) behaelt die notwendige Sequenz. Phasen- und Geometriegrenzen geschaerft.
- Exakte Regressionstraces fuer 21/25/85/210/19/532 ergaenzt. Native Tests und Hardwaremessungen offen; kein Kernel-Change in diesem Schritt.

## Timing-/Bus-Audit: develop und MMC1 (2026-11-29)

- Auf ausdruecklichen Wunsch Kernel develop per Fast-Forward auf 9823bea aktualisiert; alle drei Timing-Commits enthalten. Weitere Aenderungen fuer diese Testrunde direkt auf develop, master unveraendert. Keine Hardwarefreigabe.
- MMC1: exakte LSB-first-Registersequenzen fuer die gesamte bestehende Geometriematrix in Regressionstests abgesichert. Kein Wechsel auf NES_REG, keine Freigabe batteriegepufferter MMC1-Module ohne Messung.
- [Audit-Matrix](NES-TIMING-AUDIT.md) aktualisiert; Build, native Tests und Messungen weiterhin offen.

## Timing-/Bus-Audit: MMC3-Register (2026-11-29)

- 13 weitere physische MMC3-/Outer-Registeradressen im Kernel-Experiment `9823bea` fuer kurzen M2-Pfad qualifiziert. Keine neuen Schreibrechte; andere Mapper an denselben Adressen brauchen ebenfalls Regressionstests.
- A001-RAM-Gates und physische Outer-Port-Mengen in den nativen Tests genauer abgesichert. Bestehende HAL-Policies bleiben unveraendert.
- [Audit-Matrix](NES-TIMING-AUDIT.md) aktualisiert. Build, native Tests, Messungen und reale CRCs offen. Kernel develop/master unveraendert.

## Timing-/Bus-Audit: Read-Latches (2026-11-29)

- MMC2/4: Original-CHR-Sequenz setzt FD/FE auf dieselbe Bank; HAL unveraendert. Mock simuliert nun beide Register und die unterschiedlichen PPU-Trigger; Regression fuer beide Initialzustände, Bankfolge, Lese- und Schreibtrace.
- Mapper 165 und 175: bestehende Latch-/Vektor-Patches abgeglichen.
- PRG-PB7-/RD-Zusatzpuls im Kernel fast/legacy bestaetigt; tatsächliche Plugin-/Pegelwandlerwirkung offen. Noch keine Aenderung am PRG-Timing ohne Hardwarebeleg.
- Native Tests und Hardwaremessungen offen; siehe [Audit](NES-TIMING-AUDIT.md).

## Timing-/Bus-Audit: CPU-Write-Dispatch (2026-11-29)

- Alle 195 gepinnten PRG-Cases gegen HAL-Inventar abgeglichen: 193 implementiert (inkl. 5 interner SMD133-Aliase), 29/74 blockiert.
- Kernel `feature/nes-chr-timing-audit` (`e5df5ab`): SMD133 Submapper 2 $7000-$7003 in kurzen M2-Pfad aufgenommen; fehlerhafte User-Copies vor NES-Writes abgewiesen. Keine neuen Schreibrechte, keine Hardwarefreigabe.
- [Audit-Matrix](NES-TIMING-AUDIT.md) enthaelt nun alle Mapperfamilien und verbleibende Timing-Gates. Native Build-/Hardwaretests und Einzelfamilien-Traces offen; Kernel develop/master unveraendert.

## Timing-/Bus-Audit begonnen (2026-11-29)

- [Gemeinsame Primitive: Audit-Matrix](NES-TIMING-AUDIT.md).
- Kernel-Experiment `feature/nes-chr-timing-audit` (`cfc284e`): normale CHR-Reads ohne zusaetzlichen M2-Puls, konsistente /RD-/WR-Pegel, expliziter CHR_M2-Modus ohne Legacy-Fallback. Build und Hardwaretests offen.
- Kernel develop/master bleiben unveraendert. Familienaudit und elektrische Messungen stehen aus.

## Letzte zwei Mapper: Hardwaregrenzen und Sperrregression (2026-11-28)

- 29 (RET-CUFROM): NES-Stecker Pin 16 ist EXP0. Im originalen
  Sanni-NES-Adapter (KiCad-Layout, U1 Pad 16) ist EXP_0 als
  unconnected / no_connect eingetragen:
  https://github.com/sanni/cartreader/blob/060d8ae0bf4be40bfc6a368bf6fbf7b594b3884d/hardware/nes_adapter/nes_adapter.kicad_pcb
  Das belegt nicht den Pegel am Retrode3-Plugin oder auf der
  konkreten Cartridge. Laut https://www.nesdev.org/wiki/INES_Mapper_029
  muss EXP0 beim CPU-Write high sein, damit nur das Banklatch
  und nicht Flash-WE angesprochen wird. Plugin-Schaltplan und
  garantierter Pegel inklusive Einschalt-/Bus-Zustaende fehlen.
  Keine Freigabe und keine experimentellen Flash-Writes.
- 74: https://www.nesdev.org/wiki/INES_Mapper_074 beschreibt feste
  Umleitung der 1-KiB-CHR-Baenke 8/9 auf RAM durch 74LS138/139.
  Alle fuenf gepinnten Mapper-74-Katalogeintraege haben 256 KiB
  CHR-ROM. Ohne nachgewiesenen alternativen ROM-Zugriff lassen
  sich diese zwei KiB nicht als exakter ROM-Dump lesen.
  Kein Auffuellen mit RAM, Nullbytes oder CRC-Korrekturdaten.
- Die v3-Probe liefert jetzt konkrete Gruende fuer beide
  gesperrten Kandidaten/Layouts statt nur generischer Meldung.
  Neue synthetische CRC-Probe-Fixtures fuer echte Katalog-IDs
  (Glider - Mad House und Robot War IV) testen die Sperre fuer
  Auto-, Kandidaten-, Layout-, Override- und Legacy-Auswahl.
  Der Mock protokolliert auch abgewiesene Schreibversuche.
  Python-/C++-Build und Ausfuehrung des nativen Tests stehen
  noch aus; keine physische Hardwarequalifikation.
- Stand bleibt 193/195 Upstream-PRG-Faelle implementiert,
  keine Freigabe der letzten beiden durch die Regression.
  Naechstes: native Tests inklusive 252/253, dann vollstaendiger
  Timing-/Bus-Audit gemaess AGENTS.md. Kernel/master unveraendert.

## Waixing VRC4 und die letzten Hardwaregrenzen (2026-11-28)

- 252: 256/128 KiB, Submapper 0, Batterie erforderlich.
  128-KiB-CHR-ROM hat A17 nicht noetig; 86/87 als Alias
  fuer 06/07 umgehen laut FCEUmm 252_253.c den FE/06-Vergleich.
  Physischer Alias nicht bestaetigt. Vollstaendige Katalog-CRC zwingend,
  andernfalls kein Dump. Keine PPU- oder RAM-Writes.
- 253: 256/512 KiB, Submapper 0, Batterie erforderlich.
  Switchable GAL: C8/88 PPU-Write setzt Overlay auf 04/05 bzw.
  4C-4F. Vor 04/05 und ihren 9-Bit-Aliasen wechseln, danach
  zurueck. Nur ein PPU-Write mit identischem gelesenem Byte pro
  Wechsel; keine CPU-WRAM-Writes. Fixed-mask-Varianten und
  unbekannte CRC werden abgelehnt. Quelle FCEUmm 252_253.c
  und NESdev FS306 forum t=19041. Keine Hardwarequalifikation.
- 36 Patch-Anker und PRG/CHR-Labelreihenfolge geprueft.
  Mock-Tests mit synthetischen CRC-Fixtures, fixed-mask- und
  fehlender-Katalog-CRC-Fehlerfaellen; Build/Testlauf offen.
- 29 bleibt gesperrt: RET-CUFROM EXP0 muss nachweislich high
  sein, sonst Flash-WE statt Banklatch. Kernel-DTS zeigt
  keine explizite EXP0-Steuerung; Schaltplan/Pegelmessung
  erforderlich. Keine experimentellen Flash-Writes.
- 74 bleibt gesperrt: feste CHR-RAM-Ueberlagerung 08/09,
  alle Katalog-CHR-ROMs 256 KiB. Kein bekannter Alias
  innerhalb 8-Bit MMC3-Register; keine erfundenen ROM-Daten.
- 193/195 Upstream-PRG-Faelle implementiert, davon 252/253
  bedingt (CRC erforderlich). Kernel/master unveraendert.


## Reset-Multicarts im regulaeren Testing-Paket

- 191/195 Upstream-PRG-Faelle implementiert (Hardwareabnahme offen).
- Kernel develop enthaelt 3c6237d321f12a914c4dbe0ab0f749e8911393d1
  auf ausdruecklichen Wunsch fuer regulaere APT-Tests, master bleibt
  unveraendert. Kein separates Testmodul erforderlich.
- 60: nur 32/16 und 64/32 KiB, Submapper 0, ohne Batterie.
  Generierte 16-KiB-PRG-/8-KiB-CHR-Loops mit M2-Reset statt
  AVR-Dummywrite/delay. Rueckkehr zur Startphase nach jeder
  ROM-Haelfte. Maximal 96 KiB puffern; nur eindeutige
  katalog-CRC-passende Rotation ausgeben. Unbekannte ROMs,
  fehlende Reset-Wirkung und alter Kernel werden abgelehnt.
- 233: nur 1024 KiB PRG / CHR-RAM, Submapper 0, ohne Batterie;
  Sannis 00/EF-Signaturen beider Chips und Reset-Rueckkehr
  zwingend. Original 32-KiB-Loop je Chip, konfliktfreie
  Registerwrites, keine RAM-/Flash-Writes. Andere Varianten
  bleiben gesperrt. Kein katalogbasierter Identitaetsbeweis
  allein durch zwei Signaturbytes; unbekannter Dump unverified.
- Neue Mock-Tests fuer Startphasen, CRC-Rotation, fehlenden
  IOCTL, wirkungslosen Reset und falsche Chip-Signatur.
  Alle 35 Patch-Anker und Mapperreihenfolge geprueft.
  Build/Mock-Lauf sowie reale M2-Messung und CRC offen.
- OSCR master, Kernel master, Upstream und Imagebau unveraendert.


## Paketbuild: Mapper 315 PRG Outer-Latch (2026-11-28)

- Buildserver: 66/67 Mapper-Tests bestanden. Letzter Fehler
  bei 315, nach 64 KiB PRG (i=8), HAL lehnt D0 ab.
- Upstream (i & 30) >> 3 kopiert inneres PRG-Bit 3
  irrtuemlich in das CHR-A18-Outer-Bit D0. Fuer die
  freigegebenen 128/256 KiB PRG-Profile nur (i & 0x10)
  >> 3 verwenden: 16 x 8 KiB pro 128-KiB-Outerbank.
  HAL und unabhaengiger Mock-Bankdecoder unveraendert.
  Testtrace berechnet Outerbank ueber Division durch 16.
- Alle 16/32 PRG-Seiten und 128/256 CHR-Seiten rechnerisch
  gegen HAL- und Mock-Dekodierung geprueft; 32 Patch-Anker
  und PRG/CHR-Labelreihenfolge geprueft. Build/Mock-Lauf offen.
- NESdev NES_2.0_Mapper_315 beschreibt Datenlatch, wie der
  gepinnte OSCR. FCEUmm 830134C.c verwendet abweichend
  Adressbits. Physische Registerdekodierung bleibt zu testen;
  keine neue Adressfreigabe oder Hardwarequalifikation.
- Kernel, Upstream, master unveraendert.


## Paketbuild-Regressionen (2026-11-28)

- Buildserver: 62/67 Mapper-Tests bestanden. Fuenf Fehler
  aus drei Ursachen korrigiert, erneuter Testlauf ausstehend.
- 34 BNROM: gemeinsamer Upstream-PRG-Fall enthielt NINA-001
  Write an 7FFD und delay(200). HAL hatte Write unterdrueckt,
  aber delay war gesperrt. Minimaler Generatorpatch entfernt
  beide fuer den ausschliesslich freigegebenen BNROM-Pfad.
  NINA-001 weiter gesperrt, kein neuer WRAM-Zugriff.
- 214: CHR A0-A1 statt PRG A2-A3, korrigierter CHR-Operand.
  Mesen2 Mapper214.h und bestehendes unabhaengiges Mock-Modell
  bestaetigen die Dekodierung; keine HAL-Freigabe erweitert.
- 184: Dateinamen der zyklischen Tests um CHR-Groesse ergaenzt.
- Python-Fixture fehlten 52/126/315/422/534 in der Liste der
  Outer-MMC3-Mapper mit zusaetzlichem 256-KiB-CHR-Muster.
  Nur Fixture korrigiert, keine Aenderung am Mock-Bankdecoder.
  Payload- und Registertrace-Pruefungen unveraendert streng.
- 31 Patch-Anker und exakte PRG/CHR-Labelreihenfolge geprueft.
  Build/Mock-Lauf noch nicht wiederholt; Kernel/master unveraendert.


## FS303 Mapper 195 und Reset-Audit (2026-11-28)

- 189 von 195 Upstream-PRG-Switch-Faellen (96,92 Prozent).
- 195: zunaechst nur 512/256 KiB PRG/CHR-ROM, Submapper 0,
  ohne Batterie, 8 KiB CHR-RAM (Katalog Tianshi Zhi Yi 2
  und Zuqiu Ziaojiang). Andere Layouts bleiben gesperrt.
  Der dokumentierte GAL-Befehl ist ein PPU-Write auf
  CHR-ROM-Bank CA (ROM-only, keine CHR-RAM-Overlays).
  HAL setzt R2=CA, liest das vorhandene Byte an PPU 1000
  und schreibt genau dieses Byte einmal mit NES_MODE_CHR;
  danach unveraenderter generierter Upstream-Loop.
  A001=0, keine CPU-RAM-Writes. Keine PPU-Writes bei Probe.
  Referenz https://www.nesdev.org/wiki/INES_Mapper_195 ,
  Kernel 8d8abdff: vorhandener NES_CHR-Write in
  retrode3_cart.c. Tatsachliche GAL-Reaktion, Bus-Timing,
  physische ROM-/Board-Variante und CRC noch zu testen.
  Mock modelliert Overlay 28-2B, Befehlsdekodierung,
  identisches Datenbyte und exakten Trace. Keine neue
  generische PPU-Write-API. Build/Mock-Lauf offen.
- 60 und 233: FCEUmm 60.c/233.c unterscheiden Soft-Reset
  (Bankzaehler erhoehen bzw. Chip wechseln) von Power-on
  (Zaehler auf 0). NES-Stecker hat keinen eigenen CPU-RESET;
  physische M2-Pausen/Resetdetektor und Zustand nach
  Stromwechsel muessen verifiziert werden. nes_close()
  schliesst nur FD, kein garantierter Reset. Sannis 233
  liest nur einen Chip und fordert manuelles Umschalten;
  kein 1-MiB-Dump durch blosses Freischalten. 60 schreibt
  8D8D und wartet, was nicht als generischer Reset
  nachgewiesen ist. Beide weiter gesperrt.
- 74: feste CHR-RAM-Ueberlagerung von ROM-Seiten 8/9;
  kein belegter softwareseitiger Weg zum Original-ROM.
  Quelle https://www.nesdev.org/wiki/INES_Mapper_074 .
- Upstream, Generator, Patchliste, Kernel und master
  unveraendert. Keine Hardwarefreigabe behauptet.


## Waixing 165 und CHR-Overlay-Grenzen (2026-11-28)

- 188 von 195 Upstream-PRG-Switch-Faellen (96,41 Prozent).
- 165: nur Kataloggeometrien 256/256 oder 512/128 KiB
  PRG/CHR-ROM, Submapper 0, 8 KiB NVRAM, 4 KiB CHR-RAM.
  CHR-ROM-Seite 0 ueber Rohwert 1 statt 0 (RAM) waehlen;
  R2 und R4 pro 4-KiB-Seite gleich setzen, damit FD/FE-
  Latchwechsel beim Lesen die Bank nicht aendern. A001=0
  statt 80. Keine RAM- oder PPU-Schreibzugriffe.
  Referenzen FCEUmm mmc3.c M165CW, Mesen2 MMC3_165.h,
  NESdev INES_Mapper_165. Physischer Alias 1 noch zu testen.
- 252/253 bleiben gesperrt: FCEUmm 252_253.c und
  NESdev FS306-Diskussion dokumentieren feste sowie
  umschaltbare RAM-Overlays. 252 mask FE/06, 253 FE/04
  bzw. FC/4C. Ein einfaches Bank-Read wuerde RAM statt
  ROM liefern. Neuere 253-Varianten aendern Masken via
  PPU-Write; nicht allgemein auf aeltere uebertragbar.
  Keine CHR-Writes oder erfundenen ROM-Daten zur Freigabe.
- Zwei Mock-Profile mit wechselndem FD/FE-Latch, Payload,
  Header, Registertrace, Batterie-Sperre. Alle 29 Patch-
  Anker sequenziell am gepinnten Source geprueft.
  Build, Mock-Lauf und Hardwaretests offen; Upstream,
  Generator, Kernel und master unveraendert.


## Nintendo NES-EVENT (105), NWC 1990 (2026-11-28)

- 187 von 195 Upstream-PRG-Switch-Faellen (95,90 Prozent).
- 105: ausschliesslich Submapper 0, 256 KiB PRG, kein CHR-ROM,
  8 KiB fluechtiges PRG-RAM und 8 KiB CHR-RAM; keine Batterie.
  Originale zwei 128-KiB-Chips, erster in 32-KiB-, zweiter in
  16-KiB-Baenken. Vor Unlock Shiftregister resetten; A000 Bit 4
  nach Unlock gesetzt lassen (Timer reset), E000 Bit 4 setzen
  (WRAM disable). Kein Zugriff auf RAM-Fenster. Referenzen:
  https://www.nesdev.org/wiki/NES-EVENT und Mesen2 MMC1_105.h.
- Mock mit eigener Unlock-/Chip-/Bankdekodierung, exaktem
  seriellen Registertrace, Payload, Header, Batterie-Sperre.
  Alle 28 Patch-Anker am gepinnten Source sequenziell geprueft.
  Build, Mock-Lauf und Hardwaretests offen.
- 29 bleibt vorerst gesperrt: RET-CUFROM nutzt EXP0 als
  Auswahl zwischen Flash-WE und Banklatch. EXP0 high muss
  an der Retrode3 belegt/garantiert sein, bevor irgendein
  Registerwrite erlaubt wird. PRG-Bank liegt auf D2-D4,
  nicht D0-D2 wie der gemeinsame Upstream-Fall annimmt.
- Upstream, Generator, Kernel und master unveraendert.


## Mindkids KT-008 (224) ROM-only (2026-11-28)

- 186 von 195 Upstream-PRG-Switch-Faellen (95,38 Prozent).
- 224: ausschliesslich Kataloggeometrien 256/256 KiB oder
  1024 KiB PRG / 8 KiB CHR-RAM, Submapper 0, 8 KiB NVRAM.
  Nur 5000-5003 physisch ausgeben; alle duplizierten 6000-
  6003-Writes unterdruecken. A001=0 statt 80. Keine
  SRAM-Lese-/Schreibfunktion, kein IRQ, keine Flashbefehle.
- Pinned Sanni-Bankloops unveraendert. FCEUmm 268.c
  (MINDKIDS_Init, Submapper 1), Mesen2 MMC3_224.h:
  beide Dekodierungen ergeben fuer diese Geometrien dieselbe
  ROM-Seitenfolge. Echte ASIC-Varianten und Timing pruefen.
- Zwei Mock-Profile mit Payload, Header, exaktem Registertrace,
  schreibfreier Probe und Batteriesperre. Andere Geometrien
  gesperrt. Keine Aenderung an Upstream, Generator, Patchliste,
  Kernel oder master. Build, Mock-Lauf und Hardwaretests offen.


## NewStar 331 und Namco-Alias 532 (2026-11-28)

- 185 von 195 Upstream-PRG-Switch-Faellen (94,87 Prozent).
- 331: 128/256/512 KiB PRG und 128/256/512 KiB CHR,
  Submapper 0, ohne Batterie. E000 D0-D1 waehlen 128-KiB-
  Outerbank; A000 D0-D2 PRG bzw. D3-D7 CHR. PRG im 16-KiB-
  Modus statt zu langer 32-KiB-Dumps; CHR-Outerbank pro
  32 Seiten korrigiert. Konfliktfreier Datenwert im jeweiligen
  8-KiB-Registerfenster zwingend, sonst Abbruch. Kein C000,
  keine RAM- oder Flash-Befehle. Referenzen: FCEUmm 12in1.c,
  Mesen2 Bmc12in1.h und MapperFactory.cpp.
- 532: Sannis CHINA_ER_SAN2, explizit als Duplikat von 19
  markiert. Gepinnte PRG/CHR-Switch-Faelle unveraendert,
  identische Namco-HAL-Registerfreigabe. Nur manuelles
  nicht-batteriegepuffertes 256/256-KiB-Profil, Submapper 0.
  Historische ID in NES2-Header erhalten; Emulatoren koennen
  die kanonische 19 statt 532 benoetigen. Keine automatische
  Identifikation oder Hardwarequalifikation behauptet.
- Vier 331-Mock-Geometrien (inkl. verschiedener PRG/CHR-Groessen)
  und ein 532-Mock-Profil. Capability-Liste, Payload, Header,
  Registertrace, Batterie-/Submapper-Sperren. Alle 27 Patch-Anker
  sequenziell am gepinnten Source geprueft. Build, Mock-Lauf,
  physische Tests offen; Upstream, Generator, Kernel und master
  unveraendert.


## Kaiser KS-122 und C&E G0151-1 (2026-11-28)

- Mapper 175 und 246: 183 von 195 Upstream-PRG-Switch-Faellen (93,85 Prozent).
- 175: 256/128 KiB PRG/CHR, Submapper 0, ohne Batterie. A000 D0-D3
  waehlt PRG/CHR, gezielter FFFC-Read uebernimmt PRG-Bank.
  Kein Mirroring-Write. FCEUmm 175.c; echte Latch-/Bus-Timing-
  Pruefung am Modul bleibt offen.
- 246: 512/512 KiB, Submapper 0 mit 2 KiB NVRAM laut Katalog.
  Nur 6000 und 6004-6007; SRAM 6800-6FFF bleibt unberuehrt.
  PRG ausschliesslich im ersten 8-KiB-Fenster, da GAL im oberen
  Fenster PRG A17 bei Vektoradressen erzwingt. CHR-Bankzahl korrigiert.
  Quellen: Mesen2 Mapper246.h, FCEUmm 246.c, Platinen-/GAL-Analyse
  https://forums.nesdev.org/viewtopic.php?start=60&t=13969 .
- Zwei Mock-Profile mit Payload, Registertrace und Batteriesperren.
  Alle 25 Generatorpatch-Anker sequenziell am gepinnten Source geprueft.
  Build, Mock-Lauf und Hardwaretests noch offen; keine Aenderung an
  Upstream, Generator, Kernel oder master.


## SMD133: interne Upstream-Faelle 997-999 (2026-11-28)

- Interne Faelle 997/998/999 fuer Mapper 268.6-11.
  Damit 181 von 195 Upstream-PRG-Switch-Faellen (92,82 %);
  keine zusaetzlichen oeffentlichen Mapper-IDs.
- Alle neuen Profile 512/1024/2048 KiB PRG, kein CHR-ROM,
  keine Batterie. Groessere ROMs bleiben gesperrt.
- 997: J-852C, zwei gleich grosse PRG-Chips. Generatorpatch
  setzt R0 D7 explizit, D3 selektiert Chip. Erste Haelfte
  nicht vom CHR-Register-Einschaltzustand abhaengig.
  R1=60 fuer begrenzten inneren Adressraum. 128 KiB CHR-RAM.
- 998: SMD72A_V5S_V01, 999: SMD172C-L1. Nur
  normale MMC3-Bankwahl; keine Sekundaer-Latch-Clock,
  CHR-RAM-Schutz oder Mirroring-Mode-Umschaltung.
  256 KiB CHR-RAM als manueller Header-Standard.
- Ein physisches Registerfenster 6000/5000 je nach Submapper;
  A001=0, keine WRAM-Freigabe. 268.0/1 und die
  Metal-Storm-Ausnahme unveraendert. Automatische Freigabe
  weiterer SMD133-Module weiterhin gesperrt.
- Sechs weitere Mock-Faelle, private-ID-Sperren erweitert.
  2688 rechnerische Bankadresspruefungen; alle 21
  Generatorpatch-Anker sequenziell geprueft.
- Quellen: NESdev COOLBOY, FCEUmm 268.c.
- Generator selbst, Sanni-Original und Kernel unveraendert.
  Build, Mock-Lauf und Hardwaretests noch offen.


## SMD133: interne Upstream-Faelle 995/996 (2026-11-28)

- Sannis 995-999 sind interne Platzhalter fuer Mapper 268
  Submapper 2-11, keine oeffentlichen Mappernummern. 532
  ist in Sannis Mapperliste als Duplikat von 19 markiert.
- 995/996 jetzt intern fuer 268.2-5 erreichbar, mit
  512/1024/2048 KiB PRG und ohne CHR-ROM/Batterie.
  268.2 nutzt 7000-7003, 268.4 6000-6003, ungerade
  Submapper 5000-5003. Nur ein physisches Fenster;
  A001=0 deaktiviert WRAM. Exakte Bankoperanden pro
  8-KiB-Seite. Header und CLI behalten 268 + Submapper.
- 178 von 195 Upstream-PRG-Switch-Faellen haben somit
  begrenzte Leseprofile (91,28 Prozent). Die zwei
  neuen Faelle sind keine zusaetzlichen oeffentlichen IDs.
  997-999 und 532 noch offen; andere Geometrien und
  automatische Freigabe bleiben ebenfalls gesperrt.
- Manuelle Header wie bisher mit 256 KiB CHR-RAM;
  kleinerer CHR-RAM bei einzelnen Platinen muss ueber
  verifizierten Katalogheader bestimmt werden. Keine
  Aenderung der getesteten Metal-Storm-Ausnahme.
- Vier neue Mock-Faelle pruefen komplette 2-MiB-ROMs,
  korrektes Fenster, private-ID-Sperre und Batteriesperre.
- Quellen: Sanni mapsize-Kommentare und NESdev COOLBOY
  (https://www.nesdev.org/wiki/COOLBOY), FCEUmm 268.c.
- Generator, Patchliste, Originalcode und Kernel unveraendert.
  Build, Mock-Lauf und Hardwaretests noch offen.


## Mindkids SMD172B FPGA (2026-11-28)

- Mapper 446: 176 von 195 Upstream-PRG-Switch-IDs
  mit begrenzten Freigaben (90,26 Prozent).
- 512 KiB PRG / 128 KiB CHR-RAM, Submapper 2;
  1024 KiB PRG / 256 KiB CHR-RAM, Submapper 3;
  jeweils ohne Batterie. Geometrien entsprechen A Boy
  and His Blob LRG und Hammerin' Harry 2 Retro-Bit.
- Supervisor-Register 5001/5002 waehlen 8-KiB-ROM-Bank
  direkt bei 8000. Kein Write in Flash-Fenster, kein
  Mapper-Lock, keine RAM-Steuerung. Supervisor-Power-on-
  Zustand vorausgesetzt; Hardware und CRC noch pruefen.
- Generatorpatch entfernt unnoetige 5003/5005 und 8000-
  Writes, behebt uint8_t-Schleifenzaehler fuer groessere
  ROMs (groessere Layouts bleiben dennoch gesperrt).
- Zwei Mock-Konfigurationen mit voller Payload, exaktem
  Supervisor-Trace und negativen Layouttests. Capability-
  Liste aktualisiert; Runtime-Geometrie erzwingt Paare.
- Referenzen: https://www.nesdev.org/wiki/NES_2.0_Mapper_446 ,
  FCEUmm src/boards/446.c (sync_supervisor, applyMode).
- 74/195 noch offen: CHR-RAM verdeckt Teile des CHR-ROM;
  kein ungeprueftes Padding oder PPU-Schreiben.
- Alle 20 Patch-Anker sequenziell geprueft.
  Sanni-Original, Generator selbst und Kernel unveraendert.
  Build, Mock-Lauf und Hardwaretests noch offen.


## FDS-Konvertierung 43, MMC3 52 und Safety-Audit 182 (2026-11-28)

- Zwei weitere Mapper-IDs: 43 und 52. 175 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 43: YS-612, 80/8 KiB PRG/CHR-ROM, Submapper 0.
  Generatorpatch folgt physischer 8-KiB-Seitenfolge
  gemaess Mesen2/FCEUmm. 4022-LUT 1,0,2,4,6 fuer
  Seiten 3-7; 4120-Swap fuer Seiten 8/9.
  Kein IRQ, kein Lesen bei 5000. ROM bei 6000 erfordert
  bereits vorhandenen Kernel-Fix fuer ROMSEL unter 8000.
  TONY-I-Varianten und historische Padding-/CRC-Layouts
  muessen am realen Modul noch qualifiziert werden.
- 52: 512/512 KiB, Submapper 0 ohne Batterie.
  256-KiB-Inner-Bloecke; vorhandene Upstream-Schleifen,
  6000-Outer-Latch ohne D7-Lock, D3/D6 bleiben 0.
- Safety-Audit: 182 hat laut Mesen2 keine Outer-Latches
  im WRAM-Fenster. Unterdrueckt 6000/6001-Zugriffe
  nur fuer 182, 114 unveraendert. Mock verweigert diese
  Zugriffe jetzt bei 182.
- Zwei neue Mock-Faelle; 182-Registertrace angepasst.
  Capability-Liste aktualisiert; alle Patch-Anker
  sequenziell gegen gepinnten Upstream geprueft.
- Quellen: Mesen2 Mapper43.h, MMC3_52.h, MMC3_182.h;
  FCEUmm src/boards/43.c.
- Sanni-Original, Generator selbst und Kernel unveraendert.
  Build, Mock-Lauf und Hardwaretests noch offen.


## J.Y. 35, RacerMate und Waixing F003 (2026-11-28)

- Drei weitere Mapper-IDs: 35, 168, 245. 173 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 35: 512/256 KiB PRG/CHR-ROM, Submapper 0, J.Y.-ASIC
  entsprechend Mapper 209; nur D000=2, D003=20,
  8000/9000. 8 KiB NVRAM laut gepinntem Katalog.
- 168: 64 KiB PRG, kein CHR-ROM, Submapper 0.
  Nur 8000=00/40/80/C0, niemals C000-FFFF
  (RAM-Schutz/IRQ). NES2-Header 32 KiB volatile und
  32 KiB nichtfluechtige CHR-RAM (Factory-Jumper).
  Modifizierte Jumper mit 64 KiB NVRAM nicht gesondert erkannt.
- 245: 512/1024 KiB PRG, 8 KiB CHR-RAM, Submapper 0.
  A001-Schreibzugriff unterdrueckt; MMC3 R0/R1 steuern
  PRG A19, beide auf denselben Wert gesetzt; R6 waehlt
  8 KiB ROM-Bank. Keine WRAM-Zugriffe. PPU-Adresszustand
  und physisches Timing am Modul pruefen.
- Gezielt erweiterte Battery-ROM-only-Ausnahme fuer
  diese drei Geometrien. Andere Batterie-Fingerprints
  weiterhin blockiert. Keine SRAM/CHR-RAM-Dumps oder Writes.
- Vier Mock-Konfigurationen inkl. exakter Registertraces,
  Batterie-Metadaten und negativer Layouttests.
- Referenzen: NESdev INES Mapper 035, 168, 245;
  Mesen2 MMC3_245.h. 252/253 bleiben offen (Referenzen
  widersprechen sich hinsichtlich CHR-RAM-Umschaltung,
  FCEUmm beschreibt PPU-Writes als Trigger).
- Sanni-Original, Generator, Patchliste und Kernel unveraendert.
  Build, Mock-Lauf und Hardwaretests noch offen.


## TXC 36, CNROM 185 und Star Versus 399 (2026-11-28)

- Drei weitere Mapper-IDs: 36, 185, 399. 170 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 36: 64/64 und 128/128 KiB PRG/CHR, Submapper 0,
  TXC-ASIC. 4100-4103 und 4200, PRG-Strobes mit
  konfliktfreiem ROM-Datenbyte an Originaladresse.
  32/32 KiB PCB ohne ASIC bleibt offen.
- 185: 16/32 KiB PRG, 8 KiB CHR, Submapper 4-7.
  Generatorpatch ersetzt Open-Bus-Heuristik durch eine
  einzige CHR-Bank; HAL setzt CS1/CS2 entsprechend
  Submapper-4 und passt den gesamten ROM-Datenwert an.
  Unbekannter Submapper 0 bleibt gesperrt.
- 399: 128 KiB PRG, 32 KiB CHR-RAM, Submapper 1.
  E001 ist dort die umverdrahtete PRG-Bankwahl; nur
  Werte 0..7, keine anderen Ports. Standard-Submapper 0
  bleibt gesperrt (E001 IRQ). CPLD/Flash-Hardwaretest offen.
- Sieben Mock-Konfigurationen inkl. voller Payload,
  Registertrace, schreibfreier Probe, Batterie- und
  Submapper-Sperren. Capability-Liste aktualisiert.
- Referenzen: https://www.nesdev.org/wiki/INES_Mapper_036 ,
  https://www.nesdev.org/wiki/CNROM ,
  FCEUmm src/boards/399.c, Mesen2 Txc22000.h/TxcChip.h.
- 60 und 233 bleiben wegen Reset-/Power-Cycle-Sequenzen offen.
- Sanni-Original, Generator selbst und Kernel unveraendert.
  Ein eindeutiger Generatorpatch. Build, Mock-Lauf und
  Hardwaretests noch offen.


## Bandai LZ93D50 ROM-only (2026-11-28)

- Zwei weitere Mapper-IDs: 153 und 159. 167 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 153: Famicom Jump II, 512 KiB PRG / CHR-RAM, Submapper 0.
  Ausschliesslich 8000-8003 (alle vier Outer-Latches) und
  8008 (Inner-Latch). Kein 800D (WRAM-enable), kein
  Zugriff auf 6000-7FFF, keine IRQ-Steuerung.
- 159: LZ93D50/X24C01, 128-256 KiB PRG/CHR-ROM,
  Submapper 0. Unterdrueckt generische FCG-Low-Writes,
  ausschliesslich 8000 (CHR) und 8008 (PRG), niemals
  800D (EEPROM). Keine SRAM-/EEPROM-Lese-/Schreibfunktion.
- Eng begrenzte Battery-ROM-only-Ausnahme fuer genau
  diese Geometrien in Probe, V2, V3 und Capability-Regeln.
  Manuell muss battery=true angegeben werden (NES2
  NVRAM-Metadaten 70/10, 153 CHR-RAM 7).
  Andere batteriegepufferte Fingerprint-Kandidaten
  sperren weiterhin den Zugriff, auch bei manuellem
  Override auf 153/159. Keine generelle Batteriesperre-
  Lockerung. Physische Timing-/Datenerhaltstests offen.
- Drei Mock-Konfigurationen mit voller Payload, exaktem
  ROM-Registertrace und negativen Layout-/Fingerprint-
  Tests. Capability-Liste auf 167 aktualisiert.
- Referenzen: https://www.nesdev.org/wiki/INES_Mapper_153 ,
  https://www.nesdev.org/wiki/INES_Mapper_159 .
- Sanni-Original, Generator, Patchliste und Kernel unveraendert.
  Build, Mock-Lauf und Hardwaretests noch offen.


## TEC9719, ING-022 und BMC-830134C (2026-11-28)

- Vier weitere Mapper-IDs: 126, 422, 534, 315. 165 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 126/422/534: 128-512 KiB PRG und 128-512 KiB CHR-ROM,
  Submapper 0 ohne Batterie. A001 aktiviert das ueberlagerte
  Outer-Latch, 6803=0 setzt MMC3-Modus. Nur 6800 fuer
  Bankwahl sowie MMC3 R6/R2. Kein IRQ, Lock oder DIP-Zugriff.
  126: CHR A18 invertiert, HAL normalisiert Bit 5 fuer
  physische ROM-Reihenfolge (historische CRCs ggf. abweichend).
  422/534: CHR A19 invertiert, innerhalb 512 KiB nicht dekodiert.
  Volatiles WRAM kann laut Referenz bei Outer-Latch-Writes
  mitbeschrieben werden; Batterievarianten bleiben gesperrt.
- 315: 128-256 KiB PRG/CHR-ROM, Submapper 0 ohne Batterie.
  A001/6800, R6/R2; A17/A18-Outerblock ueber D1/D2.
  Nur normales MMC3, keine GNROM-Kombination D1+D2.
  Groessere ROM-Geometrien und CHR-RAM bleiben offen.
- Sieben Mock-Konfigurationen mit voller Payload, exakten
  Registertraces, schreibfreier Probe, Batterie-/Submapper-
  Sperren. Capability-Liste auf 165 aktualisiert.
- Referenzen: https://www.nesdev.org/wiki/NES_2.0_Mapper_534 ,
  https://www.nesdev.org/wiki/NES_2.0_Mapper_315 ,
  FCEUmm src/boards/126_422_534.c.
- Sanni-Original, Generator, Patchliste und Kernel unveraendert.
  Build, Mock-Lauf und Hardwaretests noch offen.


## J.Y. 91, Pegasus Golden Five und Mahjong 122 (2026-11-28)

- Drei weitere Mapper-IDs: 91, 104, 122. 161 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 91: 128 KiB PRG / 32-512 KiB CHR, Submapper 0.
  8000 adressgesteuerter Outer-Latch (ein Block), 7000
  PRG 8 KiB, 6000 CHR 2 KiB. Kein IRQ-/Mirroring-Register,
  keine RAM-Writes. Submapper 1 noch gesperrt.
- 104: 1280 KiB PRG / CHR-RAM, Submapper 0. 5 Outer-
  Bloecke, je 16 16-KiB-Baenke. Patch ergaenzt Bank 0.
  Konfliktfreie Adressen erhalten A14; kein Outer-Lock.
  RC-Power-up-Reset-Timing am echten Modul verifizieren.
- 122: 32/32 KiB, J.Y. Mahjong (Tuidaohu), Submapper 0.
  Aktuelle FCEUmm-Zuordnung statt historischer 184-Alias.
  CHR-Patch nutzt gerades PRG-Register fuer unteres 4-KiB-
  Fenster, konfliktfreie Adresse erhaelt A0. PRG unveraendert.
- Vier Mock-Konfigurationen mit voller Payload, Trace,
  schreibfreier Probe, Batteriesperre; Capability-Liste
  aktualisiert. Zwei eindeutige Generatorpatch-Anker geprueft.
- Referenzen: https://www.nesdev.org/wiki/INES_Mapper_091 ,
  https://www.nesdev.org/wiki/INES_Mapper_104 ,
  FCEUmm src/boards/91.c und 122.c. NESdev-Historie von
  122 weicht ab; konkrete Platinenzuordnung noch testen.
- 399 bleibt offen wegen Flash-/CPLD-Board-Varianten.
- Sanni-Original, Generator selbst und Kernel unveraendert.
  Build, Mock-Lauf und Hardwaretests noch offen.


## KS7032, VRC/PAL und weitere Multicarts (2026-11-28)

- Vier weitere Mapper-IDs: 142, 272, 380, 396. 158 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 142: 128 KiB PRG/CHR-RAM, Submapper 0. KS202-Register
  E000=1/F000=0..15. Generatorpatch nutzt nur das eindeutige
  8000-ROM-Fenster, statt die strittige 6000-ROM/RAM-
  Dekodierung zu benutzen. Keine IRQ-/RAM-Register.
- 272: 128/128 KiB PRG/CHR, Submapper 0. VRC/PAL mit
  B000/B001-Nibbles; keine PRG-Swap-Logik. Unnoetige
  9002/9004-Mirroring-Initialisierung unterdrueckt.
- 380: 512 KiB PRG/CHR-RAM, Submapper 0, 970630C.
  F201-F27D NROM-128, A8=0 (keine DIP-Leseumleitung).
- 396: 256 KiB PRG/CHR-RAM, Submapper 0/1. Outer A000,
  Inner 8000, konfliktfreie Adresse im jeweiligen 8-KiB-
  Dekodierfenster. Andere Submapper gesperrt.
- Fuenf neue Mock-Konfigurationen. Veraltete feste
  Capability-Referenzliste auf alle 158 Profile aktualisiert.
- Referenzen: https://www.nesdev.org/wiki/INES_Mapper_142 ,
  FCEUmm src/boards/272.c, 380.c, 396.c.
- 399 bleibt offen: Upstream E001 ist in dokumentiertem
  Submapper 0 ein IRQ-Register, nicht PRG-Bankwahl; die
  Submapper-1-Verdrahtung muss separat qualifiziert werden.
- Sanni-Original, Generator selbst und Kernel unveraendert.
  Ein Generatorpatch, eindeutiger Quelltextanker geprueft.
  Build, Mock-Lauf und Hardwaretests noch offen.


## Malee 2, Realtec und Asder NTD-03 (2026-11-28)

- Drei weitere Mapper-IDs: 55, 236, 290. 154 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 55: 48/8 KiB Dateigeometrie, 32 KiB Haupt-ROM plus
  2 KiB Zusatz-ROM bei 6000, achtfach wiederholt wie
  Upstream und Nestopia-Layout. Keine Bankregister,
  kein Zugriff auf RAM bei 7000. NES2-Header 2 KiB WRAM.
- 236: Realtec, 128/64 und 256/128 KiB PRG/CHR-ROM
  sowie 512 KiB PRG/CHR-RAM. Lower/Upper-Adresslatch,
  NROM-128; keine Solder-Pad-Leseumleitung. Patch
  begrenzt das obere Latch der CHR-RAM-Platine auf A0-A2.
- 290: Asder NTD-03, manuelle Profile 128-512 KiB PRG,
  64-256 KiB CHR. Patch setzt A7 fuer NROM-128, damit
  ungerade 16-KiB-Baenke nicht als gerade gelesen werden.
  Exakte CHR-Adressdekodierung. Adresse unveraendert,
  konfliktfreies ROM-Datenbyte fuer beide Addresslatches.
- Sechs Mock-Konfigurationen inkl. Payload, Registertrace,
  schreibfreier Probe, Batteriesperre; 55 komplett ohne Writes.
- Referenzen: https://www.nesdev.org/wiki/INES_Mapper_055 ,
  https://www.nesdev.org/wiki/INES_Mapper_236 ,
  https://www.nesdev.org/wiki/NES_2.0_Mapper_290 .
- 43 bleibt offen: nichtlineares PRG-Layout und Expansion-
  Reads bei 5000 muessen getrennt behandelt werden.
  246 bleibt wegen batteriegepuffertem WRAM und speziellen
  Vektor-Reads offen.
- Sanni-Original, Generator selbst und Kernel unveraendert.
  Zwei Generatorpatches. Build, Mock-Lauf und Hardwaretests
  noch offen.


## Caltron, Waixing FS304 und Nanjing (2026-11-28)

- Drei weitere Mapper-IDs: 41, 162, 163. 151 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 41: Caltron 6-in-1, 256/128 KiB PRG/CHR, Submapper 0.
  Adresse $6000-$67FF waehlt PRG und CHR-Outerbank; A2
  aktiviert Inner-CHR-Latch. Upstream setzt diesen Zustand
  vor jeder CHR-Bank. Inner-Latch konfliktfrei in PRG-ROM,
  doppelte Upstream-Strobes unveraendert. Kein WRAM.
- 162/163: 1024/2048 KiB PRG, CHR-RAM, Submapper 0,
  ohne Batterie. Expansion-Register 5300 (Mode 7/4),
  5200 (Outer), 5000 (Inner). Keine WRAM-, Schutz- oder
  Toggle-Register. Katalogeintraege mit Batterie bleiben
  durch die globale Batteriesperre blockiert; vorerst
  vor allem manuell nutzbare Profile. Spaeter gesondert
  ROM-only-Freigabe fuer Batterievarianten pruefen.
- Fuenf neue Mock-Konfigurationen mit voller Payload,
  Registertrace, schreibfreier Probe und Batteriesperre.
- Referenzen: https://www.nesdev.org/wiki/INES_Mapper_041 ,
  Mesen2 Ntdec/Caltron41.h, Waixing/Waixing162.h und Nanjing.h.
- 29 bleibt offen: Flash-Write-Enable ueber EXP0 muss
  hardwareseitig geprueft werden. 122 ist historischer
  Alias von 184, konkreter Katalogeintrag nicht eindeutig.
- Sanni-Original, Generator, Patchliste und Kernel unveraendert.
  Build, Mock-Lauf und physische Tests noch offen.


## TAM-S1, FS305 und 810449-C-A1 (2026-11-28)

- Drei weitere Mapper-IDs: 97, 178, 227. 148 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 97: Irem TAM-S1, 256 KiB PRG / CHR-RAM, Submapper 0.
  Fixiert letzte Bank unten, nicht erste wie Mapper 180.
  Generatorpatch liest alle 16 Baenke im oberen Fenster
  nach expliziter Bankwahl am unteren Register $8000.
- 178: FS305, 512/1024 KiB PRG / CHR-RAM, Submapper 0.
  NROM-256-Modus, nur 4800/4801/4802. Unterdrueckt
  unnoetige RAM-Bankinitialisierung 4803; keine RAM-Writes.
  Originale wiederholte Bankwahl pro 512-Byte-Block bleibt.
  Andere Submapper und Batterievarianten gesperrt.
- 227: 512/1024 KiB PRG / CHR-RAM, Submapper 0 ohne
  Batterie. NROM-256, A3-A6/A8, kein DIP-Read-Modus.
  Generatorpatch ergaenzt A8 fuer die obere 512 KiB.
  Konfliktfreies Datenbyte bei unveraenderter Adresse.
  Submapper 1/2 bleiben offen.
- Fuenf neue Mock-Konfigurationen mit voller Payload,
  Registertrace, schreibfreier Probe und Batteriesperre.
- Referenzen: https://www.nesdev.org/wiki/Irem_TAM-S1_pinout ,
  https://www.nesdev.org/wiki/INES_Mapper_178 ,
  https://www.nesdev.org/wiki/INES_Mapper_227 .
- Sanni-Original, Generator selbst und Kernel unveraendert.
  Zwei Generatorpatches. Build, Mock-Lauf und Hardwaretests
  noch offen.


## NTDEC 2722, Color Dreams und Sunsoft-3R (2026-11-28)

- Vier weitere Mapper-IDs: 40, 46, 93, 144. 145 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 40: 64/8 KiB PRG/CHR, Submapper 0, NTDEC 2722.
  Nur E000-Dekodierung (Upstream FFFF) fuer das 8-KiB-
  Fenster C000. Fehlender CHR-Fall per Generatorpatch
  zur vorhandenen festen 8-KiB-Routine hinzugefuegt.
  Submapper 1 mit Outer-Bank bleibt gesperrt.
- 46: 128-1024 KiB PRG, 64-1024 KiB CHR, Submapper 0.
  Outer-Latch 6000, inneres PRG-Latch konfliktfrei.
  Generatorpatch korrigiert CHR-Bankanzahl (4-KiB-Exponent,
  8-KiB-Fenster). Keine WRAM-Zugriffe ausser Banklatch.
- 93: 128 KiB PRG / CHR-RAM, Sunsoft-3R. Unterdrueckt
  unnoetigen 6000-Zugriff; PRG-Latch mit CHR-RAM-enable
  und konfliktfreiem ROM-Byte. Fantasy Zone im Katalog.
- 144: 32-128 KiB PRG, 8-128 KiB CHR, Color Dreams
  mit OR-Verhalten von Bit 0. Exakt passendes ROM-Byte
  vermeidet auch diese Sonderform des Buskonflikts.
- Fuenf neue Mock-Konfigurationen mit Payload, Trace,
  schreibfreier Probe und Batteriesperre.
- Referenzen: NESdev Mapper 040/093, Color Dreams;
  Mesen2 Mapper40.h, ColorDreams46.h, ColorDreams.h,
  Sunsoft93.h. 35 bleibt wegen widerspruechlicher
  ASIC-/CHR-Beschreibung offen.
- Sanni-Original, Generator selbst und Kernel unveraendert.
  Zwei streng passende Generatorpatches hinzugefuegt.
  Build, Mock-Lauf und physische Tests noch offen.


## Scrambled MMC3 und Waixing BS-5 (2026-11-28)

- Drei weitere Mapper-IDs: 114, 182, 286. 141 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 114/182: 128/256 KiB PRG und 128/256 KiB CHR, Submapper 0.
  A000=4/6 waehlt MMC3 R6/R2, C000 schreibt die Bank.
  6000=0 deaktiviert NROM-Override. 6001 waehlt laut
  NESdev 256 KiB statt 128 KiB CHR-Outerbank; HAL haelt
  dieses Register fuer die freigegebenen Geometrien auf 0.
  182 ist historische Alias-ID; 114 Submapper 1 mit anderer
  Scrambling-Tabelle bleibt gesperrt. Keine IRQ-/RAM-Enable-
  Register. Echte 182-Platinen ohne Outer-Register und ihre
  RAM-Dekodierung im Hardware-Audit pruefen.
- 286: Waixing BS-5, 128/64 KiB, Submapper 0.
  A0F0-A0FF: 8-KiB-PRG-Selektion, A4-A7 aktivieren alle
  vier DIP-Positionen. 8000-801F: 2-KiB-CHR-Selektion.
  Exakte Upstream-Adressen und konfliktfreies ROM-Datenbyte.
- Fuenf Mock-Konfigurationen mit voller Payload, exakten
  Registertraces, schreibfreier Probe, Batteriesperre und
  negativem Submapper-1-Test.
- Referenzen: https://www.nesdev.org/wiki/INES_Mapper_114 ,
  Mesen2 Mmc3Variants/MMC3_114.h, MMC3_182.h, Waixing/Bs5.h.
  245 bleibt wegen dokumentiertem batteriegepuffertem WRAM
  gesperrt. 315 GNROM-Modus und 252/253 CHR-RAM-Overlay
  erfordern weitere Pruefung.
- Sanni-Original, Generator, Patchliste und Kernel unveraendert.
  Build, Mock-Lauf und physische Tests noch offen.


## Kombinierte Multicart- und Jaleco-Flankenlatches (2026-11-28)

- Vier weitere Mapper-IDs: 62, 519, 72, 92. 138 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 62: 512/256, 1024/512, 2048/1024 KiB PRG/CHR.
  PRG 32-KiB-Modus, High-Bit A6 ab Bank 32; CHR
  kombiniert A0-A4 mit D0/D1. Exakte Adress-/Datenpaare.
- 519: EH8813A, 64/32, 128/64, 128/128 KiB.
  Nur A1/A2 fuer PRG, D0-D3 fuer CHR; DIP-Leseumleitung
  A6 bleibt aus. 256-KiB-PRG-Variante nicht freigegeben,
  da dokumentiertes Mesen2-Modell nur vier 32-KiB-Baenke
  adressiert. Weitere Platinen separat qualifizieren.
- 72/92: JF-17/19, 128/128 bzw. 256/128 KiB.
  D7-Flanke fuer PRG, D6 fuer CHR. Originale Reset- und
  Assert/Deassert-Schreibfolge, konfliktfreies ROM-Datenbyte.
  Keine Sound-Kommandobits D4/D5. JF-19 schaltet das obere
  16-KiB-Fenster, JF-17 das untere.
- Alle Profile Submapper 0 ohne Batterie. Sieben neue
  Mock-Konfigurationen mit Payload, Registertrace und
  schreibfreier Probe, Batteriesperre; CHR-Testmuster
  bei 62 unterscheidet auch obere 256-KiB-Bloecke.
- Referenzen: Mesen2 Unlicensed/Mapper62.h, Eh8813A.h,
  Jaleco/JalecoJf17_19.h; gepinntes OSCR NES.cpp.
- Sanni-Original, Generator, Patchliste und Kernel unveraendert.
  Build, Mock-Lauf und physische Tests noch offen.


## Quattro BF9096, Kaiser KS7013B und X1-017 (2026-11-28)

- Drei weitere Mapper-IDs: 232, 312, 552. 134 von 195 Upstream-
  PRG-Switch-IDs mit begrenzten Freigaben.
- 232: 256 KiB PRG / CHR-RAM, Submapper 0, normale BF9096-
  Verdrahtung. Outer D4/D3 im unteren PRG-Fenster, Inner
  D1/D0 im oberen. Konfliktfreie Adressen erhalten A14.
  Generator setzt historische CRC-Heuristik auf null; die
  normale Upstream-Schleife entspricht Submapper 0. Varianten
  mit vertauschten Outer-Bits (Submapper 1) bleiben gesperrt.
- 312: 128 KiB PRG / 8 KiB CHR-RAM, Submapper 0. Nur 6000
  als Banklatch, kein RAM. KS7013 und KS7013B nicht gleichsetzen;
  Katalogzuordnung bei Hardwaretest anhand PCB/CRC pruefen.
- 552: X1-017 mit physischer PRG-Bankreihenfolge; 128 KiB PRG,
  128/256 KiB CHR, Submapper 0 ohne Batterie. Die sechs
  PRG-Datenbits werden wie im Original vertauscht. Keine
  RAM-Permission- oder IRQ-Writes. Manuelles NES2-Profil;
  5 KiB internes RAM auf 8 KiB Header-Groesse aufgerundet
  (5 KiB nicht exakt darstellbar). Batterievarianten gesperrt.
- Vier Mock-Konfigurationen fuer vollstaendigen Payload,
  Registertrace, NES2-Header und schreibfreie Probe;
  Batterie- und 232-Submapper-1-Negativtests.
- Referenzen: Mesen2 Codemasters/BF9096.h, Kaiser/Kaiser7013B.h,
  Taito/TaitoX1017.h; https://www.nesdev.org/wiki/Taito_X1-017 ,
  https://forums.nesdev.org/viewtopic.php?t=25978 .
- Sanni-Original, Generator, Patchliste und Kernel unveraendert.
  Build, Mock-Lauf und physische Tests noch offen.


## NTDEC, HP-898F und Retro-Bit INX-007T (2026-11-28)

- Drei weitere Mapper-IDs: 261, 319, 470. 131 von 195 Upstream-
  PRG-Switch-IDs mit begrenzten Freigaben.
- 261: 256/128 KiB PRG/CHR, Submapper 0, NTDEC 810544-C-A1.
  NROM-128 per A9-A7/A5, CHR per A3-A0. Exakte Upstream-
  Adressen, konfliktfreies ROM-Datenbyte statt ignoriertem
  Datenoperand. Keine sonstigen Register.
- 319: 128/64 KiB, Submapper 0, HP-898F/KD-7/9-E.
  Ausschliesslich 6004=40/48/50/58 fuer NROM-256 und 6000
  fuer CHR-Bank. Physische NES2-Reihenfolge statt alter UNIF-
  Bankpermutation. Mehrere Eintraege im generierten Katalog.
- 470: 1024 KiB PRG / 8 KiB CHR-RAM, Submapper 0.
  INX-007T-V01, Battletoads-Double Dragon (Retro-Bit).
  Outer-Latch 5000=0..3, AOROM innerer Latch 0..7
  mit bestehender Buskonflikt-Vermeidung; keine Flash-
  Kommandos oder RAM-Freigaben. Katalog bereits vorhanden,
  Payload-CRC 55AB5439. Manueller NES2-Header 8 KiB CHR-RAM.
- 3 Mock-Konfigurationen mit voller Payload, Banktrace,
  schreibfreier Probe, NES2-Header und Batteriesperre.
- Quellen: https://www.nesdev.org/wiki/NES_2.0_Mapper_261 ,
  https://www.nesdev.org/wiki/NES_2.0_Mapper_319 ,
  https://www.nesdev.org/wiki/NES_2.0_Mapper_470 .
- Sanni-Original, Generator, Patchliste und Kernel unveraendert.
  Build, Mock-Lauf und physische Tests noch offen.


## BNROM, Study and Game und Oeka Kids (2026-11-28)

- Drei weitere Mapper-IDs: 34, 39, 96. 128 von 195 Upstream-
  PRG-Switch-IDs mit begrenzten Freigaben.
- 34: nur expliziter Submapper 2 (BNROM), 64/128 KiB PRG,
  CHR-RAM. Upstream-NINA-Zugriff 7FFD wird im HAL unterdrueckt;
  keine WRAM-Writes. NINA-001 und uneindeutiger Submapper 0
  bleiben gesperrt. Manueller NES2-Header mit 8 KiB CHR-RAM.
- 39: 1024 KiB PRG / CHR-RAM, 32-KiB-Latch laut Mesen2
  Unlicensed/Mapper39.h; historische Mapper-241/58-Zuordnungen
  nicht automatisch gleichsetzen. Manuelles Profil.
- 96: 128 KiB PRG / 32 KiB CHR-RAM, Oeka Kids. Nur D0/D1
  fuer PRG, kein CHR-RAM-Dump. Manueller NES2-Header mit
  32 KiB CHR-RAM und vertikalem Mirroring.
- Alle drei verwenden den vorhandenen konfliktfreien Latch-Pfad
  und Sannis originale 32-KiB-PRG-Schleife. Batterie gesperrt.
  Vier Mock-Konfigurationen mit Payload, Registerwerten, Header,
  schreibfreier Probe und Batteriesperre; NINA-Negativtest.
- 227 bleibt offen: Upstream maskiert PRG-Bank mit 0x0F,
  die dokumentierte 1-MiB-Platine braucht zusaetzlich A8.
- Quellen: https://www.nesdev.org/wiki/INES_Mapper_034 ,
  https://www.nesdev.org/wiki/INES_Mapper_096 ,
  https://www.nesdev.org/wiki/INES_Mapper_227 ,
  Mesen2 Unlicensed/Mapper39.h und Mapper227.h.
- Sanni-Original, Generator, Patchliste und Kernel unveraendert.
  Build, Mock-Lauf und physische Tests noch offen.


## FK23C, MRCM und GN45 MMC3-Nachbauten (2026-11-28)

- Drei weitere Mapper-IDs: 176, 196, 366. 125 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 176: nur Submapper 0, 256/128 oder 512/512 KiB PRG/CHR,
  ohne Batterie. Original 5FF3=0, 5FF0=1 und Outer-Bank-
  Auswahl bleiben erhalten. A001=0 statt 80 setzt WRAM-Modus
  zurueck, ohne RAM zu aktivieren. Kein Extended-MMC3/CNROM.
- 196: 128 KiB PRG und 128/256 KiB CHR, Submapper 1/2.
  Logisches MMC3-Datenregister 8001 wird auf 8002/8004
  abgebildet. Submapper 0 unbekannt, 3 hat andere PRG-
  Banklogik (189-artig), daher weiter gesperrt. Abweichende
  physische Adresse nutzt ggf. anderen Kernel-Timingpfad.
- 366: vorerst 512/512 KiB PRG/CHR, Submapper 0 ohne Batterie.
  GN45 Outer-Latch bei 6800/6810/6820/6830, niemals A7
  (WRAM/Lock). A001=0, kein RAM-Enable. Vergleich mit Mesen2
  BmcGn45.h; kein Katalogeintrag, manuelle Auswahl. Physische
  Latch-Initialisierung und Timing im Audit pruefen.
- 52: Lock bis zum Reset und moegliches PRG-RAM-Overlay,
  gemischte CHR-ROM/RAM-Varianten; noch keine Freigabe.
- Quellen: gepinntes OSCR NES.cpp, Mesen2 Waixing/Fk23C.h,
  Mmc3Variants/MMC3_196.h, BmcGn45.h;
  https://www.nesdev.org/wiki/INES_Mapper_176 ,
  https://www.nesdev.org/wiki/INES_Mapper_196 ,
  https://www.nesdev.org/wiki/INES_Mapper_052 .
- 5 weitere Mock-Konfigurationen. Sanni-Original, Generator,
  Patchliste und Kernel unveraendert. Build, Mock-Lauf und
  physische Tests noch offen.


## TXC, NTDEC und weitere Adress-Latches (2026-11-28)

- 4 weitere Mapper-IDs: 189, 213, 221, 288. 122 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 189: exakt 128/128 oder 256/256 KiB PRG/CHR. PRG-Latch
  $4132, CHR per MMC3-Register 2. A001=80 unterdrueckt,
  keine RAM-Freigabe. Submapper 0 ohne Batterie.
- 213: 128/64 KiB, Adressbits A1/A2 fuer PRG, A3-A5 fuer CHR.
  221: 512 KiB PRG/CHR-RAM, zwei Adress-Latches; nur NROM-128.
  288: 128/64 KiB, A3/A4 PRG, A0-A2 CHR. Adressen bleiben
  exakt erhalten, ROM-Datenbyte wird fuer Buskonfliktvermeidung
  gespiegelt. Keine SRAM-/Flash-Freigabe.
- Verglichen mit Mesen2: Txc/MMC3_189.h, Unlicensed/Mapper213.h,
  Ntdec/Mapper221.h, Unlicensed/Gkcx1.h. 46 hat eine abweichende
  CHR-Schleifenlaenge, 290 selektiert in Sannis PRG-Schleife
  nicht eindeutig die ungerade 16-KiB-Bank. Beide offen.
- 5 neue Mock-Konfigurationen. Sanni-Original, Generator und
  Patchliste unveraendert. Kein Kernel-Edit. Build, Mock-Lauf
  und physische Tests noch offen.


## FDS-Konvertierungen und CPU-ROM-Fenster (2026-11-28)

- Vier weitere Mapper-IDs: 42, 50, 120, 125; 118 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- Kernel develop 8d8abdf: schneller NES_PRG-Pfad muss /ROMSEL
  bei CPU-Adressen unter 8000 high halten. Vorher wurde es
  bedingungslos low gesetzt. Legacy-Pfad und obere PRG-Fenster
  unveraendert. Elektrische Messung offen.
- 42: 128 KiB PRG / 0 oder 128 KiB CHR, Submapper 0. Erst 12
  8-KiB-Baenke bei 6000, dann festes 32-KiB-Fenster bei 8000.
  CHR-Patch korrigiert 4-KiB- auf 8-KiB-Baenke (Mesen2);
  Submapper 2 (160 KiB PRG) bleibt gesperrt.
- 50: 128 KiB PRG / CHR-RAM. Patch korrigiert 4122 (IRQ) zu
  4022 (Bankregister) und relative Dump-Offets auf 4000-6000,
  also CPU C000-DFFF. Original-Bitpermutation unveraendert.
- 120: 96 KiB PRG / CHR-RAM, genaue Geometrie; 8 x 8 KiB
  bei 6000 und 32 KiB fest bei 8000. 125 (LH32): 128 KiB PRG,
  ausschliesslich Banklatch 6000, volatile RAM bei C000 nicht
  dumpen oder beschreiben. NES2-Header 8 KiB PRG/CHR-RAM.
- 43: Upstream-Bankfolge wiederholt physische 8-KiB-Baenke und
  liest dasselbe 5000-Fenster mehrfach; 142: Mesen2 weist
  6000 ohne ROM-Enable dem WorkRAM zu. Beide weiter gesperrt.
- Referenzen: gepinntes OSCR NES.cpp, Mesen2
  Unlicensed/Mapper42.h, Mapper43.h, Mapper50.h, Mapper120.h,
  Whirlwind/Lh32.h, Kaiser/Kaiser202.h.
- 5 neue Mock-Konfigurationen. Sanni-Original und Generator
  unveraendert; zwei kleine deterministische Patches.
  Kompilierung, Mock-Lauf und Hardwaretest offen.
  Kernel und NES-Paket gemeinsam aktualisieren.


## Sunsoft 3 / VRC1: kurzer Register-Strobe (2026-11-28)

- Zwei weitere Mapper-IDs: 67 (Sunsoft 3), 75 (Konami VRC1).
  Beide 128/128 KiB PRG/CHR, Submapper 0, ohne Batterie.
  114 von 195 Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- Kernel develop 78ceaa8 implementiert den bisherigen NES_REG-
  Stub (Modus 14) mit dem qualifizierten X1600-MMIO-Pfad:
  exakt F800 (0-7) bzw. E000 (0-15), ein Byte, kein langsamer
  Fallback. Kurzer Strobe ohne normalen 1-us-High-Hold,
  1-us-Nachlauf wie upstream. Modus 10 unveraendert.
- Sanni write_reg_byte wechselt M2 und ROMSEL gleichzeitig auf
  einem AVR-Port; auf X1600 liegen sie auf unterschiedlichen
  GPIO-Baenken. Die rund 33 ns Flankenabstand sind NICHT
  garantiert. Keine Batterie-Freigabe; elektrische Messung offen.
- HAL unterscheidet den MMC1-Serial-Bitpfad vom Register-Strobe
  mit mehreren Datenbits. 67: F800 PRG, 8800 2-KiB CHR.
  75: 8000 PRG, E000 CHR-Low-Nibble, 9000 CHR-Bit4.
  Sannis Bankloops unveraendert. Keine IRQ-/RAM-Register.
- Referenzen: gepinntes OSCR NES.cpp, Mesen2
  Core/NES/Mappers/Sunsoft/Sunsoft3.h und Konami/VRC1.h.
- 153 und 159 bleiben bis zur gesonderten Save-RAM/EEPROM-
  Qualifizierung gesperrt. Keine Freigabe durch blossen Mapper-ID-
  Gleichlauf. Zwei neue Mock-Faelle inklusive fehlendem Strobe,
  Batteriesperre, Payload und Trace. Build/Mock/Hardware offen.
  Kernel und NES zusammen aktualisieren.


## Konami VRC und Taito X1-005/X1-017 (2026-11-28)

- 5 weitere Mapper-IDs: 23, 73, 80, 82, 207. 112 von 195
  Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 23: 128/128 KiB, Submapper 1 (VRC4f), 2 (VRC4e), 3 (VRC2b).
  Gepinnter Generatorpatch ersetzt die ROM-Datums-Heuristik
  durch logischen B001-Zugriff; HAL waehlt B004 nur fuer Submapper 2.
  Nur passendes Swap-Register 9002 bzw. 9008, keines fuer VRC2b.
  Keine RAM-/IRQ-/EEPROM-Operationen. 512-KiB-CHR-Varianten offen.
- 73: 128 KiB PRG / CHR-RAM, F000 Bankregister, keine IRQ- oder
  RAM-Steuerung. Batterievarianten weiterhin gesperrt.
- 80/207: X1-005, 128 bzw. 256 KiB PRG, 128 KiB CHR.
  82: historisches Mapper-82-Layout, 128 KiB PRG, 128/256 KiB CHR.
  Nur 7EFA (PRG), 7EF6 (Modus/Mirroring), 7EF0/1 (2-KiB-CHR).
  Kein RAM-Enable 7EF7-9, keine IRQ-Register. 207 Bit7-CHR-
  Mirroring nicht gesetzt. 552 (physische X1-017-Adressreihenfolge)
  separat; keine automatische Gleichsetzung mit Mapper 82.
- 67/75: upstream write_reg_byte mit enger M2-/ROMSEL-Kopplung,
  Timing-Audit erforderlich, noch keine Freigabe.
- Quellen: https://www.nesdev.org/wiki/VRC2_and_VRC4 ,
  https://www.nesdev.org/wiki/INES_Mapper_073 ,
  https://www.nesdev.org/wiki/INES_Mapper_080 ,
  https://www.nesdev.org/wiki/INES_Mapper_082 .
- 8 neue Mock-Konfigurationen. Sanni-Original und Generator
  unveraendert, ein deterministischer Patch. Kein Kernel-Edit.
  Build, Mock-Lauf und physische Tests noch offen.


## Kaiser und weitere einfache Adress-Latches (2026-11-28)

- 4 weitere Mapper-IDs: 56 (KS202/KS7022C), 201 (Novel Diamond),
  214 (NROM-128 Multicart), 235 (Golden Game 100-in-1).
  107 von 195 Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 56: nur 256/128 KiB ROM ohne Batterie. E000=1 waehlt PRG-
  Fenster 8000, F000 setzt Low-Nibble und PAL-A17, FC00 waehlt
  1-KiB-CHR-Bank; dabei kann auch das PRG-Low-Nibble wechseln.
  Keine IRQ- oder WRAM-Steuerregister. Manueller NES2-Header
  mit 8 KiB volatilem PRG-RAM. Originalbankfolge unveraendert.
- 201/214: AddressLatch mit exakten Upstream-Adressen und
  konfliktfreiem ROM-Datenbyte; Grenzen entsprechend Mesen2
  (201: 2 PRG-Bits/3 CHR-Bits; 214: 2 PRG-/2 CHR-Bits).
  Nur Submapper 0 ohne Batterie. Keine bekannten Eintraege
  im extra-banked-Katalog, manuelle Auswahl moeglich.
- 235: vorerst nur 1024 KiB PRG / CHR-RAM, A8/A9 = 0.
  Mesen2 und NESdev dokumentieren bei der 2-MiB-Variante Chip 0
  und 2; Sanni spricht 0 und 1 an. Groessere Varianten bis zum
  Chipselect-Review nicht freigegeben.
- 50: Sanni 4122 ist laut Mesen2 IRQ-Register, Bankregister
  dekodiert 4020. Zusaetzlich CPU-Lesefenster/ROM-Geometrie
  pruefen; noch kein Patch und keine Freigabe.
- 122: historische Sunsoft-184-Zuordnung, aber Katalog nennt
  J.Y.-Board. Platinenidentitaet vor Freigabe klaeren.
- Quellen: gepinntes OSCR NES.cpp, Mesen2
  Core/NES/Mappers/Kaiser/Kaiser202.h,
  Unlicensed/NovelDiamond.h, Mapper214.h, Bmc235.h, Mapper50.h;
  https://forums.nesdev.org/viewtopic.php?t=19314 ,
  https://www.nesdev.org/wiki/INES_Mapper_235 .
- 6 neue Mock-Konfigurationen. Sanni-Original, Generator und
  Patchliste unveraendert. Kein Kernel-Edit. Build, Mock-Lauf
  und elektrische/physische Tests noch offen.


## Diskrete Multicarts und Napoleon Senki (2026-11-28)

- 5 weitere Mapper-IDs: 15, 77, 225, 242, 255. Insgesamt
  103 von 195 Upstream-PRG-Switch-IDs mit begrenzten Freigaben.
- 15: nur dokumentierter 1024-KiB-Contra-Multicart ohne Batterie.
  Konflikt-Scan muss A0/A1=0 (NROM-256) erhalten; generischer
  Maskenparameter im vorhandenen Conflict-Scan. Keine Moduswechsel
  durch Adressverlagerung. 32-KiB-Mapper-Hacks nicht freigegeben.
- 77: 128/32 KiB ROM, CHR-ROM nur im 2-KiB-Fenster ab 0000,
  übriges PPU-RAM nicht dumpen. Konflikt-Scan, NES2-Header mit
  8 KiB externem PPU-RAM/Four-Screen, Katalogheader hat Vorrang.
- 225/255: gemeinsame AddressLatch-Policy, A14 High-Bank, A12
  PRG-Modus. Exakte PRG/CHR-Paare 256/128 bis 2048/1024 KiB.
  Keine Zugriffe auf Protection-RAM. Upstream-Adressen erhalten,
  ROM-Datenbyte spiegeln. 242 nur Submapper 1 mit 640/0 KiB:
  512-KiB-Hauptchip zuerst, 128-KiB-Ersatzchip danach. 512-KiB-
  Variante benötigt andere Upstream-Schleife und bleibt gesperrt.
- 97: upstream liest festes Fenster zuerst, laut Dokumentation
  liegt dort die letzte PRG-Bank. Reihenfolge vor Freigabe prüfen.
- Quellen: https://www.nesdev.org/wiki/INES_Mapper_015 ,
  https://www.nesdev.org/wiki/INES_Mapper_077 ,
  https://nescartdb.com/profile/view/2260/napoleon-senki ,
  https://www.nesdev.org/wiki/INES_Mapper_225 ,
  https://www.nesdev.org/wiki/INES_Mapper_242 .
- 6 neue Mock-Konfigurationen. Sanni-Original, Generator und
  Patchliste unverändert. Kein Kernel-Edit. Build, Mock-Lauf und
  elektrische/physische Tests noch offen.


## Einfache ROM-Latches und GTROM (2026-11-28)

- 7 weitere Mapper-IDs: 79, 111, 113, 146, 174, 177, 240.
  98 von 195 Upstream-PRG-Switch-IDs mit eingeschraenkten Freigaben.
- NINA-03/06 und 146 nutzen $4100, 32/64 KiB PRG und 16-64 KiB
  CHR; 113 erweitert PRG auf bis zu 256 KiB und CHR auf 128 KiB.
  16 KiB PRG bleiben offen, da upstream die 32-KiB-Schleife dort
  nicht ausfuehrt.
- GTROM 111: nur 512 KiB PRG/CHR-RAM und ohne Batterie. Einziger
  Schreibzugriff ist $5000 mit Banknummer 0-15; kein Flash-
  Kommandofenster und kein Latch-Read. Manueller NES2-Header
  mit 32 KiB PPU-RAM und Four-Screen-Flag. Verifizierter
  Katalogheader hat weiterhin Vorrang.
- 174: Adress-Latch, 128/64 KiB, exakte upstream-Adresse
  beibehalten, ROM-Datenbyte spiegeln. 177: dokumentierter
  konfliktfreier 32-KiB-Banklatch, 512/1024 KiB PRG ohne Batterie.
  240: upstream $5FFF, 128/128 KiB, ohne Batterie (bisherige
  Katalogeintraege mit Batterie bleiben gesperrt; Variantenpruefung
  beim Audit). Keine neue Kernel-Primitive.
- Quellen: https://www.nesdev.org/wiki/NINA-003-006 ,
  https://www.nesdev.org/wiki/INES_Mapper_113 ,
  https://www.nesdev.org/wiki/GTROM ,
  https://www.nesdev.org/wiki/INES_Mapper_174 ,
  https://www.nesdev.org/wiki/INES_Mapper_034 .
- 9 synthetische Konfigurationen, vollstaendige Payload- und
  Registertrace-Tests hinzugefuegt. Build/CI und Hardware offen.
  Sanni-Original, Generator und Patchliste unveraendert.


## Zyklische MMC3-Register und weitere CHR-Latches (2026-11-28)

- 4 weitere Mapper-IDs: 45, 87, 155, 184. 91 von 195 Upstream-
  PRG-Switch-IDs fuer eingeschraenkte ROM-Profile.
- 45 GA23C: exakt 256/0, 512/512, 1024/1024 KiB PRG/CHR,
  Submapper 0, keine Batterie. Vor der ersten vierteiligen
  Outer-Registerfolge jeder Phase setzt die HAL per $6001 den
  dokumentierten Registerindex und Lock zurueck. Kein Lock-Bit.
  Upstream-Writes pro 512-Byte-Block unveraendert. CHR_M2-Modus 12
  mit einem M2-Wechsel je Byte und direkter PPU-Datenabtastung
  auf qualifiziertem X1600 (Kernel develop d5ffe17), sonst Legacy-
  Fallback. Physische Timing-Qualifikation noch offen.
- 87 (J87) und 184 (Sunsoft-1): festes PRG und CHR-Latch an $6000;
  Original-Bankreihenfolge, keine WRAM-Freigabe ausser diesem
  boardspezifischen Register. 155 (MMC1A): 128/128 KiB, Submapper 0,
  ohne Batterie, gemeinsame bestehende MMC1-Serial-HAL.
- 74: physische CHR-ROM-Baenke 8/9 von CHR-RAM verdeckt.
  195: dynamische PPU-seitige RAM-Umschaltung, fuer vollstaendigen
  ROM-Dump eigener sicherer PPU-Registerpfad erforderlich. Beide
  bleiben gesperrt. Kein vorgetaeuschter ROM-Dump mit RAM-Daten.
- Quellen: https://www.nesdev.org/wiki/INES_Mapper_045 ,
  https://www.nesdev.org/wiki/INES_Mapper_087 ,
  https://www.nesdev.org/wiki/Sunsoft_1 ,
  https://www.nesdev.org/wiki/MMC1 ,
  https://www.nesdev.org/wiki/INES_Mapper_074 ,
  https://www.nesdev.org/wiki/INES_Mapper_195 .
- 8 neue Mock-Konfigurationen. Build, Mock-Lauf und Hardwaretest
  noch offen. Kernel und NES aktualisieren.


## Explizite M2-Pulsfolgen (2026-11-28)

- 7 weitere Mapper-IDs: 57/59/226/237/289/314/332, Submapper 0,
  begrenzte ROM-Geometrien ohne Batterie. 87 von 195 Upstream-PRG-IDs.
- Kernel develop b602132 (mit 63f6398): neue Busmodi 17 (PRG
  Pulse-Read/Write), 18 (CHR Pulse-Read), 19 (Address-Strobe).
  Acht M2-Pulse je Byte, zweimal acht je Registerwrite; nominell
  250 ns Halbperiode plus MMIO-Latenz. Vorbereitung/Nachlauf
  im Kernel, IRQ-Fenster pro Byte/Write statt ganzem 512-Byte-Block.
  Nur qualifizierter nativer X1600-NES-Slot, kein Legacy-Fallback.
- HAL erhaelt originalen Bankselect vor jedem 512-Byte-Block.
  Mapper 59: Adresse unveraendert, passendes ROM-Datenbyte statt
  undefiniertem AVR-Portwert; kein expliziter M2-Puls im Strobe.
  314 zunaechst nur 1024 KiB PRG / CHR-RAM; 332 genaue Paare.
- Kein Upstream-/Generator-/Patchlisten-Edit. Mock prueft Payload,
  Busmodi und Registerwiederholung. Build/CI und elektrische
  Messungen offen; reale Pulsdauer und Inter-Byte-Gaps zu messen.
- Mapper 45 bleibt gesperrt: zyklisches Outer-Register und
  CHR_M2-Pfad muessen separat geprueft werden. 
- Kernel und NES-Paket gemeinsam aktualisieren.


## Nicht-zweierpotente ROMs und kombinierte Latches (2026-11-28)

- 5 weitere Mapper-IDs: 63 (NTDEC 3072 KiB PRG), 107 (Magic Dragon),
  203 (35-in-1), 228 (Action 52/Cheetahmen II), 229 (31-in-1).
  Insgesamt 80 von 195 Upstream-PRG-IDs fuer eingeschraenkte ROM-Profile.
- Gemeinsame Exact-Geometry-Tabelle fuer HAL und Auswahlschema.
  Mapper 228 ausschliesslich 256/128 oder 1536/512 KiB PRG/CHR.
  Mapper 63 ausschliesslich 3072/0 KiB. PRG-Auswahl bis 3072 KiB.
  iNES-Laengenfelder koennen beide Sondergroessen exakt darstellen.
- Sannis Original-228-Algorithmus erwartet fuer 1536 KiB den
  Exponenten 6 (1024 KiB plus separater dritter 512-KiB-Chip).
  Chip 2 ist nicht bestueckt, Chip 3 folgt auf Chip 1 im Dump.
  Mapper 63 upstream 192 x 16 KiB, Adress-Latch, keine CHR-ROM.
  Keine Aenderung an Upstream, Generator oder Patchliste.
- 228: kombinierte Adress-/Datenpolicy, D0/D1 bleiben unveraendert,
  nur originaler ROM-Registerbereich. Elektrische OE-/WE- und
  Buskonfliktfreiheit noch nicht vermessen; keine Hardwarefreigabe.
  107/203: Konflikt-Scan, 63/229: Adresse erhalten und ROM-Byte
  spiegeln. Keine SRAM-/Flash-Freigaben.
- Referenzen: https://www.nesdev.org/wiki/INES_Mapper_228 ,
  https://nescartdb.com/profile/view/1271/action-52 ,
  https://www.nesdev.org/wiki/INES_Mapper_063 ,
  https://www.nesdev.org/wiki/INES_Mapper_203 ,
  https://www.nesdev.org/wiki/INES_Mapper_229 ,
  https://www.nesdev.org/wiki/User:Lidnariq/Discrete_Logic_Table .
- Synthetische Payload- und Chipselect-Regressionen hinzugefuegt.
  Build/CI und reale Hardwaretests noch offen.


## Adress-Latches und Low-Address-Register (2026-11-28)

- Neun weitere Mapper-IDs: 31, 38, 58, 61, 86, 140, 200, 202, 212.
  Insgesamt 75 von 195 Upstream-PRG-IDs fuer eingeschraenkte ROM-Profile.
- AddressLatch: genaue Sanni-Adresse beibehalten, Datenbyte ohne
  funktionale Bedeutung durch aktuell gelesenen ROM-Wert ersetzen.
  Damit kein Datenbuskonflikt durch absichtlich abweichende Werte,
  keine Adressverlagerung. Nur dokumentierte adressbasierte Mapper.
  61 vorerst nur 512 KiB PRG / CHR-RAM; 200/212 max. 128 KiB PRG.
- LowLatch: nur die spezifischen ROM-Bankregister 5FF8-5FFF (31),
  7000 (38) oder 6000 (86/140). Keine generische WRAM-Freigabe.
  86: Sprachsteuerung an 7000 wird nie angesprochen. Batterie-
  Sperren bleiben. Submapper 0, begrenzte Zweierpotenz-Geometrien.
- Quellen: https://www.nesdev.org/wiki/INES_Mapper_031 ,
  https://www.nesdev.org/wiki/INES_Mapper_061 ,
  https://www.nesdev.org/wiki/INES_Mapper_086 ,
  https://www.nesdev.org/wiki/INES_Mapper_200 ,
  https://www.nesdev.org/wiki/INES_Mapper_202 ,
  https://www.nesdev.org/wiki/INES_Mapper_212 .
  58: https://forums.nesdev.org/viewtopic.php?t=14767 .
- Sanni-Original, Generator und Patchliste unveraendert. Neue
  Mock-Modelle pruefen komplette Payloads, schreibfreie Probe,
  exakte Adressfolge, Datenbuskonflikte und Batteriesperre.
  Build/CI und physische Tests noch offen. Timing-Audit muss auch
  den zusaetzlichen ROM-Read vor Adress-Latch-Writes beruecksichtigen.
- 63/228: nicht-zweierpotente PRG-Geometrien; weitere Multicarts
  mit kombinierten Adress-/Datenregistern, Flash oder speziellen
  M2-Pulsen bleiben vorerst gesperrt.


## MMC3 Outer-Bank-Familie (2026-11-28)

- 10 weitere Mapper-IDs: 12, 37, 44, 47, 49, 115, 116, 134, 248, 351.
  66 von 195 Upstream-PRG-IDs fuer eingeschraenkte ROM-Profile.
- Eigene gemeinsame OuterMmc3-Registerpolicy: originale Bankloops,
  adress-/datenbezogene Freigaben, PRG-/CHR-Phase, begrenzte absolute
  Banknummer vor AVR-kompatibler uint8_t-Wandlung. Kein genereller
  Zugriff auf RAM-Fenster. Batterie-Sperre bleibt bestehen.
- Bei 37/47/49 ersetzt das Outer-Latch das PRG-RAM; daher A001=80
  wie upstream notwendig. Bei 44 ist A001 selbst das Outer-Register.
  115/248: 600x unabhaengig vom RAM-Enable. 116: nur Submapper 0/1/2
  (kein Reset-Multicart). 47: zwei deterministische Patches korrigieren
  den upstream adressbasierten Bankselect zum dokumentierten D0-Latch.
- 74/195: CHR-RAM verdeckt Teile des CHR-ROMs; 176: viele
  ASIC-/RAM-/Flash-Varianten; 126/422/534: gated RAM-Overlay.
  Diese nicht pauschal aktivieren. 52/224/245 ebenfalls offen.
- Quellen: https://www.nesdev.org/wiki/INES_Mapper_037 ,
  https://www.nesdev.org/wiki/INES_Mapper_047 ,
  https://www.nesdev.org/wiki/INES_Mapper_049 ,
  https://www.nesdev.org/wiki/INES_Mapper_115 ,
  https://www.nesdev.org/wiki/INES_Mapper_116 ,
  https://www.nesdev.org/wiki/INES_Mapper_134 ,
  https://www.nesdev.org/wiki/NES_2.0_Mapper_351 ,
  https://www.nesdev.org/wiki/MMC3_with_CHR_ROM_and_CHR_RAM .
- Mock-Bankmodelle mit unterschiedlichen CHR-Daten oberhalb 256 KiB
  und Payload-/Write-Tests hinzugefuegt. Build/CI und elektrische
  Qualifizierung stehen aus; keine physische Freigabe behauptet.


## MMC5, Bandai FCG und Namco 163 (2026-11-28)

- Neun weitere Mapper-IDs: 5, 16, 19, 27, 90, 148, 157, 209, 211.
  56 von 195 Upstream-PRG-IDs fuer begrenzte ROM-Profile.
- MMC5: ausschliesslich Sannis sechs ROM-Bankregister (5100, 5101,
  5114, 5115, 5127, 5130), PRG-ROM-Bit gesetzt. Kernel develop
  7d26f65 erweitert den kurzen M2-Schreibpfad auf genau diese Adressen.
  Quellenvergleich zeigt Reset-empfindliche Register; Pulsbreiten und
  CHR-Leseflanken sind physisch noch nicht vermessen.
- Bandai 16: nur Submapper 4/5, nur jeweils passendes CPU-Registerfenster.
  Sannis jeweils zweiter Decode-Writeschritt wird im HAL unterdrueckt,
  um keine unbekannten RAM-Overlays zu treffen. 157 nur 8008,
  keine EEPROM-Operationen. 159 und 153 mit Save-Varianten bleiben zu.
- Namco 19: Submapper 2/3/5, Sannis write_ram_byte ist ein CPU-
  Registerstrobespezialfall, kein SRAM-Write. Logischer Legacy-
  NES_PRG-Pfad bei E000/E800 entspricht der Reihenfolge von Sanni
  einschliesslich ROMSEL-low waehrend M2 high; physisches Timing
  nicht qualifiziert. Keine Batterie und kein direkter SRAM-Zugriff.
- J.Y.-ASIC 90/209/211 vorerst max. 512 KiB PRG und CHR, keine
  Bankzaehlerueberlaeufe oder Sondergeometrien. 148 konfliktfrei.
- Gemeinsamer CLI-v3-Dokumentpuffer jetzt begrenzt auf 64 KiB statt
  16 KiB, Heap statt Stack, fuer kuenftige dynamische Core-Schemata.
  CHR-Auswahl bis 512 KiB. CLI und Kernel zusammen mit NES aktualisieren.
- Referenzen: https://www.nesdev.org/wiki/MMC5 ,
  https://www.nesdev.org/wiki/INES_Mapper_016/Submapper_table ,
  https://www.nesdev.org/wiki/Namco_163 ,
  https://www.nesdev.org/wiki/INES_Mapper_090 .
- Mock-Tests hinzugefuegt. Build/CI und Hardwaretest noch offen.

## Homebrew und Submapper-Familien (2026-11-28)

- 8 weitere Mapper-IDs: 21 (VRC4a, Submapper 1), 25 (VRC4b/d,
  Submapper 1/2), 28 (Action 53), 30 (UNROM 512, Submapper 0/1/2),
  78 (Submapper 1/3), 85 (VRC7b, Submapper 1), 94 (UN1ROM),
  210 (Namco 175/340, Submapper 1/2). 47 von 195 Upstream-PRG-IDs.
- Gemeinsame Submapper-Maske fuer HAL und v3-Schema; Action 53 bis
  1024 KiB PRG. Nur freigegebene Geometrien und keine Batterie.
  Mapper 30: konservative Konfliktpruefung auch ohne Buskonflikte,
  ausschliesslich Banklatch-Writes ab C000, kein Flash-Kommandofenster.
  Batterie-Flag kann Flash kennzeichnen und bleibt gesperrt.
  Manuelle NES2-Overrides fuer 30 nehmen konventionell 32 KiB
  CHR-RAM an; verifizierte Katalogheader gehen vor.
- Original-Sanni-Sequenzen und Generator unveraendert. Action 53
  verwendet die vorhandenen CPU-Expansion-Writes 5000; keine
  generische Freigabe niedriger Adressen. Kernel-Short-M2-Pfad
  umfasst 5000/8000 auf qualifizierter Hardware; andere Adressen
  koennen noch Legacy-Timing verwenden. Keine elektrische Messung.
- VRC4c, VRC7a und VRC23-Sonderheuristik noch nicht freigegeben;
  MMC5 braucht besonders Review der Reset-/M2-Timing-Anforderungen.
  Mapper 29 benoetigt sichere EXP0-Flashsteuerung und abweichende
  Bankwerte; nicht pauschal aktivieren.
- Quellen: https://www.nesdev.org/wiki/INES_Mapper_028 ,
  https://www.nesdev.org/wiki/INES_Mapper_030 ,
  https://www.nesdev.org/wiki/NES_2.0_submappers ,
  https://www.nesdev.org/wiki/INES_Mapper_210 .
- Synthetische Payload- und Registertests erweitert. Build/CI und
  physische Tests noch offen.

## Weitere Familienfreigaben (2026-11-28)

- 16 zusaetzliche Mapper-IDs: 18/22/24/26/32/33/48/65/68/112/117
  (direkte ASIC-Register) und 70/89/152/180/241 (diskrete Latches).
  Insgesamt 39 von 195 Upstream-PRG-Mappern fuer begrenzte ROM-Profile.
- Direkte Register-Policies begrenzen Adressen und Daten; keine
  SRAM/Flash-/Expansion-Writes. Latch-Policies suchen vor jedem
  Schreibzugriff einen passenden ROM-Wert im aktuellen Mapping.
  Sannis Bankalgorithmen bleiben unveraendert. CHR=0 in Profil-/Schema-
  Generierung unterstuetzt; gemeinsame Tabelle liefert Web-Auswahl.
- Neue synthetische Registermodelle und Payload-/Batterie-Regressionen
  hinzugefuegt. Build/CI und Hardwaretest stehen aus. Keine Freigabe
  von Mapper 30 Flashvarianten, VRC-Submappern oder RAM-Overlays.

## Familienfreigaben (2026-11-28)

- Hardware-Rueckmeldung: Metal Storm Retro-Bit mit kurzem M2-Schreibzyklus
  (Kernel-Commit 50ccec4) erfolgreich im Web ausgelesen und CRC-verifiziert;
  Datei-CRC 33AF86D9. Weitere vorhandene Mapper laut Entwickler erfolgreich
  nachgetestet. Neue Familien in diesem Commit sind noch ungetestet.
- Sanni-Stand e5a0832: 195 explizite PRG-Mapper, 142 CHR-Mapper.
  Jetzt 23 Mapper-IDs fuer eingeschraenkte ROM-Profile freigegeben.
  Zusaetzliche Familienprofile 9/10, 64/76/88/95/118/119/154/158, 69
  verwenden gemeinsame Register-HALs und eine Geometrietabelle, die auch
  die v3-Auswahl erzeugt. Upstream und Generator bleiben unveraendert.
- Nur Submapper 0, konservative ROM-Groessen; Batterie-Sperren bleiben.
  TQROM-Override kodiert 8 KiB CHR-RAM in NES 2.0; nur CHR-ROM gelesen.
  Keine neuen SRAM-, Flash- oder Low-Address-Writes.
- Mock-Tests fuer Payload, Header, schreibfreie Probe, erlaubte Adressen
  und Batterie-Sperre hinzugefuegt. Build/CI und Hardwaretest noch offen.
- Naechste Gruppen: diskrete Latches mit Buskonflikten, weitere
  ASIC-Registerfamilien, Expansion/WRAM-Overlays, spezielle M2-Pulse
  und SRAM-sichere Write-Primitive. Nicht allein aufgrund einer
  gemeinsamen Upstream-Switch-Gruppe freigeben.

## Metal Storm: Original-Registersequenz (2026-11-27)

- Hardware: 64 identische 8-KiB-Baenke, Payload-CRC 4CC537AA;
  Kernel-M2-Lese- und Schreib-Timing-Experimente aendern CRC nicht,
  die Turbo-Leseroutine beschleunigt den Dump.
- Dokumentiertes Retro-Bit-PCB: 2 MiB Flash mit wiederholtem 512-KiB
  Payload, zwei 128-KiB CHR-RAMs, kein separates PRG-RAM:
  https://nerdlypleasures.blogspot.com/2020/01/product-review-retro-bits-metal-storm.html
- Nur bei eindeutiger frischer Auto-/Katalogerkennung dieses Titels
  (CRC-Referenz 1BE6552C, Mapper 268.0, 512/0) reicht die HAL
  Sannis A001=80 und beide Outer-Fenster 5000-5003/6000-6003 unveraendert
  durch. Keine neuen Bankalgorithmen oder Werte, keine Flash-Kommandos.
  Manuelle und andere SMD133-Profile behalten A001=00 und ihr Fenster.
  NESdev dokumentiert WRAM-unabhaengige Outer-Register; die Aenderung
  ist ein gezielter Vergleich mit Upstream, keine gesicherte Fehlerursache.
- Mock erwartet fuer den bekannten Titel die Originalsequenz;
  andere Profile bleiben unveraendert. CI und Hardwaretest offen.

## Metal Storm: regulaerer Auto-Probe/Read (2026-11-27)

- Supplement zum gepinnten Sanni-Katalog: Metal Storm (World) (Retro-Bit),
  512 KiB PRG, 0 CHR-ROM, 256 KiB CHR-RAM, Mapper 268 Submapper 0,
  horizontales Mirroring, keine Batterie, Payload-CRC32 1BE6552C.
  Referenz: NewRisingSun NES 2.0 XML DB, Modern/Gravity Trooper
  Metal Storm (Collector's Edition), Spiegel:
  https://github.com/Eggmansworld/Eggmans_NRSVault_Mini/blob/main/files/nes20db.xml
  SHA1 618854CA960CD8A3B35ED4D2B482C528F26423D9; kein Overdump.
- Gemessenes Probe-Paar 0E94BBA9/B2AA7578. Letzterer Wert ist nur
  zusaetzliche Bestaetigung (512 Nullbytes); niemals allein matchen.
  Normale Web-/CLI-Autoauswahl, Original-Sanni-Switch und CRC-Pruefung.
  Falscher CRC wird als mismatch ausgegeben; keine Verifikation vor Dump.
  Andere SMD133-Boards behalten ihre bestehenden Freigaberegeln.
- Mock mit synthetischen CRC-Patches (keine Original-ROM-Daten) prueft
  Auto-Probe, Auto-Dump, NES2-Header und CRC-Mismatch. Hardware/CI offen.
  Vorherige Angaben zu manueller Auswahl sind fuer diesen Titel ueberholt.

## CPU-Register-HAL / SMD133 (2026-11-27)

- `nesmapper` trennt PRG-Register, CPU-Expansion ($4020-$5FFF)
  und Register-Overlay im WRAM-Fenster ($6000-$7FFF). Alle verwenden
  den vorhandenen NES_MODE_PRG (10) CPU-Schreibzyklus, der im Kernel
  ROMSEL anhand A15 setzt; keine neue Kernel-ABI und keine generische
  Freigabe fuer niedrige Adressen, SRAM oder Flash.
- Mapper 268 verwendet den generierten Sanni-Switch, fuer den
  manuellen 512 KiB PRG / 0 KiB CHR-ROM / 256 KiB CHR-RAM-Profiltyp.
  Submapper 0: nur $6000-$6003, Submapper 1: nur $5000-$5003.
  Die HAL unterdrueckt die vom Upstream parallel angesprochene
  unpassende Adressgruppe. A001=80 wird auf A001=00 abgebildet,
  um WRAM deaktiviert zu halten; Outer-Register nur mit genau
  zugelassenen Werten, MMC3 nur 8000=06 und 8001=0..63.
  Kein Auto-Read fuer 268, keine Batterie, kein CHR-ROM, keine
  anderen Submapper/Groessen, keine Flash-Kommandos.
- NES 2.0 Header kodiert jetzt auch Mapper >255 bei Submapper 0;
  beim manuellen SMD133-Profil Byte 11 = 0C (256 KiB CHR-RAM).
  Erwartete Dateilaenge 524304 Bytes. Keine CRC oder Identitaet
  fuer Metal Storm erfunden. Der konkrete Submapper der echten
  Cartridge muss ueber PCB/5-6K-Bruecke oder Referenzheader
  feststehen. Stromlos neu einlegen vor jedem physischen Versuch.
- Mock testet beide Adressfenster, vollstaendiges PRG-Payload,
  NES2-Header, WRAM-disable vor Outer-Writes, keine Probe-Writes
  und Ablehnung nicht freigegebener Layouts. Noch nicht ausgefuehrt.
  Kernel/Hardware-Timing und CI bleiben ungetestet.
- Quellen: https://www.nesdev.org/wiki/COOLBOY (Registerdekodierung
  und WRAM-Unabhaengigkeit), https://github.com/sanni/cartreader/discussions/290
  (512 KiB Metal Storm). Historische Aussagen zur fehlenden HAL
  weiter unten beziehen sich auf den vorherigen Stand.

## Weitere generierte Mapper-Familien (2026-11-27)

- Entwicklerversion: 11 (Color Dreams), 13 (CPROM), 66 (GxROM),
  71 (Camerica) und 206 (DxROM), jeweils nur Submapper 0 und die
  konservativen ROM-Geometrien in `nesmapper::geometry`.
- Keine neuen ROM-Bankalgorithmen: alle Sequenzen stammen aus dem
  automatisch generierten Sanni-Switch. Die HAL verwendet die bestehende
  konfliktfreie PRG-Registeroperation fuer diskrete Latches und die
  MMC3-Registeroperation fuer DxROM. CPROM liest ausschliesslich PRG.
  Keine Freigabe von RAM-/Flash-Writes oder Adressen unter $8000.
- Headerpruefung unterstuetzt nun auch Mapper >15 und NES-2.0-Groessen.
  Durch den vollen Katalog ist Rad Racer / Highway Star jetzt bewusst
  layout-mehrdeutig (Mapper 312/418 haben gleiche Fingerprints).
  Explizite Wahl des MMC1-Layouts bleibt moeglich; kein Auto-Write.
- Neue Mock-Regressionsfaelle in test_nes_mapper_banks.py, echte
  Hardwarepruefung und CI-Ausfuehrung noch offen. Master unberuehrt.
- Mapper 268 (SMD133) erfordert weiterhin sichere separate
  Outer-Registeroperationen unterhalb $8000, Submapper-Pruefung und
  eine passende RAM-/Flash-Schutzstrategie. Kein pauschales Freischalten.

## Vollstaendiger gepinnter NES-Katalog (2026-11-27)

- 5562 Originaldatensaetze fuer 269 Mapper aus DB-Blob
  b07cfd2943b986f8ffc85e61722dbb2e440cec37, inkl. Eintraegen ohne
  Fingerprints und NES-2.0-Sondergroessen. 226 bisherige
  NROM-IDs, 695 MMC1- und 1696 banked-IDs bleiben erhalten;
  521 normale NROM- und 2424 weitere Datensaetze ergaenzt.
- `tools/gen-nes-full-catalog.py` reproduziert die vier generierten
  Katalogteile offline aus dem gepinnten JSON. PRG/CHR-Groessen kommen
  aus den originalen Headern, nicht aus gerundeten OSCR-Bankfeldern.
  NROM-CRC-Abgleich umfasst jetzt auch Datensaetze ohne Probe-Fingerprint.
- Die v2-ABI bleibt unveraendert. Mehr als acht unterschiedliche
  Fingerprint-Layouts liefern Kandidaten, aber keine automatische
  Layoutfreigabe. Hardwarefreigaben bleiben getrennt: kein zusaetzlicher
  Mapper-Schreibzugriff, kein SRAM-/Flash-Support. Mapper 268 ist im
  Katalog und im generierten Upstream-Switch enthalten, aber dessen
  Outer-Register und Sondervarianten sind noch nicht HAL-freigegeben.
- Noch kein Build-/Hardwaretest dieses Stands. CI prueft die generierten
  Dateien gegen den Originalblob; reale Regressionstests folgen.

## Metal Storm Retro-Bit (2026-11-27)

Echthardware-Probe: $8000 0E94BBA9, $E000 B2AA7578.
Letzterer ist die CRC32 von 512 Nullbytes und hat vier falsche
Kandidaten geliefert. Konstante 512-Byte-Fenster werden nun in v2/v3
nicht mehr zum Katalogabgleich verwendet; Diagnose-CRC bleibt sichtbar.
Mock-Regression hinzugefuegt, CI/Hardware-Nachtest offen.

Der Nutzer hat die Retro-Bit-Neuauflage bestaetigt. Der alte 384-KiB
MMC3-Dump (Payload 3BFF454A) ist kein gueltiger Referenzdump.
Mapper 268 (SMD133), 512 KiB PRG, 0 CHR-ROM, 256 KiB CHR-RAM
und NES 2.0 Header sind erforderlich. Sannis gepinnter Code hat eine
268-Sequenz mit Outer-Registern unter $8000; vor Portierung konkrete
Submapper-/Registerdekodierung und RAM-/Flash-Schutz pruefen.
Kein Mapper-268-Schreibzugriff aktiviert; keine neue Titel-CRC erfunden.
Quellen: https://github.com/sanni/cartreader/discussions/290
und https://www.nesdev.org/wiki/COOLBOY .

> **Stand: 2026-11-26 | Entwicklungsbranch: `develop`**
>
> **Aktueller Entwicklungsstand (ersetzt widersprechende historische Angaben unten):**
> Mapper 2 (UxROM), 3 (CNROM), 4 (MMC3) und 7 (AxROM) sind jetzt
> im regulaeren Entwicklungs-Core fuer explizite, batterielose manuelle
> Layouts aktiviert. Die v3-Capabilities und die v2/v3-Validierung
> stimmen ueberein. Keine neuen Datenbank-Auto-Freigaben: Fingerprints
> und Payload-CRC-Katalog fuer diese Mapper sind jetzt ebenfalls
> integriert (1696 gepinnte Sanni-DB-Eintraege, inklusive nicht
> freigegebener Layouts). Submapper 0/1/2 fuer 2/3/7 sind explizit
> geprueft und verwenden weiterhin konfliktfreie Adressen.
> DuckTales PAL: 2/2, 128/0, CRC D029F841;
> WWF WrestleMania PAL: 7/1, 128/0, CRC 6C4A9735.
> Erkennung beruht weiterhin auf zwei schreibfreien Fingerprints;
> erst der Payload-CRC bestaetigt den Titel. Hardwaretest ausstehend.
> AxROM sucht vor JEDEM Bankwechsel eine konfliktfreie Adresse im
> aktuellen Bankfenster; UxROM/CNROM behalten ihre Vorabpruefung.
> MMC3 aktiviert kein PRG-RAM; alle neuen Mapper bleiben auf Submapper 0
> und die vorhandenen konservativen Groessen begrenzt. Bekannte MMC1-
> Batterie-Fingerprints koennen nicht per anderem banked Mapper umgangen werden.
> Keine Aenderung am gepinnten Sanni-Submodul, Kernel, CLI, Web oder Paket.
> Mock-Tests fuer regulaeren Build, v3, Konflikte und Batterie-Sperren
> erweitert; frischer CI-Lauf und physische Abnahme stehen aus.
> Vor Tag/Release: reale batterielose Boards mit passenden Geometrien
> pruefen, CRC32 vergleichen, keine Batterie-/Flash-Cartridges testen.
> Weitere Mapper erst nach individuellem Review der Originalsequenzen.
>
> Kompakter Einstieg fuer neue Chats und Entwickler. Zuerst
> [`AGENTS.md`](../AGENTS.md) und **diese Datei** lesen, danach bei
> Bedarf [`nes-mapper-stage2.md`](nes-mapper-stage2.md) und
> [`nes-fast-probe-mapper-selection.md`](nes-fast-probe-mapper-selection.md).
> Der aktuelle Quellcode hat bei Widerspruechen Vorrang vor historischen
> Abschnitten. **Implementiert != physisch verifiziert != freigegeben.**

## Physisch abgenommen: Mario & Yoshi PAL MMC1 mit CHR-ROM (2026-11-20)

**Mit der echten Retrode3 und der regulaeren NES-v3-Ausleseroutine
erfolgreich bestaetigt:** PRG-ROM 128 KiB, CHR-ROM 32 KiB,
iNES-Dateigroesse 163856 Bytes. Die CRC32 stimmt in allen
drei Teilpruefungen exakt mit der dokumentierten Referenz ueberein:

- **PRG-ROM:** `1406783D` (MATCH)
- **CHR-ROM:** `FC0BBA23` (MATCH)
- **PRG+CHR:** `836685C4` (MATCH)

Damit ist neben Rad Racer (128KiB PRG/CHR-RAM) nun auch
ein echtes MMC1-Spiel mit CHR-ROM hardwarevalidiert.
Mario & Yoshi war zuvor zweimal `empty/unreadable`, aber
fuenf aufeinanderfolgende Probes ohne Cartridge-Bewegung
lieferten reproduzierbar `$8000:29D1D575` und
`$E000:9A78A49D`. Nach komplett CRC-validiertem Dump
sind diese **echten Hardware-Fingerprints** jetzt in der
regionale Zusatzdatenbank hinterlegt. Kein Sanni-DB-Umbau,
keine Aenderung am gemeinsamen CLI oder Web-v3-Vertrag.

**Code und Regressionstests auf `develop` implementiert, CI
NES und Core-Registry gruen am Commit `2435f2af`.**
Das erneute **automatische** Probe auf echter Hardware mit dem
aktualisierten NES-Core steht noch aus. Erwartet:
`Mario & Yoshi (Europe)`, Layout `m1-128-32`,
`selection_required:false`; anschliessendes v3-`auto`
sollte `verified:true` ausgeben.

Siehe [regional diagnosis & physical CRC proof](nes-probe-regional-diagnostics.md).

## Hardware-Rueckmeldung NES v3: Regionaltitel und Probe-Diagnose (2026-11-20)

Der Nutzer hat auf der echten Retrode3 Folgendes beobachtet:
**Rad Racer PAL** wird als *Highway Star (Japan) (Famicom 3D
System)* gemeldet und anschliessend unpassend ausgelesen;
**Mario & Yoshi PAL** und **Faxanadu PAL** werden nicht erkannt;
**Dr. Mario PAL** wird korrekt erkannt.

**Auf `retrode3-oscr/develop` bereits korrigiert,
noch NICHT erneut physisch getestet:**

- `Rad Racer (Europe)` 128 KiB PRG / 0 KiB CHR, exakte
  Payload-CRC `654F4E90`, als weitere **moegliche**
  128/0-MMC1-Kandidatvariante zum Highway-Star-Fingerprint.
  `Rad Racer (USA)` 128/0, CRC `8B9D3E9C`, nur
  Post-Dump-Verifikation (kein erfundener Fingerprint).
- `Mario & Yoshi (Europe)` 128 KiB PRG / 32 KiB CHR,
  CRC `836685C4`, nur Post-Dump-Verifikation nach manueller
  Layoutwahl; Sannis gepinntes DB hat diese PAL-Version nicht.
- **Faxanadu Europe** ist bereits in Sannis DB
  (256 KiB PRG / 0 KiB CHR, CRC `76C161E3`).
  Fehlende automatische Erkennung **noch nicht geklaert**.
- Der **v3-Probe** liefert die OHNE zusaetzliche Lesezugriffe
  ermittelten `probe_fingerprints.cpu_8000_crc32` und
  `cpu_e000_crc32`. Der v2-Callback behaelt unveraendert
  seine alte C-ABI. Auto-Erkennung bleibt schreibfrei;
  eindeutige PRG+CHR-CRC nach vollem Dump entscheidet erst die
  **verifizierte** ROM-Identitaet.
- NES- und Core-Registry-GitHub-Actions **gruen** auf
  `4ec3cd327e02d28cb2b854f8b0f52b6aecf34524`.
  Regressionstests decken synthetische CRC-Treffer fuer alle
  drei Spiele plus falsch gewaehlten JP-Kandidaten ab.
- **Keine** NES-v3-CLI oder Weboberflaechen-Aenderung fuer
  diesen Fix notwendig; nur den regulären NES-Plugin-Core
  aus `develop` aktualisieren, nicht den alten Labor-Build.

Ausfuehrliche Analyse, Quellen, Referenz-CRCs und der interaktive
Hardware-Probe-Aufruf stehen in
[nes-probe-regional-diagnostics.md](nes-probe-regional-diagnostics.md).
`master` bleibt unberuehrt.

## Jetzt tatsaechlich im normalen Core / Web v2 (2026-11-20)

**Neue Entwicklungsimplementierung, noch NICHT auf echter Retrode3 physisch
abgenommen:** Mapper 1 MMC1 wird durch das regulaere
`make -f Makefile.migration native-nes-module` gebaut und ist in
`build/migration/nes.so` fuer die unterstuetzten, nicht
batteriegepufferten Layouts lesbar. Kein `native-nes-mmc1-lab`,
kein Umstecken einer Labor-`.so` und kein Runtime-Acknowledgement
mehr notwendig. Die CLI meldet Mapper 1 in `get_capabilities`
als `read_supported:true`. Die 695 gepinnten Sanni-Datenbankeintraege
werden beim schreibfreien 1024-Byte-Fast-Probe ausgewertet, die
`read_layouts` und `candidates` an den Web-v2-Jobmanager
gegeben. Das Web zeigt bei verschiedenen Layouts die Auswahl
(Mapper/PRG/CHR) und bietet bei unbekannten Modulen einen manuellen
Override in den regulaeren **Read ROM**-Optionen an.
Nach dem Auslesen erfolgt der komplette Payload-CRC-Abgleich.
32/32 und 128/32 KiB PRG/CHR sind mit C++-Mock und Web-/Backend-
Tests abgedeckt. Das installierte `/usr/bin/retrode3-cli` und
die installierte `nes.so` sowie Web v2 muessen auf dem Testgeraet
tatsaechlich aktualisiert werden; ein `git pull` allein reicht nicht.

**Bewusste Grenze:** Ein MMC1-Layout mit Batterie wird wegen
noch nicht SRAM-sicher verifizierter Kernel-M2/ROMSEL-Schreibpulse
als nicht lesbar gemeldet. Andere Mapper 2/3/4/7 bleiben
experimentell und in regulaeren Binaries gesperrt.
Beim Einlegen erfolgen keinerlei Mapper-Registerwrites.

**CI:** NES <https://github.com/DragonBox-Shop/retrode3-oscr/actions/workflows/native-nes-migration.yml>
und Web v2 <https://github.com/DragonBox-Shop/retrode3/actions/workflows/web-v2-checks.yml>.
Die folgenden Abschnitte ueber den getrennten MMC1-Labor-Core sind
**historische Zwischenstaende** und werden durch diesen Abschnitt
ersetzt. Das Rad-Racer-128/0-Hardwareergebnis bleibt gueltig.

## Arbeitsregeln

- Entwicklung nur auf **`develop`**, `master` bleibt bis zu Review und
  Hardwarefreigabe stabil. Gepruefte Aenderungen spaeter per Squash-PR.
- **Ein** gemeinsames `/usr/bin/retrode3-cli`, dynamische
  `snes.so`, `md.so`, `nes.so`. Kein neuer eigenstaendiger NES-Reader,
  keine separaten Protokolle pro Core.
- NDJSON, Core-Registry, Dateiausgabe, CRC, Fortschritt, Abbruch und Bus-Lock
  gehoeren dem gemeinsamen Host, nicht dem NES-Modul.
- Das gepinnte originale Sanni-`third_party/oscr-firmware`-Submodule
  nicht veraendern. Geaenderte Algorithmen und Bus-Operationen pruefen.
- Originales Zielgeraet: Retrode3 2.9.5, GCC 4.9/C++11 und Python 3.4.
  OS-Dienste verwenden **SysV init**, nicht systemd.
- Keine experimentellen Mapper-Schreibzugriffe, SRAM/Flash-Aktionen oder
  automatischen Bankwechsel beim Einlegen einer Cartridge.

## Aktueller Mapper-Status

| Mapper | Auf `develop` | Mock-Tests | Physisch validiert | Normaler Build |
| --- | --- | --- | --- | --- |
| **0 NROM** | Linear: PRG 16/32 KiB, CHR 0/8 KiB | Vorhanden | **Stage 1 ja; v2 noch nicht** | Read-only freigegeben |
| **1 MMC1** | 695 Sanni-DB-Datensaetze; 32-512KiB PRG, 0-128KiB CHR; CLI- und Web-v2-Mapperauswahl | Native C++11- und Web-Mocks gruen | Rad Racer PAL 128/0 zuvor verifiziert; neue 32/32 & 128/32 offen | **Normaler `nes.so`-Build**, ohne Lab-Opt-in; Batterie-Layouts gesperrt |
| **2 UxROM** | 16-KiB-PRG-Bankswitch, letzte Bank fix | Vorhanden | Nein | Registerwrites gesperrt |
| **3 CNROM** | CHR-Bankswitch je 8 KiB | Vorhanden | Nein | Registerwrites gesperrt |
| **4 MMC3** | 8-KiB-PRG (R6), 1-KiB-CHR (R2) | Vorhanden | Nein | Registerwrites gesperrt |
| **7 AxROM** | 32-KiB-PRG-Bankswitch | Vorhanden | Nein | Registerwrites gesperrt |
| Andere | Nicht als lesbar implementiert/freigegeben | Nicht allgemein | Nein | Gesperrt |

- Mapper 2/3/4/7 nutzen auf `develop` konservative
  Sanni-abgeleitete Routinen in `src/retrode3/oscr_nes_mapper.cpp`.
  Registerzugriffe sind ausschliesslich in `RETRODE3_TESTING`
  oder dem **separaten** Flag
  `RETRODE3_NES_MAPPER_WRITE_EXPERIMENTAL` aktiv;
  dieses Flag ist im normalen Build **nicht gesetzt**.
  `get_capabilities` muss dort `read_supported:false` melden.
- MMC1 besitzt nun einen **vollstaendigen** eingebundenen gepinnten
  Sanni-OSCR-Datenbankkatalog mit **695 Mapper-1-Eintraegen**,
  darunter Fingerprints aus zwei 512-Byte-PRG-Probes und originale
  Titel, Header, Submapper und Payload-CRCs. Sanni `iprg` ist
  16KiB- und `ichr` **4KiB**-Einheit. Eintraege ohne Fingerprint
  koennen nach dem vollen Dump anhand der CRC verifiziert werden.
- Auf `develop`: MMC1-PRG 32/64/128/256/512 KiB,
  CHR 0/8/16/32/64/128 KiB; Untermapper 0 und 5 (nur 32KiB PRG)
  im separat gesperrten `native-nes-mmc1-lab`-Build.
  CHR-ROM wird in 8KiB-Banks per explizitem Control-Register
  geschaltet; CHR-RAM (CHR=0) wird nicht als ROM ausgelesen.
- `fast_probe` bleibt **immer read-only** und liest genau 1024 Bytes.
  Eindeutige, als lesbar gemeldete Layouts koennen vom gemeinsamen
  CLI per `layout_id` gewaehlt werden; Ambiguitaeten erhalten
  Kandidaten-/Layout-Dropdown-Auswahl und manuelles Override.
  Die Weboberflaeche muss diese v2-Felder noch implementieren.
- **Physisch bisher nur Rad Racer PAL 128/0 bestanden**.
  Fuer die beiden anderen vorhandenen MMC1-Cartridges wurden
  128KiB PRG + 32KiB CHR beziehungsweise 32KiB PRG + 32KiB CHR
  mitgeteilt. Die alten CRCs `F378619E`/`9FB32DEA` wurden
  mit falscher 128/0-Geometrie erzeugt und sind nicht beweiskraeftig.
  Die korrekten neuen Dumps stehen aus.
- Laborstart: `tools/nes-mmc1-lab.sh` (read-only DB-Probe und
  optionales manuelles Layout, `.so`-Swap mit automatischer
  Ruecksicherung). Nur nach Bestätigung **keine Batterie**,
  kein wertvoller fluechtiger RAM-Inhalt. Opt-in:
  `RETRODE3_MMC1_TEST_ACK=NO_BATTERY_TEST_ONLY`.
  Alte `nes-mmc1-sgrom-lab.sh` bleibt fuer Rad-Racer-Regression.
  Ausfuehrliche Testanleitung:
  [MMC1 allgemeiner Laborpfad](nes-mmc1-general-lab.md).
- Die REG-/M2-/ROMSEL-Signalsequenz fuer PRG-WRAM ist weiterhin
  nicht save-sicher verifiziert. Batteriegepufferte MMC1-Boards
  bleiben trotz Benutzerwunsch gesperrt, solange SRAM-Backup,
  Restore und Kernel-Timing fehlen. Normale `nes.so` bleibt
  MMC1-gesperrt und `get_capabilities` meldet weiterhin false;
  `master`, OS-Pakete und Kernel bleiben unberuehrt.
- UxROM/CNROM pruefen zunaechst buskonfliktfreie Adressen;
  fehlt eine sichere Adresse, wird vor jedem Registerwrite abgebrochen.
  Beim MMC3-ROM-Dump wird kein PRG-RAM-Write-Enable benutzt.
- Die dokumentierten PRG-/CHR-Groessen und Mapper-Untervarianten
  sind **Software-Grenzen**, nicht der Beweis elektrischer Sicherheit.
  Details: [NES Stage 2](nes-mapper-stage2.md).

## Bereits implementierte NES-v2-Funktionen

- Additive C-ABI `include/retrode3/core_operations_v2.h`, kompatibel mit
  den bisherigen SNES-/MegaDrive-v1-Cores.
- **Fast-Probe liest 1024 Bytes** (erste/letzte 512 Bytes PRG) statt
  eines kompletten ROMs. Ergebnis:
  `identification_status`, `candidates`, `read_layouts`,
  `selection_required`, Layout- und Mapper-Informationen.
- Ein interaktives `read_rom` akzeptiert `candidate_id`,
  `layout_id` oder ein vollstaendiges, strikt validiertes
  manuelles Layout. Ein nicht erkanntes/modifiziertes ROM darf als
  `verified:false` gespeichert werden.
- Einmaliger Payload-Dump mit CRC, nachtraeglicher iNES-Header-Auswahl
  und atomarer Dateipublikation.
- **Die automatische Fingerprint-Datenbank kennt derzeit nur
  Mapper 0/NROM**. Mehr Mapper in den Sanni-Datenbanken bedeuten
  weder Erkennung noch elektrische Freigabe.
- **Web-v2-Dropdown/Override sind noch nicht integriert**.
  Diese UI-Aufgabe gehoert ins OS-Repository `DragonBox-Shop/retrode3`;
  Web v2 muss Core-Kandidaten nutzen und unlesbare Layouts deaktivieren.

## Reproduzierbare Entwicklerpruefungen

```sh
git checkout develop
git submodule update --init third_party/oscr-firmware
make -f Makefile.migration test-nes-mmc1-plan
make -f Makefile.migration test-native-nes-module
make -f Makefile.migration test-all-shared-cores
make -f Makefile.migration test-release-stage
```

- Die NES-Mock-Suite ist in `tests/test_nes_mapper_banks.py`,
  der Mock-Bus in `tests/mock_nes_kernel.cpp`.
  Abgedeckt sind u. a. Bankreihenfolge, kompletter Output/CRC,
  Probe ohne Writes, fehlende buskonfliktfreie Adressen,
  MMC1-Sperre, falsche Geometrie und Fehlerbereinigung.
- `tools/verify-nes-mapper-sequences.py` verifiziert die gepinnten
  Sanni-Sequenzen. Die Tests **existieren**; dieser Handoff behauptet
  **keinen frisch durchgefuehrten Testlauf**.
- `test-release-stage` erzeugt nur Build-/Staging-Dateien,
  **keine Installation, Aktivierung oder Paketfreigabe**.

## Echthardware-Referenz und noch offene Gates

### Neuer physischer Mapper-1-Referenzdump (2026-11-20)

Vom Projektinhaber am echten Retrode3-Geraet gelieferter vollstaendiger
CLI-Laborlauf mit Rad Racer (PAL), manuelles MMC1-SGROM-Layout
`mapper:1,submapper:0,prg_kib:128,chr_kib:0,battery:0`.
Das Laborskript verlangte die SGROM-/No-PRG-WRAM-Bestaetigung;
eine unabhaengige PCB-Foto-/Schaltungspruefung liegt nicht im Log vor.

| Messwert | Originales CLI-Ergebnis |
| --- | --- |
| Event | `result`, `ok:true`, `system:nes` |
| Datenlaenge | **131088 Bytes** inkl. 16-Byte-iNES-Header |
| PRG-Payload-CRC32 | **`654F4E90`** (bekannte PAL-Rad-Racer-Referenz: **`654F4E90`**) |
| Vollstaendige Datei-CRC32 | `B78FDA39` |
| Layout | `m1-128-0` |
| Titel/DB | `Unverified NES ROM (manual layout)`, `verified:false`, `matched_candidate_id:""` |
| Ausgabedatei | `/tmp/retrode3-rad-racer-mmc1-20261120-040057.nes` |
| Ruecksicherung | `Original NES core restored.` gemeldet |

**Ergebnis:** MMC1-PRG-Bankswitching hat auf diesem SGROM-Testmodul
einen korrekten vollstaendigen ROM-Payload geliefert. `verified:false`
ist die noch fehlende Mapper-1-Katalogidentifikation, kein
CRC-Fehler. Dieser Hardwarebeleg erlaubt **keine** allgemeine
MMC1-/PRG-WRAM-Freigabe: Kernel-`NES_REG`-/M2-/ROMSEL-Timing ist fuer
RAM-Boards weiter nicht geklaert, elektrische Oszilloskopmessung fehlt.
Es ist ein erfolgreicher einzelner physischer Labor-Dump, keine
Serien-/Wiederholbarkeitspruefung. Vollstaendige CI-Logausgabe wurde
nicht mitgeliefert.

**Frueher erfolgreich auf echter Retrode3, vor NES-v2:**

| Core | Modul | Referenz |
| --- | --- | --- |
| NES Mapper 0 | Excitebike (Europe) | 24.592 Bytes inkl. iNES; Datei-CRC32 `F749E780`, Payload `8A0C7337` |
| SNES HiROM | Terranigma D | 4 MiB; CRC32 `6FB8A4DF` |
| MegaDrive linear | Snake Rattle n Roll | 524.288 Bytes; CRC32 `543BED30` |

**Noch offen und in dieser Reihenfolge:**

1. Aktuellen `develop`-Stand bauen und **Mapper-0-Fast-Probe/v2-Dump**
   auf echter Hardware gegen Excitebike-CRC und Header pruefen;
   SNES-/MD-Regression sicherstellen.
2. Kernel-/Hardware-Revision, Slotspannung und Registerwrite-Timing
   fuer Mapper 2/3/4/7 **vor** jedem experimentellen Schreibzugriff
   konkret pruefen. MMC1-Timing separat klaeren.
3. Erst nach technischer Freigabe gezielte, kontrollierte
   Read-only-Dumps mit unkritischen echten Mapper-Cartridges
   (separater Experimental-Build), Groesse/CRC, Stabilitaet,
   Entfernen/Abbruch und unversehrtes Save-RAM dokumentieren.
4. Nach verifizierten Mappern den DB-Fingerprint-Katalog
   kontrolliert erweitern, Mehrdeutigkeiten zwischen Layouts
   simulieren und Mapper-/Layout-Auswahl in Web v2 integrieren.
5. Faehigkeiten erst nach dokumentierten Hardware-Tests freischalten;
   danach Verpackung/Installations- und Reboot-Tests im OS-Repo
   und erst zuletzt Promotion nach `master`.

### Verfuegbare NES-Test-Cartridges des Projektinhabers

Justice Duel, Tennis, MetalStorm, Rad Racer, WWF Wrestlemania,
Ferrari Grand Prix Challenge, Duck Tales, Mario & Yoshi, Dr. Mario,
Alwa's Awakening, Battletoads & Double Dragon, Dushlan, Expedition,
Little Medusa, Sam's Journey, StarTropics, Super Mario Bros.,
Super Mario Bros. 2, Super Mario Bros. 3, Tiny Toon Adventures.

**Wichtig:** Hier sind absichtlich keine Mappernummern behauptet.
Region/Revision/PCB koennen Unterschiede bewirken. Vor Tests die
konkrete Cartridge identifizieren und ein nachweislich passendes
Leselayout bestimmen. Kein riskanter Versuch nur anhand des Spieletitels.

## Naechste Entwicklungsstufe: NES-SRAM-Schutztests

**Ziel:** Vor allgemeinen MMC1-Dumps an Save-Cartridges eine reproduzierbare
Vorher/Nachher-Pruefung und einen separat erprobten Restore-Pfad.

### Gepruefter Kernel-Iststand (2026-11-20)

- `retrode3-kernel/drivers/misc/retrode3/retrode3_cart.c` behandelt
  `NES_RAM` und `NES_WRAM` im **read**-Switch derzeit als
  `mode not supported`. Der Modus ist im `retrode3-lib.h` zwar
  definiert, aber nicht als Lesezugriff implementiert.
- `NES_PRG` ist ein vorhandener lesender CPU-Bus-Modus. Ein Zugriff
  auf `$6000-$7FFF` koennte auf manchen MMC1-Boards PRG-RAM
  ausgeben. Ob die Chip-Select-/M2-/ROMSEL-Signale am echten
  Retrode3 in diesem Bereich passen, ist **noch nicht verifiziert**.
  Diesen Pfad zunaechst nur mit nachweislich *read-only* Testcode
  und nicht-sensibler Cartridge pruefen; keinen Erfolg behaupten.
- Manche MMC1-Varianten sperren PRG-RAM per Register. **Keine**
  generischen Mapperwrites fuer den ersten Backup-Versuch aktivieren.

### Freigabereihenfolge

1. **Read-only SRAM-Prototyp:** Bestehende Kernel-`NES_PRG`-Leseoperation
   bei `$6000-$7FFF` mit Testcartridge/Bus-Lock pruefen;
   keine Register- oder RAM-Schreibzugriffe. Bei fehlendem
   oder instabilem RAM-Signal stattdessen einen klar getrennten
   Kernel-Patch fuer *nur* den `NES_WRAM`-Leseweg untersuchen.
2. **Sichern:** Gemeinsames `retrode3-cli` um einen typisierten
   `read_save`-Pfad erweitern (kein permanenter zweiter Reader).
   Datei atomar/no-overwrite, 8192 Bytes nur wo korrekt,
   mit CRC32, Stromausfall-/Abbruch-/Fehlerbehandlung und Bus-Lock.
   Zwei identische Dumps reichen **nicht** als Beweis fuer echtes
   RAM: auch Open-Bus-/ROM-Mirroring, Save-Format und Power-Cycle
   muessen kontrolliert werden.
3. **Vergleichen:** Gesichertes Original vor dem ROM-Dump, danach
   und nach Aus-/Einschalten erneut lesen. Byte-fuer-Byte-Diff,
   CRC und Game-/Emulator-Plausibilitaet pruefen.
4. **Wiederherstellen:** Erst getrennten Restore-Modus entwickeln,
   **nur** auf entbehrlicher Testcartridge mit eigenen Testdaten
   erproben, danach Readback + Power-Cycle verifizieren.
   Eine Backup-Datei ohne getesteten Restore rettet einen
   bereits beschaedigten Save nicht automatisch.
5. **Mapper-Freigabe:** Erst nach wirksamer Save-Sicherung/Restore,
   korrekter Register-Timing-Pruefung und wiederholten erfolgreichen
   Hardwaretests die MMC1-Unterstuetzung fuer PRG-WRAM-Boards
   ausweiten. Rad Racer SGROM bleibt der bekannte PRG-CRC-Test.

**Testhardware laut Projektinhaber (2026-11-20):** Mehrere
MMC1-Cartridges **ohne Speicherbatterie** sind vorhanden, deren
konkrete Mapper-/PCB-/RAM-Ausstattung aber noch einzeln zu
identifizieren ist. Ausserdem stehen japanische **Famicom**
Final-Fantasy-I- und Final-Fantasy-II-Cartridges mit Batterie zur
Verfuegung. Fuer diese wird ein **Famicom-60-Pin-auf-NES-72-Pin-Adapter**
benoetigt; Pinbelegung, Ausrichtung, CPU-Bus/M2/ROMSEL und 5-V-Versorgung
vor dem Einsatz pruefen. Nicht auf batteriegepufferte Module gehen,
bis der Lese-/Backup- und **separat hardwareverifizierte Restore-Pfad**
funktioniert. StarTropics (MMC6) bleibt eine getrennte Mapper-4-Aufgabe.

**Dokumentierte Referenzplatinen, nur nach Abgleich mit den tatsaechlichen
Cartridges verwenden:**
- Final Fantasy I (JP, SQF-FF): HVC-SNROM, MMC1, PRG **256 KiB**,
  CHR-RAM **8 KiB**, batteriegepuffertes PRG-WRAM **8 KiB**.
  Varianten mit MMC1A und MMC1B2 dokumentiert.
- Final Fantasy II (JP, SQF-FY): HVC-SNROM, MMC1/oft MMC1A,
  PRG **256 KiB**, CHR-RAM **8 KiB**, batteriegepuffertes
  PRG-WRAM **8 KiB**.
- Falls statt zwei separaten Spielen die japanische Kombi
  **Final Fantasy I & II** (SQF-FO, 1994) gemeint ist:
  **HVC-SXROM**, MMC1, PRG **512 KiB**, batteriegepuffertes
  PRG-WRAM **32 KiB**. Hier sind zusaetzliche RAM-Banks zu
  pruefen; niemals einfach als einzelnes 8-KiB-SNROM behandeln.

Quellen: nesCartDB Profile 3605, 3435 und 3950; NESdev MMC1
ASIC-Revisionsdokumentation und Cartridge-Connector-Pinbelegung.

**Empfohlene Reihenfolge:** Zuerst SRAM-Read-Probe mit ungefaehrdetem
Modul, dann byteidentische Doppel-Backups mit bereits gepruefter
Busverriegelung, dann entbehrliche Save-Daten und Restore testen,
zuletzt FF1/FF2 (nur mit geprueftem Adapter).
`master` und alle regulaeren NES-Capabilities bleiben unberuehrt.

## Handoff bei neuem Chat

1. `retrode3-oscr/develop/AGENTS.md` und **diese Datei** lesen;
   aktuellen Code der betroffenen Funktionen pruefen.
2. **Nur eine abgegrenzte Aufgabe** bearbeiten und relevante
   Mock-/Build-Tests ausfuehren. `develop` ist die gemeinsame Linie.
3. Nach jeder abgeschlossenen Aenderung Commit/Dateien, Tests
   (**Mock vs. echte Hardware**), bekannte Risiken und naechsten
   sicheren Schritt **in dieser Datei aktualisieren**.
4. Chat-Antwort knapp halten: Commit-Link, konkret geaenderte
   Funktionen, Testergebnis, Hardware-Gate. Keine vollstaendigen
   Quelltexte in den Chat kopieren.
5. **Keine** Behauptung eines erfolgreichen physischen Tests, ohne
   dokumentierte reale Retrode3-Ausgabe und CRC.

### Letzte Aenderung (2026-11-20)

- **MMC1 fuer PRG+CHR-ROMs implementiert**: 32/32 und 128/32,
  plus die konservative PRG-/CHR-Geometriematrix aus Sanni NES.cpp.
  CHR-Modus wird vor Bankwechsel explizit auf 8KiB gesetzt.
- Alle **695 MMC1-Datensaetze** aus gepinntem Sanni-DB-Blob
  `b07cfd2943b986f8ffc85e61722dbb2e440cec37` als generierter
  C++-Katalog. Reproduzierbares Skript:
  `tools/gen-nes-mmc1-catalog.py`. Keine ROM-Bytes importiert.
- Fast-Probe weiter nur 1024 Bytes, kein Mapper-Write; manuelle und
  DB-basierte Layoutwahl; Full-Payload-CRC fuer eindeutige Verifikation.
  Der CLI-Host wurde fuer `m1s5-32-32`-NES2-Untermapper-Layoutnamen
  angepasst.
- Mock-Kernel emuliert MMC1-PRG-/CHR-Banks und volle ROMs;
  Dr. Mario Europe/Mapper1/Submapper5-Datenbank-Fingerprint wird
  mit synthetischem, copyrightfreiem 512-Byte-Testblock geprüft.
  GitHub NES Workflow auf `develop` **erfolgreich am Commit
  `54caadc9`** ([CI-Lauf 44675866914](https://github.com/DragonBox-Shop/retrode3-oscr/actions/runs/44675866914)):
  Mock-PRG/CHR-Bankfolge, Dr.-Mario-Europe-Datenbank-Fingerprint,
  `verified:true` durch synthetische komplette Payload-CRC
  `9735D267`, submapper-5-NES2-Header fuer unbekannte ROMs,
  regulaerer NES-Core-Build und separater Labor-Build,
  Shell-Syntaxpruefung. Physische MIPS-Testlauf-Protokolle folgen
  erst nach Nutzertests.
- Neues `tools/nes-mmc1-lab.sh`: gesperrtes Testmodul einlegen,
  no-battery-Bestaetigung, automatische DB-Erkennung oder manuelle
  PRG/CHR-Werte, temporäre `nes.so`, automatische Restore-Falle.
- Synthetische Header fuer unbekannte, manuell gewaehlte NES-2.0
  MMC1-Submapper werden korrekt codiert (insbesondere Submapper 5,
  32KiB PRG/32KiB CHR); eigener Mock-Test vorhanden.
- **Echtgeraet bisher**: Rad Racer PAL 128/0, Payload `654F4E90`,
  Gesamt `B78FDA39`, temporaere `.so` wiederhergestellt.
  **Echtgeraet ausstehend**: PRG 128+CHR 32, PRG 32+CHR 32.
  Batterie-Saves, PRG-WRAM-Timing, Kernel-SRAM-Backup/Restore offen.
- `master`, reguliere Cores und Debian-Pakete nicht modifiziert.

### Aktueller naechster Schritt

`develop` auf der Retrode3 aktualisieren,
`test-native-nes-module`, `native-core-registry` und
`native-nes-mmc1-lab` bauen, dann mit **den beiden vorhandenen
MMC1-Modulen OHNE Batterie** per `tools/nes-mmc1-lab.sh`
erst `probe` automatisch, danach bei unbekanntem/mehrdeutigem
Layout `128 32` beziehungsweise `32 32` manuell testen.
Vollstaendige NDJSON-Ausgabe/Dateigroesse/Payload-CRC dokumentieren,
danach sichere SRAM-Routinen und andere Mapper.
**Keine allgemeine MMC1-Freigabe.**
