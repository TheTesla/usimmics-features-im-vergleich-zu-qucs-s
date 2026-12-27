# Abgleich der neuen Funktionen mit uSimmics

uSimmics 6.0 lief dafür unverändert unter Linux mit Wine. Verglichen wurden nur Eingaben
und Ergebnisse. Wo beide Programme voneinander abweichen, entscheidet eine unabhängige
Rechnung (Formel aus der Literatur, Finite Differenzen, Momentenmethode oder Simulation
der erzeugten Schaltung).

## Augendiagramm

Beide Programme erkennen für dasselbe Signal dieselbe Symbolperiode (400 ps) und zeigen
dasselbe Auge.

## Leitungen (Transcalc)

| Leitung | hier | uSimmics | unabhängige Rechnung |
|---|---|---|---|
| Twisted Pair ohne Verdrillung | 124,27 Ohm | 124,27 Ohm | |
| Twisted Pair, 80 Windungen/m | 120,49 Ohm | 124,27 Ohm | 120,49 Ohm (Lefferson, Winkel in Grad) |
| gekoppelte Streifenleitung, gerade/ungerade | 32,86 / 29,84 Ohm | 32,85 / 29,83 Ohm | |
| gekoppelte Koplanarleitung | 128,5 / 57,1 Ohm | 127,5 / 55,8 Ohm | 127,0 / 57,2 Ohm (Finite Differenzen) |
| dieselbe mit Metall auf der Unterseite | 81,2 / 52,8 Ohm | 80,4 / 51,6 Ohm | 80,9 / 52,8 Ohm (Finite Differenzen) |
| Schlitzleitung, er = 9,7, S = H = 1 mm, 3 GHz | 99,3 Ohm, er_eff 2,89 | 77,9 Ohm, er_eff 4,75 | 99,3 Ohm, er_eff 2,92 (Janaswamy/Schaubert) |

- uSimmics setzt den Verdrillungswinkel wie qucsator_rf in Radiant ein
  (siehe [Befund](qucsator_twist.md)) und zählt beim Twisted Pair die Leiterverluste nur
  eines Drahts.
- Bei der Schlitzleitung liegen die Werte hier meist innerhalb von 2 % der Formeln, bei
  hohem er und breitem Schlitz weicht er_eff um bis zu 13 % ab.
- Die gekoppelten Koplanarleitungen vernachlässigen die Metalldicke. Mit Metall auf der
  Unterseite fehlen deren Leiterverluste.

## Leitungsquerschnitte

Mikrostreifenleitung mit abgeschrägten Kanten: W = 0,93 mm unten und 0,87 mm oben,
t = 35 um, H = 0,5 mm, er = 4,5, tan(d) = 0,02, 1 GHz

| | hier | uSimmics | unabhängige Rechnung |
|---|---|---|---|
| Wellenwiderstand | 49,72 Ohm | 49,95 Ohm | |
| er_eff | 3,353 | 3,374 | |
| Leiterverluste | 0,98 dB/m | 1,22 dB/m | 0,98 dB/m (Regel der inkrementellen Induktivität) |
| dielektrische Verluste | 2,97 dB/m | 2,87 dB/m | |

Die Regel der inkrementellen Induktivität wurde mit demselben Feldlöser ausgewertet; sie
prüft also die Verlustrechnung, nicht den Feldlöser selbst. Dieser stimmt bei
Koaxialkabel, exzentrischem Koaxialkabel, Zweidrahtleitung und gekoppelter
Streifenleitung auf 0,1 % mit den exakten Lösungen überein, bei einem Draht über einer
Massefläche auf 0,5 %. uSimmics hat ein begrenztes Rechengebiet und warnt bei
diesem Beispiel vor Ungenauigkeit durch den Rand.

Grenzen: höchstens zwei Signalleiter, Näherung für Quasi-TEM-Wellen. Sehr dünne Spalte
(etwa 0,5 um neben 10 mm breiten Flächen) werden als zu komplex abgelehnt.

## Messgerätesteuerung

Kein Abgleich mit uSimmics, weil kein Messgerät zur Verfügung stand. Geprüft wurde gegen
ein nachgebildetes Gerät über TCP und über ein Pseudo-Terminal.

## Bauteilrechner

| Bauteil | hier | uSimmics | unabhängige Rechnung |
|---|---|---|---|
| Zylinderspule, N=20, D=5, L=8, d=0,2 mm | 0,954 uH | 0,957 uH | 0,952 uH (Neumann-Integral) |
| konische Spule, 2...10 mm, sonst gleich | 1,247 uH | 1,507 uH | 1,246 uH (Neumann-Integral) |
| Ringspule, N=50, D=50, d=0,2 mm | 296 uH | 283 uH | |
| runde Spirale, N=5, D=25, A=5 mm | 328,6 nH | 325,7 nH | |
| Plattenkondensator, 10 x 20 x 1 mm, er=9,8 | 20,3 pF | 22,2 pF | 20,2 pF (Momentenmethode) |
| Streifen nebeneinander, 10 x 20, Abstand 1 mm | 3,33 pF | 4,05 pF | 3,3 pF (Momentenmethode) |
| Interdigitalkondensator, 4 Finger | 164,9 fF | 163,9 fF | |
| Hohlraum 2 x 1 x 4 mm, er=9,8, TE101 | 26,77 GHz | 26,77 GHz | |

Bei Ringspule, Spirale und Interdigitalkondensator gibt es keine unabhängige Rechnung;
dort sind beide Werte Näherungen aus unterschiedlichen Formeln.

Die Eigenkapazität der Zylinderspule stammt hier aus der Formel von Medhurst (237 fF),
uSimmics nennt 176 fF. Daher unterscheidet sich auch die Eigenresonanz (335 und 295 MHz).

## Filtersynthese

| Filter | Vergleich |
|---|---|
| Diplexer Butterworth 3. Ordnung | gleiche Bauteilwerte |
| Diplexer Tschebyscheff 3. Ordnung | gleiches Verhalten: 3,01 dB bei der Trennfrequenz, S11 höchstens -31,1 dB |
| Triplexer Butterworth 3. Ordnung | gleiche Bauteilwerte |
| inverser Tschebyscheff 3. Ordnung | gleiche Bauteilwerte |
| Legendre 4. und 5. Ordnung | beide 3,01 dB bei der Eckfrequenz |
| Legendre 3. Ordnung | hier 3,01 dB, uSimmics 6,7 dB bei der Eckfrequenz. uSimmics verwendet die ersten drei Werte des Filters 5. Ordnung. |
| gekoppelte Resonatoren, Bessel 3. Ordnung, 1...1,1 GHz | hier 0 dB Durchgangsdämpfung, uSimmics 3,7 dB. uSimmics setzt am Ausgang denselben Koppelkondensator ein wie am Eingang, obwohl das Bessel-Filter unsymmetrisch ist. |

Unterschiede im Umfang: uSimmics erlaubt beim inversen Tschebyscheff-Filter auch gerade
Ordnungen. Bei 4. Ordnung hält es die verlangten 0,1 dB nicht ein (0,21 dB). Hier sind nur
ungerade Ordnungen möglich.

## Reproduzieren

Die Vergleichswerte aus eigener Rechnung stammen aus `tests/reference_coupled_lines.py`,
`tests/reference_components.py` und `tests/check_filters.py`.
