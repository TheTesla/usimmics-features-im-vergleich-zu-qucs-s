/*
 * coupledline.h - base class for two coupled quasi-TEM lines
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

#ifndef __COUPLEDLINE_H
#define __COUPLEDLINE_H

#include "transline.h"

class coupledline : public transline {
public:
  coupledline();
  virtual ~coupledline();

  void analyze();
  int synthesize();
  double effectiveEr(bool);
  double attenuation(bool);

protected:
  /* properties of the even or odd mode */
  struct Mode {
    double z0;      /* characteristic impedance */
    double er_eff;  /* effective dielectric constant */
    double alpha_c; /* conductor losses in Np/m */
    double alpha_d; /* dielectric losses in Np/m */
  };

  double er;   /* dielectric constant of the substrate */
  double tand; /* dielectric loss tangent */
  double h;    /* height of substrate */
  double t;    /* thickness of metal */
  double w;    /* width of the strips */
  double s;    /* spacing between the strips */
  double l;    /* length of the lines */
  Mode even;
  Mode odd;

  virtual void getProperties();
  /* impedance and effective dielectric constant only */
  virtual bool calcModes(double, double, Mode&, Mode&) = 0;
  virtual void calcLosses()                            = 0;

private:
  double ang_l; /* electrical length in angle */

  void show_results();
};

#endif /* __COUPLEDLINE_H */
