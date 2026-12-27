# qucsator_rf: Verdrillungswinkel der Komponente TWIST

`src/components/twistedpair.cpp` berechnet den Füllfaktor nach Lefferson:

    q = 0.25 + 0.0004 * theta^2

Die Formel gilt für `theta` in **Grad**. `twistedpair::calcPropagation()` setzt den
Winkel aber in **Radiant** ein. Die Verdrillung hat dadurch fast keinen Einfluss.

Beispiel (`tests/twist_qucsator.net`): d = 0,5 mm, D = 0,9 mm, 80 Windungen/m, er = 2,3

| | er_eff | Z0 |
|---|---|---|
| theta in Grad (richtig, wie Transcalc-Patch) | 1,410 | 120,5 Ohm |
| theta in Radiant (qucsator_rf) | 1,325 | 124,3 Ohm |

qucsator_rf liefert in der Simulation 124,27 Ohm, mit dem Patch in `patches/qucsator_rf/`
120,49 Ohm. Der Patch behebt außerdem eine Division durch null ohne Verdrillung (T = 0).

Hinweis: Lefferson nennt 0.0004 für harte Isolierungen und 0.001 für Teflon. KiCad
verwendet mit 0.0007 einen Mittelwert, rechnet aber ebenfalls in Grad.

Quellen: [Qucs-Dokumentation](https://qucs.sourceforge.net/tech/node93.html),
[KiCad-Quellcode](https://gitlab.com/kicad/code/kicad/-/blob/master/common/transline_calculations/twistedpair.cpp)
