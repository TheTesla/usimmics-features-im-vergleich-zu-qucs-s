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
| `docs/` | [Featurevergleich](docs/vergleich.md), [Befund zu qucsator_rf](docs/qucsator_twist.md), Bilder |

## Patches

1. **Augendiagramm**: neuer Diagrammtyp für Transientensimulationen.
   Symbolperiode und Phase werden automatisch erkannt oder vorgegeben.
2. **Twisted Pair in Transcalc**: Analyse und Synthese verdrillter Leitungen
   nach P. Lefferson (1971), mit Export der Schaltung über die Zwischenablage.

![Augendiagramm](docs/images/eye_auto.png)

![Twisted Pair in Transcalc](docs/images/transcalc_twistedpair.png)

### Anwenden

Basis ist der Branch `current` von Qucs-S, Commit `d81bc7a`:

```sh
git clone --recurse-submodules https://github.com/ra3xdh/qucs_s.git
cd qucs_s
git checkout -b neue-features d81bc7a
git am --keep-cr /pfad/zu/patches/*.patch
```

`--keep-cr` ist nötig, weil eine geänderte Datei in Qucs-S CRLF-Zeilenenden hat.

### Testen

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
ninja -C build qucs-s qucs-strans
/pfad/zu/tests/run_tests.sh build
```

Getestet unter Linux mit Qt 6.4.2. Noch offen: Windows, macOS und die
Übersetzungen der neuen Texte.

## Lizenz

GPL, Version 2 oder (nach Wahl) jede spätere Version, wie Qucs-S. Siehe `COPYING`.
