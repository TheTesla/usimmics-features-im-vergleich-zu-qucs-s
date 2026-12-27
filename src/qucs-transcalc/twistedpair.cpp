/*
 * twistedpair.cpp - twisted pair class implementation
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

/*
 * The quasi-static model is taken from:
 *   P. Lefferson, "Twisted Magnet Wire Transmission Line",
 *   IEEE Transactions on Parts, Hybrids, and Packaging, vol. PHP-7, no. 4,
 *   pp. 148-154, Dec. 1971.
 */

#include <algorithm>
#include <cmath>

#include "transline.h"
#include "twistedpair.h"
#include "units.h"

static const double NEPER_TO_DB = 20.0 / log(10.0);

twistedpair::twistedpair() : transline() {}

twistedpair::~twistedpair() {}

/*
 * getProperties() - get and assign all parameters
 */
void twistedpair::getProperties() {
  er     = getProperty("Er");
  mur    = getProperty("Mur");
  sigma  = getProperty("Cond");
  tand   = getProperty("Tand");
  f      = getProperty("Freq", UNIT_FREQ, FREQ_HZ);
  d      = getProperty("d", UNIT_LENGTH, LENGTH_M);
  D      = getProperty("D", UNIT_LENGTH, LENGTH_M);
  twists = getProperty("Twists");
  l      = getProperty("L", UNIT_LENGTH, LENGTH_M);
  Z0     = getProperty("Z0", UNIT_RES, RES_OHM);
  ang_l  = getProperty("Ang_l", UNIT_ANG, ANG_RAD);
}

/*
 * pitchAngle() - angle between wire and cable axis in radians
 */
double twistedpair::pitchAngle(double diameter) {
  return atan(twists * pi * diameter);
}

/*
 * effectiveEr() - effective dielectric constant
 *
 * The empirical filling factor needs the pitch angle in degrees. The
 * coefficient 0.0004 holds for common insulators, whereas 0.001 fits better
 * for soft PTFE. The factor is limited to 1, because the field can't be more
 * than completely inside the insulator.
 */
double twistedpair::effectiveEr(double diameter) {
  const double theta = pitchAngle(diameter) * 180.0 / pi;
  const double q     = std::min(1.0, 0.25 + 0.0004 * theta * theta);
  return 1.0 + q * (er - 1.0);
}

/*
 * impedance() - characteristic impedance
 */
double twistedpair::impedance(double inner, double outer) {
  return ZF0 / pi / sqrt(effectiveEr(outer)) * acosh(outer / inner);
}

/*
 * wireLength() - length of the untwisted wire per length of the cable
 */
double twistedpair::wireLength() {
  return 1.0 / cos(pitchAngle(D));
}

/*
 * conductorLosses() - losses per wire length in dB/m, current flows in a
 * layer having the thickness of the skin depth
 */
double twistedpair::conductorLosses() {
  const double outer = d / 2.0;
  const double inner = std::max(0.0, outer - skin_depth());
  const double area  = pi * (outer * outer - inner * inner);
  return NEPER_TO_DB / (sigma * area * Z0);
}

/*
 * dielectricLosses() - losses per wire length in dB/m
 */
double twistedpair::dielectricLosses() {
  return NEPER_TO_DB * pi * f / C0 * sqrt(er_eff) * tand;
}

/*
 * analyze() - analysis function
 */
void twistedpair::analyze() {
  getProperties();

  er_eff = effectiveEr(D);
  Z0     = impedance(d, D);
  /* electrical angle in radians */
  ang_l = 2.0 * pi * f / C0 * sqrt(er_eff) * l * wireLength();

  setProperty("Z0", Z0, UNIT_RES, RES_OHM);
  setProperty("Ang_l", ang_l, UNIT_ANG, ANG_RAD);

  show_results();
}

/*
 * solveInsulatorDiameter() - find wire diameter for the desired impedance
 *
 * The effective dielectric constant depends on the diameter, too. So there
 * is no closed solution.
 */
bool twistedpair::solveInsulatorDiameter() {
  double low  = d; /* impedance is zero here */
  double high = 2.0 * d;

  for (int i = 0; impedance(d, high) < Z0; i++) {
    if (i >= 50) {
      return false;
    }
    low = high;
    high *= 2.0;
  }

  for (int i = 0; i < 100; i++) {
    const double middle = 0.5 * (low + high);
    if (impedance(d, middle) < Z0) {
      low = middle;
    } else {
      high = middle;
    }
  }
  D = 0.5 * (low + high);
  return true;
}

/*
 * synthesize() - synthesis function
 */
int twistedpair::synthesize() {
  getProperties();

  if (!(Z0 > 0.0) || !(f > 0.0)) {
    return -1;
  }

  if (isSelected("D")) {
    if (!(d > 0.0) || !solveInsulatorDiameter()) {
      return -1;
    }
    setProperty("D", D, UNIT_LENGTH, LENGTH_M);
  } else {
    d = D / cosh(Z0 * pi * sqrt(effectiveEr(D)) / ZF0);
    setProperty("d", d, UNIT_LENGTH, LENGTH_M);
  }

  er_eff = effectiveEr(D);
  /* calculate physical length */
  l = ang_l * C0 / (2.0 * pi * f * sqrt(er_eff)) / wireLength();
  setProperty("L", l, UNIT_LENGTH, LENGTH_M);

  show_results();

  return 0;
}

/*
 * show_results() - show results
 */
void twistedpair::show_results() {
  const double length = l * wireLength();

  setResult(0, er_eff, "");
  setResult(1, conductorLosses() * length, "dB");
  setResult(2, dielectricLosses() * length, "dB");
  setResult(3, pitchAngle(D) * 180.0 / pi, "Deg");
}
