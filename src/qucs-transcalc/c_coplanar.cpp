/*
 * c_coplanar.cpp - coupled coplanar waveguide class implementation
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
 * Two strips side by side between two ground planes, all on top of a
 * substrate with or without metallisation at the bottom. The quasi-static
 * capacitances are calculated with Galerkin's method in the spectral domain,
 * where the unknowns are the electric fields in the three slots:
 *   T. Itoh, "Spectral Domain Immitance Approach for Dispersion
 *   Characteristics of Generalized Printed Transmission Lines", IEEE
 *   Transactions on Microwave Theory and Techniques, vol. 28, no. 7,
 *   pp. 733-736, July 1980.
 * The metal is assumed to be infinitely thin.
 */

#include <algorithm>
#include <cmath>

#include "c_coplanar.h"
#include "coupledline.h"
#include "transline.h"
#include "units.h"

/* number of basis functions per slot */
static const int ORDER = 4;

/*
 * bessel() - Bessel functions of first kind, order 0 to 2*ORDER-1
 */
static void bessel(double x, double* y) {
  const int size = 2 * ORDER;
  if (x > size) { /* forward recurrence is stable here */
    y[0] = j0(x);
    y[1] = j1(x);
    for (int n = 1; n < size - 1; n++) {
      y[n + 1] = 2.0 * n / x * y[n] - y[n - 1];
    }
  } else {
    for (int n = 0; n < size; n++) {
      y[n] = jn(n, x);
    }
  }
}

c_coplanar::c_coplanar(bool back) : coupledline(), backMetal(back) {}

c_coplanar::~c_coplanar() {}

/*
 * getProperties() - get and assign all parameters
 */
void c_coplanar::getProperties() {
  coupledline::getProperties();
  g = getProperty("G", UNIT_LENGTH, LENGTH_M);
}

/*
 * capacitance() - capacitance per length (divided by permittivity of vacuum)
 * of one strip
 *
 * The field in the slots is a sum of Chebyshev polynomials multiplied by the
 * edge condition. The first one is given by the voltage across the slot, the
 * others are found by minimizing the energy.
 */
double c_coplanar::capacitance(double width, double space, double eps,
                               bool isOdd) {
  static const double node[]   = {-0.9061798459386640, -0.5384693101056831, 0.0,
                                  0.5384693101056831, 0.9061798459386640};
  static const double weight[] = {0.2369268850561891, 0.4786286704993665,
                                  0.5688888888888889, 0.4786286704993665,
                                  0.2369268850561891};
  /* first function is the prescribed field */
  const int size       = 2 * ORDER;
  const double inner   = 0.5 * space; /* half width of middle slot */
  const double outer   = 0.5 * g;     /* half width of outer slots */
  const double center  = inner + width + outer;
  const double maxAlf  = std::max(12.0 * pi / std::min(inner, outer), 20.0 / h);
  const double maxStep = 0.5 * pi / (center + outer);

  double m[2 * ORDER][2 * ORDER] = {};
  double step = 0.05 * std::min(1.0 / h, 1.0 / (center + outer));
  for (double start = 0.0; start < maxAlf;) {
    for (int i = 0; i < 5; i++) {
      const double alf = start + 0.5 * step * (node[i] + 1.0);
      const double th  = tanh(alf * h);
      const double sub =
          backMetal ? eps / th : eps * (1.0 + eps * th) / (eps + th);
      const double q = weight[i] * step / (4.0 * pi) * (1.0 + sub) / alf;

      const double co = 2.0 * cos(alf * center);
      const double si = 2.0 * sin(alf * center);
      double v[2 * ORDER], bo[2 * ORDER], bi[2 * ORDER];
      bessel(alf * outer, bo);
      bessel(alf * inner, bi);
      for (int n = 0; n < ORDER; n++) {
        const double sign = (n / 2) % 2 ? -1.0 : 1.0;
        const double b    = sign * bo[n];
        const double c    = n % 2 ? -bi[2 * n + !isOdd] : bi[2 * n + !isOdd];
        if (isOdd) {
          v[n] = n % 2 ? -b * si : b * co;
        } else {
          v[n] = n % 2 ? b * co : b * si;
        }
        if (n > 0 || !isOdd) {
          v[ORDER + n - isOdd] = c;
        } else {
          v[0] -= 2.0 * c;
        }
      }
      if (isOdd) {
        v[size - 1] = 0.0;
      }
      for (int a = 0; a < size; a++) {
        for (int b = a; b < size; b++) {
          m[a][b] += q * v[a] * v[b];
        }
      }
    }
    start += step;
    step = std::min(1.3 * step, maxStep);
  }

  /* remaining part with asymptotic expression of the Bessel functions, all
   * products of different slots or of sine and cosine cancel out */
  const double tail      = (1.0 + eps) / (2.0 * pi * pi * maxAlf);
  const double outerTail = 2.0 * tail / outer;
  const double innerTail = tail / inner;
  for (int a = 0; a < ORDER; a++) {
    for (int b = a; b < ORDER; b += 2) {
      /* signs of basis functions and of Bessel functions compensate */
      m[a][b] += outerTail;
    }
  }
  const int count = isOdd ? size - 1 : size;
  for (int a = ORDER; a < count; a++) {
    for (int b = a; b < count; b++) {
      m[a][b] += innerTail;
    }
  }
  if (isOdd) {
    m[0][0] += 4.0 * innerTail;
    for (int b = ORDER; b < count; b++) {
      m[0][b] -= 2.0 * innerTail;
    }
  }

  /* eliminate all but the first unknown (matrix is positive definite) */
  for (int k = count - 1; k > 0; k--) {
    for (int a = 0; a < k; a++) {
      const double factor = m[a][k] / m[k][k];
      for (int b = a; b < k; b++) {
        m[a][b] -= factor * m[b][k];
      }
    }
  }
  return m[0][0];
}

