/*
 * twistedpair.h - twisted pair class definition
 *
 * Copyright (C) 2026 by the Qucs-S team
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or (at
 * your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this package; see the file COPYING.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street - Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 */

#ifndef __TWISTEDPAIR_H
#define __TWISTEDPAIR_H

class twistedpair : public transline {
public:
  twistedpair();
  ~twistedpair();

  void analyze();
  int synthesize();

private:
  double er;     /* dielectric constant of the insulator */
  double tand;   /* dielectric loss tangent */
  double d;      /* diameter of the conductor */
  double D;      /* diameter of the wire, i.e. including the insulator */
  double twists; /* number of twists per meter */
  double l;      /* length of the cable */
  double Z0;     /* characteristic impedance */
  double ang_l;  /* electrical length in angle */
  double er_eff; /* effective dielectric constant */

  void getProperties();
  double pitchAngle(double);
  double effectiveEr(double);
  double impedance(double, double);
  double wireLength();
  double conductorLosses();
  double dielectricLosses();
  bool solveInsulatorDiameter();
  void show_results();
};

#endif /* __TWISTEDPAIR_H */
