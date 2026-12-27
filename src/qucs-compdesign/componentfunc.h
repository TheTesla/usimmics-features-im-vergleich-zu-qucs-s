/*
 * componentfunc.h - calculation of coils, capacitors and cavities
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef COMPONENTFUNC_H
#define COMPONENTFUNC_H

#include <QString>

#include <vector>

/* All functions use SI units. */
namespace component {

struct Resonance {
  QString mode;
  double frequency;
};

/* coils, inductance is valid as long as skin effect can be neglected */
double solenoidInductance(double turns, double diameter, double length,
                          double wire);
double solenoidWireLength(double turns, double diameter, double length);
double solenoidCapacitance(double diameter, double length);
double conicalInductance(int turns, double diameter1, double diameter2,
                         double length, double wire);
double conicalWireLength(double turns, double diameter1, double diameter2,
                         double length);
double bundleInductance(double turns, double diameter, double wire);
double spiralInductance(double turns, double outer, double inner, bool square);
double wireResistance(double length, double wire, double rho);
double wireResistance(double length, double wire, double rho, double frequency);

/* capacitors */
double plateCapacitance(double width, double length, double height,
                        double thickness, double er, bool fringing);
double stripsCapacitance(double width, double length, double gap, double er);
double interdigitalCapacitance(int fingers, double width, double length,
                               double gap, double height, double er);

/* cavity resonators, sorted by frequency */
std::vector<Resonance> rectangularCavity(double a, double b, double c,
                                         double er, int count);
std::vector<Resonance> cylindricalCavity(double diameter, double length,
                                         double er, int count);
double rectangularCavityQ(double a, double b, double c, double er, double rho);

} // namespace component

#endif // COMPONENTFUNC_H