/*
 * calcModes() - impedance and effective dielectric constant of both modes
 */
bool c_coplanar::calcModes(double width, double space, Mode& e, Mode& o) {
  if (!(width > 0.0) || !(space > 0.0) || !(g > 0.0) || !(h > 0.0) ||
      !(er > 0.0)) {
    return false;
  }
  for (Mode* mode : {&e, &o}) {
    const bool isOdd = mode == &o;
    const double c0  = capacitance(width, space, 1.0, isOdd);
    const double c   = capacitance(width, space, er, isOdd);
    if (!(c0 > 0.0) || !(c > 0.0)) {
      return false;
    }
    mode->er_eff = c / c0;
    mode->z0     = ZF0 / sqrt(c * c0);
  }
  return true;
}

/*
 * edgeResistance() - resistance per length of one strip including its share
 * of the ground planes, divided by the surface resistance
 *
 * The field of the line without substrate and without bottom metal is known
 * exactly. It has a singularity at each edge. So the integral is taken up to
 * the distance according to:
 *   L. Lewin, "A Method of Avoiding the Edge Current Divergence in
 *   Perturbation Loss Calculations", IEEE Transactions on Microwave Theory
 *   and Techniques, vol. 32, no. 7, pp. 717-719, July 1984.
 */
double c_coplanar::edgeResistance(bool isOdd) {
  const double edge = std::max(t, 2.0 * skindepth) / (4.0 * pi * exp(pi));
  /* positions of the edges */
  const double x[] = {0.5 * s, 0.5 * s + w, 0.5 * s + w + g};
  if (w <= 2.0 * edge) {
    return 0.0;
  }

  /* total current on both sides of the strip */
  const int points = 200;
  double current   = 0.0;
  for (int i = 0; i < points; i++) {
    const double u =
        0.5 * (x[0] + x[1]) - 0.5 * w * cos(pi * (i + 0.5) / points);
    current += (isOdd ? 1.0 : u) /
               sqrt((u + x[0]) * (u + x[1]) * (x[2] * x[2] - u * u));
  }
  current *= 2.0 * pi / points;

  /* integral of squared current density, partial fractions */
  double sum = 0.0;
  for (int i = 0; i < 3; i++) {
    double r = isOdd ? 1.0 : x[i] * x[i];
    for (int k = 0; k < 3; k++) {
      if (k != i) {
        r /= x[i] * x[i] - x[k] * x[k];
      }
    }
    auto integral = [&](double u) {
      return log(fabs((u - x[i]) / (u + x[i]))) / (2.0 * x[i]);
    };
    sum += r * (integral(x[1] - edge) - integral(x[0] + edge));
    sum -= r * integral(x[2] + edge);
  }
  return 2.0 * fabs(sum) / (current * current);
}

/*
 * calcLosses() - losses of both modes
 */
void c_coplanar::calcLosses() {
  const double rs = 1.0 / (sigma * skindepth);
  const double de = 1e-3 * er;
  for (Mode* mode : {&even, &odd}) {
    const bool isOdd   = mode == &odd;
    mode->alpha_c      = 0.5 * rs * edgeResistance(isOdd) / mode->z0;
    const double c0    = capacitance(w, s, 1.0, isOdd);
    const double slope = (capacitance(w, s, er + de, isOdd) -
                          capacitance(w, s, er - de, isOdd)) /
                         (2.0 * de * c0);
    mode->alpha_d = pi * f / C0 * tand * er * slope / sqrt(mode->er_eff);
  }
}
