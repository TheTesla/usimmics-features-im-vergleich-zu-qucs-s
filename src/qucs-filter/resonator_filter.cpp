/*
 * resonator_filter.cpp - band pass with coupled LC resonators
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "../qucs/extsimkernels/spicecompat.h"
#include "qucsfilter.h"
#include "resonator_filter.h"

#include <QMessageBox>
#include <QString>

#include <vector>

// ====================================================================
// Creates a band-pass filter for small bandwidths. All inductors have the
// same value.
//   G. L. Matthaei, L. Young, E. M. T. Jones, "Microwave Filters,
//   Impedance-Matching Networks, and Coupling Structures", section 8.11,
//   McGraw-Hill, 1964.
// Input parameters:
//       Impedance  - input and output reference impedance in ohms
//       Resonator  - reactance of the inductors at center frequency in ohms
//       Order      - order of the filter
//       Frequency  - band start frequency
//       Frequency2 - band stop frequency
QString* Resonator_Filter::createSchematic(tFilter* Filter) {
  const int n        = Filter->Order;
  const double omega = 2.0 * pi * sqrt(Filter->Frequency * Filter->Frequency2);
  const double width =
      2.0 * pi * (Filter->Frequency2 - Filter->Frequency) / omega;
  const double y0 = 1.0 / Filter->Impedance;
  const double b  = 1.0 / Filter->Resonator;

  // admittance inverters, the first and last one are at the terminations
  std::vector<double> g(1, 1.0);
  for (int i = 0; i < n; i++) {
    g.push_back(getNormValue(i, Filter));
    if (g.back() > 1e30) {
      return NULL;
    }
  }
  g.push_back(1.0);

  bool possible = true;
  std::vector<double> coupling;                // series capacitors
  std::vector<double> shunt(n + 2, b / omega); // items 1...n
  for (int i = 0; i <= n; i++) {
    const bool end = i == 0 || i == n;
    double c       = width * b / sqrt(g[i] * g[i + 1]) / omega;
    double load    = c; // capacitance seen by the resonators
    if (end) {
      const double j = sqrt(y0 * b * width / (g[i] * g[i + 1])) / y0;
      possible       = possible && j < 1.0;
      c              = y0 * j / sqrt(1.0 - j * j) / omega;
      load           = c * (1.0 - j * j);
    }
    coupling.push_back(c);
    shunt[i] -= load;
    shunt[i + 1] -= load;
  }
  for (int i = 1; i <= n; i++) {
    possible = possible && shunt[i] > 0.0;
  }
  if (!possible) {
    QMessageBox::critical(
        0, QObject::tr("Error"),
        QObject::tr("Bandwidth is too large for this filter. "
                    "A smaller resonator reactance may help."));
    return NULL;
  }

  QString parts, wires;
  auto port = [&](int number, int x) {
    parts += QStringLiteral("<Pac P%1 1 %2 320 18 -26 0 1 \"%1\" 1 \"%3 Ohm\" "
                            "1 \"0 dBm\" 0 \"1 GHz\" 0>\n"
                            "<GND * 1 %2 350 0 0 0 0>\n")
                 .arg(number)
                 .arg(x)
                 .arg(Filter->Impedance);
    wires += getWireString(x, 240, x, 290);
  };
  port(1, 60);
  for (int i = 0; i <= n; i++) {
    const int x = 60 + 160 * i;
    parts += QStringLiteral("<C C1 1 %1 240 -26 -50 0 0 \"%2F\" 1>\n")
                 .arg(x + 70)
                 .arg(num2str(coupling[i]));
    wires += getWireString(x, 240, x + 40, 240);
    wires += getWireString(x + 100, 240, x + 160, 240);
    if (i < n) {
      parts += QStringLiteral("<C C1 1 %1 320 -26 -60 0 1 \"%3F\" 1>\n"
                              "<L L1 1 %2 320 17 -26 0 1 \"%4H\" 1>\n"
                              "<GND * 1 %2 350 0 0 0 0>\n")
                   .arg(x + 120)
                   .arg(x + 160)
                   .arg(num2str(shunt[i + 1]))
                   .arg(num2str(1.0 / (b * omega)));
      wires += getWireString(x + 160, 240, x + 160, 290);
      wires += getWireString(x + 120, 290, x + 160, 290);
      wires += getWireString(x + 120, 350, x + 160, 350);
    }
  }
  port(2, 60 + 160 * (n + 1));

  // create the Qucs schematic
  const double span = Filter->Frequency2 - Filter->Frequency;
  parts += QStringLiteral("<.SP SP1 1 70 420 0 67 0 0 \"lin\" 1 \"%1Hz\" 1 "
                          "\"%2Hz\" 1 \"401\" 1 \"no\" 0 \"1\" 0 \"2\" 0>\n")
               .arg(num2str(std::max(0.1 * Filter->Frequency,
                                     Filter->Frequency - 2.0 * span)))
               .arg(num2str(Filter->Frequency2 + 2.0 * span));
  if (QucsSettings.DefaultSimulator == spicecompat::simQucsator) {
    parts += "<Eqn Eqn1 1 290 430 -28 15 0 0 \"dBS21=dB(S[2,1])\" 1 "
             "\"dBS11=dB(S[1,1])\" 1 \"yes\" 0>\n";
  } else if (QucsSettings.DefaultSimulator == spicecompat::simNgspice) {
    parts += "<NutmegEq NutmegEq1 1 290 430 -28 15 0 0 \"SP1\" 1 "
             "\"dBS21=dB(S_2_1)\" 1 \"dBS11=dB(S_1_1)\" 1>\n";
  }

  const QString text =
      getTypeName(Filter) +
      QStringLiteral(" band-pass filter with coupled resonators \\n "
                     "%1Hz...%2Hz, \\n impedance matching %3 Ohm")
          .arg(num2str(Filter->Frequency))
          .arg(num2str(Filter->Frequency2))
          .arg(Filter->Impedance);
  return new QString(
      "<Qucs Schematic " PACKAGE_VERSION ">\n<Components>\n" + parts +
      "</Components>\n<Wires>\n" + wires +
      "</Wires>\n<Diagrams>\n</Diagrams>\n<Paintings>\n" +
      QStringLiteral("<Text 460 420 12 #000000 0 \"%1\">\n").arg(text) +
      "</Paintings>\n");
}
