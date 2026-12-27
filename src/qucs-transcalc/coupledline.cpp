/*
 * coupledline.cpp - base class for two coupled quasi-TEM lines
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

#include <algorithm>
#include <cmath>
#include <limits>

#include "coupledline.h"
#include "transline.h"
#include "units.h"

static const double NEPER_TO_DB = 20.0 / log(10.0);

coupledline::coupledline() : transline(), even(), odd() {}

coupledline::~coupledline() {}

/*
 * getProperties() - get and assign all parameters
 */
void coupledline::getProperties() {
  er    = getProperty("Er");
  mur   = getProperty("Mur");
  h     = getProperty("H", UNIT_LENGTH, LENGTH_M);
  t     = getProperty("T", UNIT_LENGTH, LENGTH_M);
  sigma = getProperty("Cond");
  tand  = getProperty("Tand");
  f     = getProperty("Freq", UNIT_FREQ, FREQ_HZ);
  w     = getProperty("W", UNIT_LENGTH, LENGTH_M);
  s     = getProperty("S", UNIT_LENGTH, LENGTH_M);
  l     = getProperty("L", UNIT_LENGTH, LENGTH_M);
  ang_l = getProperty("Ang_l", UNIT_ANG, ANG_RAD);

  skindepth = skin_depth();
}

/*
 * analyze() - analysis function
 */
void coupledline::analyze() {
  getProperties();

  even = odd = {0.0, 0.0, 0.0, 0.0};
  if (calcModes(w, s, even, odd)) {
    calcLosses();
  } else {
    even = odd = {0.0, 0.0, 0.0, 0.0};
  }
  /* geometric mean of the electrical angles like for coupled microstrips */
  ang_l = 2.0 * pi * f / C0 * l * pow(even.er_eff * odd.er_eff, 0.25);

  setProperty("Z0e", even.z0, UNIT_RES, RES_OHM);
  setProperty("Z0o", odd.z0, UNIT_RES, RES_OHM);
  setProperty("Ang_l", ang_l, UNIT_ANG, ANG_RAD);

  show_results();
}

/*
 * synthesize() - find width and spacing with damped Newton iterations
 *
 * The logarithms of all quantities are used, so no size can become negative.
 */
int coupledline::synthesize() {
  getProperties();
  const double z0e = getProperty("Z0e", UNIT_RES, RES_OHM);
  const double z0o = getProperty("Z0o", UNIT_RES, RES_OHM);
  if (!(z0o > 0.0) || !(z0e > z0o) || !(h > 0.0) || !(f > 0.0)) {
    return -1;
  }

  Mode e, o;
  auto deviation = [&](double x, double y, double& de, double& dodd) {
    if (!calcModes(h * exp(x), h * exp(y), e, o)) {
      return std::numeric_limits<double>::infinity();
    }
    de   = log(e.z0 / z0e);
    dodd = log(o.z0 / z0o);
    return hypot(de, dodd);
  };

  /* coarse search for a starting point */
  double x = 0.0, y = 0.0, de = 0.0, dodd = 0.0;
  double error = std::numeric_limits<double>::infinity();
  for (double u = -5.0; u <= 2.1; u += 1.0) {
    for (double v = -5.0; v <= 1.1; v += 1.0) {
      double a, b;
      const double test = deviation(u, v, a, b);
      if (test < error) {
        x = u, y = v, de = a, dodd = b, error = test;
      }
    }
  }

  for (int i = 0; i < 100 && error > 1e-7; i++) {
    const double step = 1e-4;
    double ex, ox, ey, oy;
    if (!std::isfinite(deviation(x + step, y, ex, ox)) ||
        !std::isfinite(deviation(x, y + step, ey, oy))) {
      return -1;
    }
    ex               = (ex - de) / step;
    ox               = (ox - dodd) / step;
    ey               = (ey - de) / step;
    oy               = (oy - dodd) / step;
    const double det = ex * oy - ey * ox;
    double dx        = -(de * oy - dodd * ey) / det;
    double dy        = -(ex * dodd - ox * de) / det;
    const double big = std::max(fabs(dx), fabs(dy));
    if (!std::isfinite(big)) {
      return -1;
    }
    if (big > 1.0) {
      dx /= big;
      dy /= big;
    }

    double a, b, test;
    int halvings = 0;
    while (!((test = deviation(x + dx, y + dy, a, b)) < error)) {
      if (++halvings > 30) {
        return -1;
      }
      dx *= 0.5;
      dy *= 0.5;
    }
    x += dx, y += dy, de = a, dodd = b, error = test;
  }
  if (!(error < 1e-4)) {
    return -1;
  }

  w = h * exp(x);
  s = h * exp(y);
  if (!calcModes(w, s, even, odd)) {
    return -1;
  }
  calcLosses();
  l = ang_l * C0 / (2.0 * pi * f * pow(even.er_eff * odd.er_eff, 0.25));

  setProperty("W", w, UNIT_LENGTH, LENGTH_M);
  setProperty("S", s, UNIT_LENGTH, LENGTH_M);
  setProperty("L", l, UNIT_LENGTH, LENGTH_M);

  show_results();
  return 0;
}

/*
 * effectiveEr() - effective dielectric constant of last calculation
 */
double coupledline::effectiveEr(bool isOdd) {
  return isOdd ? odd.er_eff : even.er_eff;
}

/*
 * attenuation() - attenuation of last calculation in dB/m
 */
double coupledline::attenuation(bool isOdd) {
  const Mode& mode = isOdd ? odd : even;
  return NEPER_TO_DB * (mode.alpha_c + mode.alpha_d);
}

/*
 * show_results() - show results
 */
void coupledline::show_results() {
  setResult(0, even.er_eff, "");
  setResult(1, odd.er_eff, "");
  setResult(2, NEPER_TO_DB * even.alpha_c * l, "dB");
  setResult(3, NEPER_TO_DB * odd.alpha_c * l, "dB");
  setResult(4, NEPER_TO_DB * even.alpha_d * l, "dB");
  setResult(5, NEPER_TO_DB * odd.alpha_d * l, "dB");
  setResult(6, convertProperty("T", skindepth, UNIT_LENGTH, LENGTH_M),
            getUnit("T"));
}
