/*
 * multiplexer.cpp - diplexer and triplexer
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
#include "multiplexer.h"
#include "qucsfilter.h"

#include <QString>

// ====================================================================
// Creates a diplexer (low pass and high pass) or a triplexer (low pass, high
// pass and band pass). All filters are made for a source without internal
// resistance. Hence, their input admittances complement one another to the
// one of the reference impedance. This is exact for a Butterworth diplexer.
// Input parameters:
//       Class      - CLASS_DIPLEXER
//                    CLASS_TRIPLEXER
//       Impedance  - reference impedance of all ports in ohms
//       Order      - order of the low-pass prototype
//       Frequency  - (first) crossover frequency
//       Frequency2 - second crossover frequency (only for triplexer)
QString* Multiplexer::createSchematic(tFilter* Filter) {
  const std::vector<double> values = getSinglyTerminatedValues(Filter);
  if (values.empty()) {
    return NULL;
  }

  // Omega is the 3dB frequency of the prototype
  double Omega = 1.0;
  if (Filter->Type == TYPE_CHEBYSHEV) {
    const double e = sqrt(pow(10.0, Filter->Ripple / 10.0) - 1.0);
    Omega          = cosh(acosh(1.0 / e) / double(Filter->Order));
  }

  const bool triplexer = Filter->Class == CLASS_TRIPLEXER;
  const double low     = 2.0 * pi * Filter->Frequency;
  const double high    = triplexer ? 2.0 * pi * Filter->Frequency2 : low;
  const double z       = Filter->Impedance;
  const int rows       = triplexer ? 3 : 2;
  const int xp         = 240 + 140 * ((Filter->Order + 1) / 2);

  QString parts, wires;
  auto part = [&](const QString& type, int x, int y, bool shunt, double value) {
    const char* text = "17 -26";
    if (!shunt) {
      text = type == "L" ? "-26 -44" : "-26 10";
    }
    parts += QStringLiteral("<%1 %8 1 %2 %3 %4 0 %5 \"%6%7\" 1>\n")
                 .arg(type)
                 .arg(x)
                 .arg(y)
                 .arg(text)
                 .arg(shunt ? 1 : 0)
                 .arg(num2str(value))
                 .arg(type == "L" ? "H" : "F")
                 .arg(type + "1");
  };
  auto ground = [&](int x, int y) {
    parts += QStringLiteral("<GND * 1 %1 %2 0 0 0 0>\n").arg(x).arg(y);
  };
  auto port = [&](int number, int x, int y) {
    parts += QStringLiteral("<Pac P%1 1 %2 %3 18 -26 0 1 \"%1\" 1 \"%4 Ohm\" "
                            "1 \"0 dBm\" 0 \"1 GHz\" 0>\n")
                 .arg(number)
                 .arg(x)
                 .arg(y + 80)
                 .arg(z);
    ground(x, y + 110);
    wires += getWireString(x, y, x, y + 50);
  };

  // common port
  port(1, 60, 240);
  wires += getWireString(60, 240, 120, 240);
  for (int i = 1; i < rows; i++) {
    wires += getWireString(120, 70 + 170 * i, 120, 240 + 170 * i);
  }

  for (int row = 0; row < rows; row++) {
    const int y = 240 + 170 * row;
    for (int i = 0; i < Filter->Order; i++) {
      const int x      = 120 + 140 * (i / 2);
      const bool shunt = i & 1;
      const double g   = values[i] * Omega;
      if (row < 2) {
        // change all inductors into capacitors for high pass
        const bool coil    = shunt == (row == 1);
        const double omega = row == 0 ? low : high;
        const double v     = (row == 0 ? g : 1.0 / g) / omega;
        const QString type = coil ? "L" : "C";
        if (shunt) {
          part(type, x + 120, y + 80, true, coil ? v * z : v / z);
        } else {
          part(type, x + 60, y, false, coil ? v * z : v / z);
          wires += getWireString(x, y, x + 30, y);
          wires += getWireString(x + 90, y, x + 140, y);
        }
      } else {
        const double v = g / (high - low);
        const double w = 1.0 / (low * high * v);
        if (shunt) {
          part("L", x + 120, y + 80, true, w * z);
          part("C", x + 60, y + 80, true, v / z);
          wires += getWireString(x + 60, y + 50, x + 120, y + 50);
          wires += getWireString(x + 60, y + 110, x + 120, y + 110);
        } else {
          part("L", x + 90, y, false, v * z);
          part("C", x + 30, y, false, w / z);
          wires += getWireString(x + 120, y, x + 140, y);
        }
      }
      if (shunt) {
        ground(x + 120, y + 110);
        wires += getWireString(x + 120, y, x + 120, y + 50);
      }
    }
    wires += getWireString(120 + 140 * ((Filter->Order + 1) / 2), y, xp, y);
    port(row + 2, xp, y);
  }

  // create the Qucs schematic
  const int y = 240 + 170 * rows + 40;
  parts += QStringLiteral("<.SP SP1 1 70 %1 0 67 0 0 \"log\" 1 \"%2Hz\" 1 "
                          "\"%3Hz\" 1 \"201\" 1 \"no\" 0 \"1\" 0 \"2\" 0>\n")
               .arg(y)
               .arg(num2str(low / 20.0 / pi))
               .arg(num2str(high * 5.0 / pi));
  const bool qucsator =
      QucsSettings.DefaultSimulator == spicecompat::simQucsator;
  if (qucsator || QucsSettings.DefaultSimulator == spicecompat::simNgspice) {
    QString equations;
    for (int i = rows + 1; i > 0; i--) {
      equations += QStringLiteral(" \"dBS%1%2=dB(S%3)\" 1")
                       .arg(i)
                       .arg(1)
                       .arg(QString(qucsator ? "[%1,1]" : "_%1_1").arg(i));
    }
    parts += QString(qucsator ? "<Eqn Eqn1 1 290 %1 -28 15 0 0%2 \"yes\" 0>\n"
                              : "<NutmegEq NutmegEq1 1 290 %1 -28 15 0 0 "
                                "\"SP1\" 1%2>\n")
                 .arg(y + 10)
                 .arg(equations);
  }

  QString text = getTypeName(Filter) + (triplexer ? " triplexer" : " diplexer");
  text += QStringLiteral(" \\n %1Hz").arg(num2str(Filter->Frequency));
  if (triplexer) {
    text += QStringLiteral(" and %1Hz").arg(num2str(Filter->Frequency2));
  }
  text += QStringLiteral(" crossover, \\n impedance matching %1 Ohm").arg(z);

  return new QString(
      "<Qucs Schematic " PACKAGE_VERSION ">\n<Components>\n" + parts +
      "</Components>\n<Wires>\n" + wires +
      "</Wires>\n<Diagrams>\n</Diagrams>\n<Paintings>\n" +
      QStringLiteral("<Text 460 %1 12 #000000 0 \"%2\">\n").arg(y).arg(text) +
      "</Paintings>\n");
}
