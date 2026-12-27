/*
 * c_coplanar.h - coupled coplanar waveguide class definition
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

#ifndef __C_COPLANAR_H
#define __C_COPLANAR_H

#include "coupledline.h"

class c_coplanar : public coupledline {
public:
  c_coplanar(bool);
  ~c_coplanar();

private:
  bool backMetal; /* metallisation on the bottom of the substrate */
  double g;       /* gap between strips and ground planes */

  void getProperties();
  bool calcModes(double, double, Mode&, Mode&);
  void calcLosses();
  double capacitance(double, double, double, bool);
  double edgeResistance(bool);
};

#endif /* __C_COPLANAR_H */
