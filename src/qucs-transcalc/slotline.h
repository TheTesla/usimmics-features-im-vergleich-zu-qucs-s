/*
 * slotline.h - slotline class definition
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this package; see the file COPYING.  If not, write to
 * the Free Software Foundation, Inc., 51 Franklin Street - Fifth Floor,
 * Boston, MA 02110-1301, USA.
 *
 */

#ifndef __SLOTLINE_H
#define __SLOTLINE_H

#include "transline.h"

class slotline : public transline {
public:
  slotline();
  ~slotline();

  void analyze();
  int synthesize();

private:
  double er;     /* dielectric constant of the substrate */
  double tand;   /* dielectric loss tangent */
  double h;      /* height of substrate */
  double t;      /* thickness of metal */
  double s;      /* width of the slot */
  double l;      /* length of the line */
  double Z0;     /* characteristic impedance (power-voltage definition) */
  double ang_l;  /* electrical length in angle */
  double er_eff; /* effective dielectric constant */

  void getProperties();
  double surfaceWave(double);
  double susceptance(double, double, double);
  double propagation(double, double);
  bool calculate(double);
  double conductorLosses();
  double dielectricLosses();
  void show_results();
};

#endif /* __SLOTLINE_H */
