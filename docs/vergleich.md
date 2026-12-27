# Featurevergleich uSimmics 6.0 und Qucs-S

Stand: 27.12.2026, Qucs-S `current` (Commit `d81bc7a`).

**Methode:** Die [veröffentlichte Featureliste](https://qucsstudio.de/features/) und die
mitgelieferte Dokumentation von uSimmics wurden mit dem Quellcode von Qucs-S
verglichen. Später kam das laufende Programm hinzu (siehe
[Abgleich](abgleich_usimmics.md)). Die Liste kann trotzdem Lücken haben.

## In Qucs-S nicht gefunden

| Feature | Stand |
|---|---|
| Augendiagramm | Patch 1 |
| Twisted Pair im Leitungsrechner | Patch 2 |
| Schlitzleitung, gekoppelte Koplanar- und Streifenleitung | Patch 3 |
| Beliebige Leitungsquerschnitte | Patch 7 |
| Rechner für Spulen, Kondensatoren und Hohlraumresonatoren | Patch 4 |
| Diplexer- und Triplexer-Synthese | Patch 6 |
| Legendre-Filter, inverse Tschebyscheff-Filter, gekoppelte LC-Resonatoren | Patch 6 |
| Messgerätesteuerung (RS-232) | Patch 8, zusätzlich über Netzwerk |
| Messgerätesteuerung über GPIB, VISA und I2C | offen, braucht Treiber der Hersteller; GPIB geht über Adapter mit Netzwerk oder serieller Schnittstelle |
| Periodisch eingeschwungener Zustand | offen, Arbeit am Simulator |
| Großsignal-AC und Rauschen bei Harmonic Balance | offen, Arbeit am Simulator |
| Systemsimulation (optische Übertragung, Bitfehlerrate) | offen, großes Projekt |
| EM-Feldsimulation, PCB-Layout, Import von GDSII und HyperLynx | offen, großes Projekt |

## In beiden vorhanden

Unter anderem Monte Carlo, Tuner, Optimierung, Verilog-A, digitale Simulation,
Octave-Anbindung, Filter- und Dämpfungsgliedsynthese.

## Zur Lizenz von uSimmics

Die [Lizenzseite](https://qucsstudio.de/legal/) erlaubt die freie Nutzung, stellt den
Quellcode aber nicht unter die GPL. Dekompilierter Code ließe sich daher nicht in das
GPL-Projekt Qucs-S übernehmen. Funktionen dürfen dagegen unabhängig neu
implementiert werden; das ist hier geschehen.
