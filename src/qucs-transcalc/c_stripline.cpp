/*
 * c_stripline.cpp - coupled stripline class implementation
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

/*
 * Two strips side by side in the middle between two ground planes, see:
 *   S. B. Cohn, "Shielded Coupled-Strip Transmission Line",
 *   IRE Transactions on Microwave Theory and Techniques, vol. 3, no. 5,
 *   pp. 29-38, Oct. 1955.
 */

#include <algorithm>
#include <cmath>

#include "c_stripline.h"
#include "coupledline.h"
#include "transline.h"
#include "units.h"

c_stripline::c_stripline() : coupledline() {}

c_stripline::~c_stripline() {}

/*
 * fringing() - fringing capacitance (divided by permittivity) of one edge of
 * a strip to both ground planes, x is thickness divided by plane distance
 */
static double fringing(double x) {
  if (x < 1e-12) {
    return 2.0 * log(2.0) / pi;
  }
  const double y = 1.0 / (1.0 - x);
  return (2.0 * y * log(y + 1.0) - (y - 1.0) * log(y * y - 1.0)) / pi;
}

/*
 * thinStrip() - capacitance (divided by permittivity) of an infinitely thin
 * strip, m is the elliptic modulus and mc its complement
 */
static double thinStrip(double m, double mc) {
  auto mean = [](double a, double b) { /* arithmetic-geometric mean */
                                       for (int i = 0;
                                            i < 30 && fabs(a - b) > 1e-15 * a;
                                            i++) {
                                         const double c = 0.5 * (a + b);
                                         b              = sqrt(a * b);
                                         a              = c;
                                       }
                                       return a;
  };
  return 4.0 * mean(1.0, m) / mean(1.0, mc);
}

/*
 * singleStrip() - impedance of a single strip without dielectric, see:
 *   H. A. Wheeler, "Transmission-Line Properties of a Strip Line Between
 *   Parallel Planes", IEEE Transactions on Microwave Theory and Techniques,
 *   vol. 26, no. 11, pp. 866-876, Nov. 1978.
 */
static double singleStrip(double width, double thick, double height) {
  const double x = thick / height;
  double u       = width / (height - thick);
  if (x > 0.0) {
    const double n = 2.0 / (1.0 + 2.0 / 3.0 * x / (1.0 - x));
    u += x / (pi * (1.0 - x)) *
         (1.0 - 0.5 * log(pow(x / (2.0 - x), 2.0) +
                          pow(0.0796 * x / (width / height + 1.1 * x), n)));
  }
  const double a = 8.0 / (pi * u);
  return 30.0 * log(1.0 + 0.5 * a * (a + sqrt(a * a + 6.27)));
}

/*
 * impedances() - even and odd mode impedance without dielectric
 *
 * The capacitances of thin strips are exact. A finite thickness is regarded
 * by correcting the fringing fields.
 */
void c_stripline::impedances(double width, double space, double thick,
                             double height, double& z0e, double& z0o) {
  /* hyperbolic functions, avoid numerical cancellation for wide strips */
  const double u  = tanh(0.5 * pi * width / height);
  const double v  = tanh(0.5 * pi * (width + space) / height);
  const double su = 1.0 / cosh(0.5 * pi * width / height);
  const double sv = 1.0 / cosh(0.5 * pi * (width + space) / height);

  /* capacitances of thin strips: single, even mode, odd mode */
  const double c1 = thinStrip(u, su);
  const double ce = thinStrip(u * v, sqrt(su * su + sv * sv * u * u));
  const double co = thinStrip(u / v, sqrt((su - sv) * (su + sv)) / v);

  /* single strip with finite thickness */
  const double ct =
      c1 * singleStrip(width, 0.0, height) / singleStrip(width, thick, height);
  const double f0 = fringing(0.0);
  const double ft = fringing(thick / height);

  const double cet = ct - ft / f0 * (c1 - ce);
  double cot       = ct + ft / f0 * (co - c1);
  if (space < 5.0 * thick) {
    /* regard plate capacitance between the strips */
    cot = ct + (co - c1) - 2.0 * (ft - f0) + 2.0 * thick / space;
  }
  z0e = ZF0 / cet;
  z0o = ZF0 / cot;
}

/*
 * calcModes() - impedance and effective dielectric constant of both modes
 */
bool c_stripline::calcModes(double width, double space, Mode& e, Mode& o) {
  if (!(width > 0.0) || !(space > 0.0) || !(h > t) || !(er > 0.0)) {
    return false;
  }
  impedances(width, space, t, h, e.z0, o.z0);
  e.z0 /= sqrt(er);
  o.z0 /= sqrt(er);
  e.er_eff = o.er_eff = er;
  return e.z0 > 0.0 && o.z0 > 0.0;
}

/*
 * calcLosses() - conductor losses with Wheeler's incremental inductance rule
 */
void c_stripline::calcLosses() {
  const double d  = 1e-3 * std::min(std::min(w, s), std::max(t, 1e-3 * h));
  const double rs = 1.0 / (sigma * skindepth);
  double e1, o1, e2, o2;

  /* all metal surfaces move back by distance d */
  impedances(w, s, t, h, e1, o1);
  impedances(w - 2.0 * d, s + 2.0 * d, std::max(0.0, t - 2.0 * d), h + 2.0 * d,
             e2, o2);
  even.alpha_c = 0.5 * rs * (e2 - e1) / d / (ZF0 * even.z0);
  odd.alpha_c  = 0.5 * rs * (o2 - o1) / d / (ZF0 * odd.z0);
  even.alpha_d = odd.alpha_d = pi * f / C0 * sqrt(er) * tand;
}
