# uSimmics-Features im Vergleich zu Qucs-S

Vergleich des Funktionsumfangs von uSimmics (früher QucsStudio) und
[Qucs-S](https://github.com/ra3xdh/qucs_s) sowie eigenständige
Neuimplementierungen von Funktionen, die in Qucs-S fehlen.

Der Code hier wurde **neu geschrieben**. uSimmics wurde nicht dekompiliert, und es
ist weder Code noch anderes Material daraus enthalten.

| Ordner | Inhalt |
|---|---|
| `patches/` | Vollständige Änderungen als Git-Patches gegen Qucs-S |
| `src/` | Die neuen Dateien aus den Patches zum direkten Lesen |
| `tests/` | Testprogramme und Generator für das Testsignal |
| `docs/` | [Featurevergleich](docs/vergleich.md), [Abgleich mit uSimmics](docs/abgleich_usimmics.md), Fehler in [qucsator_rf](docs/qucsator_twist.md) und in der [Filtersynthese](docs/fehler_filtersynthese.md), Bilder |

## Patches

1. **Augendiagramm**: neuer Diagrammtyp für Transientensimulationen.
   Symbolperiode und Phase werden automatisch erkannt oder vorgegeben.
2. **Twisted Pair in Transcalc**: Analyse und Synthese verdrillter Leitungen
   nach P. Lefferson (1971), mit Export der Schaltung über die Zwischenablage.
3. **Weitere Leitungen in Transcalc**: Schlitzleitung, gekoppelte Streifenleitung,
   gekoppelte Koplanarleitung mit und ohne Metall auf der Unterseite.
4. **Bauteilrechner**: neues Programm für Spulen, Kondensatoren und
   Hohlraumresonatoren.
5. **Korrekturen in der Filtersynthese**: behebt [Fehler](docs/fehler_filtersynthese.md)
   in vorhandenen Filtern, unabhängig von den anderen Patches.
6. **Neue Filter**: Legendre, inverser Tschebyscheff, Diplexer, Triplexer und
   Bandpässe mit gekoppelten LC-Resonatoren.
7. **Beliebige Leitungsquerschnitte**: neues Programm, das ein oder zwei Leiter mit
   frei zusammengesetztem Querschnitt berechnet (Randelementmethode).
8. **Messgerätesteuerung**: neues Programm für SCPI-Befehle über Netzwerk oder
   serielle Schnittstelle, mit Wiederholung, Skripten und Speichern als Datensatz.

`patches/qucsator_rf/` enthält eine Korrektur für das Submodul qucsator_rf: Der
Verdrillungswinkel von `TWIST` wird in Grad statt in Radiant eingesetzt.

![Augendiagramm](docs/images/eye_auto.png)

![Twisted Pair in Transcalc](docs/images/transcalc_twistedpair.png)

![Gekoppelte Koplanarleitung](docs/images/transcalc_coupled_coplanar.png)

![Bauteilrechner](docs/images/component_designer.png)

![Filtersynthese](docs/images/filter_triplexer.png)

![Leitungsquerschnitt](docs/images/cross_section.png)

![Messgerätesteuerung](docs/images/instrument_control.png)

### Anwenden

Basis ist der Branch `current` von Qucs-S, Commit `d81bc7a`:

```sh
git clone --recurse-submodules https://github.com/ra3xdh/qucs_s.git
cd qucs_s
git checkout -b neue-features d81bc7a
git am --keep-cr /pfad/zu/patches/*.patch
git -C qucsator_rf am /pfad/zu/patches/qucsator_rf/*.patch
```

`--keep-cr` ist nötig, weil eine geänderte Datei in Qucs-S CRLF-Zeilenenden hat.

Für die serielle Schnittstelle in Patch 8 wird zusätzlich das Qt-Modul SerialPort
gebraucht (Debian/Ubuntu: `qt6-serialport-dev`). Ohne das Modul baut das Programm
trotzdem und unterstützt dann nur das Netzwerk.

### Testen

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
ninja -C build
/pfad/zu/tests/run_tests.sh build
```

Getestet unter Linux mit Qt 6.4.2. Noch offen: Windows, macOS und die
Übersetzungen der neuen Texte. Die Messgerätesteuerung wurde nur mit einem
nachgebildeten Gerät getestet, nicht mit echten Messgeräten. Die Schaltungen der
Filtersynthese wurden mit qucsator_rf simuliert, nicht mit ngspice.

## Lizenz

GPL, Version 2 oder (nach Wahl) jede spätere Version, wie Qucs-S. Siehe `COPYING`.
