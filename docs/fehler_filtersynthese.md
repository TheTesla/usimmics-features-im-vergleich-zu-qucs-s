# Gefundene Fehler in der Filtersynthese von Qucs-S

Beim Testen der neuen Filter fielen in `qucs-filter` (Stand `d81bc7a`) Fehler in den
vorhandenen Filtern auf. Patch 5 behebt sie, unabhängig von den neuen Filtern:

| Filter | Fehler | Folge |
|---|---|---|
| Cauer-Hochpass | Normierung von L und C vertauscht | unbrauchbar, z. B. 60 dB Dämpfung an der Eckfrequenz |
| Cauer-Bandpass und -Bandsperre | arithmetische statt geometrischer Mittenfrequenz | Band verschoben, bei 1...2 GHz um etwa 80 MHz |
| gleichungsbasierter Bandpass, Bandsperre | Kehrwert der Bandbreite, arithmetische Mittenfrequenz | unbrauchbar |
| alle gleichungsbasierten Filter | Kopfzeile `<qucs Schematic` statt `<Qucs Schematic` | Einfügen in den Schaltplan nicht möglich |
| Tschebyscheff-Hochpass | Umrechnung auf die 3-dB-Frequenz in falscher Richtung | Eckfrequenz verschoben |
| Tschebyscheff-Bandsperre (LC) | dieselbe Umrechnung verändert Mittenfrequenz und Bandbreite | falscher Sperrbereich |
| LC-Bandsperre, T-Schaltung, ungerade Ordnung | Ausgang nicht angeschlossen | Schaltung unvollständig |

`tests/test_filters.cpp` erzeugt 157 Filter über den Dialog, `tests/paste_schematics.cpp`
fügt sie in Qucs-S ein, und `tests/check_filters.py` simuliert sie mit qucsator_rf und
vergleicht mit den theoretischen Übertragungsfunktionen.

Noch nicht geändert: In `qucs-transcalc/stripline.cpp` steht `2*x/3*(1-x)`; die Formel von
Wheeler enthält an dieser Stelle vermutlich `x/(1-x)`.
