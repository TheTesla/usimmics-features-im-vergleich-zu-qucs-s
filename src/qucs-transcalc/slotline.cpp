/*
 * slotline.cpp - slotline class implementation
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
 * A slotline doesn't carry a TEM wave. Therefore, the propagation constant is
 * calculated with Galerkin's method in the spectral domain:
 *   T. Itoh, R. Mittra, "Dispersion Characteristics of Slot Lines",
 *   Electronics Letters, vol. 7, no. 13, pp. 364-365, July 1971.
 * The metal is assumed to be infinitely thin.
 */

#include <algorithm>
#include <cmath>

#include "slotline.h"
#include "transline.h"
#include "units.h"

static const double NEPER_TO_DB = 20.0 / log(10.0);
static const double E0          = 1.0 / (MU0 * C0 * C0);

slotline::slotline() : transline() {}

slotline::~slotline() {}

/*
 * getProperties() - get and assign all parameters
 */
void slotline::getProperties() {
  er    = getProperty("Er");
  mur   = getProperty("Mur");
  h     = getProperty("H", UNIT_LENGTH, LENGTH_M);
  t     = getProperty("T", UNIT_LENGTH, LENGTH_M);
  sigma = getProperty("Cond");
  tand  = getProperty("Tand");
  f     = getProperty("Freq", UNIT_FREQ, FREQ_HZ);
  s     = getProperty("S", UNIT_LENGTH, LENGTH_M);
  l     = getProperty("L", UNIT_LENGTH, LENGTH_M);
  Z0    = getProperty("Z0", UNIT_RES, RES_OHM);
  ang_l = getProperty("Ang_l", UNIT_ANG, ANG_RAD);

  skindepth = skin_depth();
}

/*
 * tanhc() - tanh(x)/x for x = sqrt(x2), also for negative x2
 */
static double tanhc(double x2) {
  if (fabs(x2) < 1e-8) {
    return 1.0 - x2 / 3.0;
  }
  const double x = sqrt(fabs(x2));
  return (x2 > 0.0 ? tanh(x) : tan(x)) / x;
}

/*
 * surfaceWave() - propagation constant of the TM0 surface wave of the
 * substrate being metallised on one side. A slot wave slower than this one
 * doesn't radiate.
 */
double slotline::surfaceWave(double eps) {
  const double k0 = 2.0 * pi * f / C0;
  double low      = k0;
  /* tangent has its first pole at pi/2 */
  double high     = k0 * sqrt(eps);
  const double kc = 0.5 * pi / h;
  if (high * high - k0 * k0 > kc * kc) {
    low = std::max(low, sqrt(high * high - kc * kc));
  }

  for (int i = 0; i < 100; i++) {
    const double beta = 0.5 * (low + high);
    const double g0   = sqrt(beta * beta - k0 * k0);
    const double g1   = beta * beta - eps * k0 * k0;
    if (eps * g0 + g1 * h * tanhc(g1 * h * h) < 0.0) {
      low = beta;
    } else {
      high = beta;
    }
  }
  return high;
}

/*
 * susceptance() - susceptance per length of the slot for a wave with
 * propagation constant beta, it is zero for a wave being able to propagate
 *
 * The transversal field in the slot is described by two, the longitudinal
 * field by one basis function. All of them fulfil the edge condition. Only the
 * first one contributes to the slot voltage, so the others can be eliminated.
 */
double slotline::susceptance(double beta, double eps, double width) {
  /* nodes and weights of the Gauss-Legendre integration */
  static const double node[]   = {-0.9061798459386640, -0.5384693101056831, 0.0,
                                  0.5384693101056831, 0.9061798459386640};
  static const double weight[] = {0.2369268850561891, 0.4786286704993665,
                                  0.5688888888888889, 0.4786286704993665,
                                  0.2369268850561891};

  const double w       = 2.0 * pi * f;
  const double k0      = w / C0;
  const double we      = w * E0;
  const double wm      = w * MU0;
  const double a       = 0.5 * width;
  const double g02     = beta * beta - k0 * k0;
  const double g12     = beta * beta - eps * k0 * k0;
  const double maxAlf  = std::max(60.0 * pi / a, 40.0 / h);
  const double maxStep = 0.5 * pi / a;

  double m00 = 0.0, m02 = 0.0, m22 = 0.0, m0z = 0.0, m2z = 0.0, mzz = 0.0;
  double step = 0.05 * std::min(sqrt(g02), std::min(1.0 / h, 1.0 / a));
  for (double start = 0.0; start < maxAlf;) {
    for (int i = 0; i < 5; i++) {
      const double alf  = start + 0.5 * step * (node[i] + 1.0);
      const double rho2 = alf * alf + beta * beta;
      const double g0   = sqrt(alf * alf + g02);
      const double g1   = alf * alf + g12;
      const double th   = h * tanhc(g1 * h * h);

      /* admittances of air above and of substrate with air below */
      const double tm0 = we / g0;
      const double te0 = -g0 / wm;
      const double ee  = eps * we;
      const double tm  = tm0 + ee * (tm0 + ee * th) / (ee + tm0 * g1 * th);
      const double te  = te0 + (te0 - g1 * th / wm) / (1.0 - wm * te0 * th);

      const double yxx = (alf * alf * tm + beta * beta * te) / rho2;
      const double yzz = (beta * beta * tm + alf * alf * te) / rho2;
      const double yxz = alf * beta * (tm - te) / rho2;

      const double z  = alf * a;
      const double b0 = jn(0, z);
      const double b2 = jn(2, z);
      const double bz = b2 / z;
      const double q  = 0.5 * step * weight[i] / pi;
      m00 += q * yxx * b0 * b0;
      m02 += q * yxx * b0 * b2;
      m22 += q * yxx * b2 * b2;
      m0z += q * yxz * b0 * bz;
      m2z += q * yxz * b2 * bz;
      mzz += q * yzz * bz * bz;
    }
    start += step;
    step = std::min(1.3 * step, maxStep);
    if (start + step > maxAlf && start < maxAlf) {
      step = maxAlf - start + 1e-9 * maxAlf;
    }
  }

  /* remaining part with asymptotic expression of the Bessel functions */
  const double tail =
      (we * (1.0 + eps) - 2.0 * beta * beta / wm) / (pi * pi * a * maxAlf);
  m00 += tail;
  m02 -= tail;
  m22 += tail;

  const double det = m22 * mzz - m2z * m2z;
  return m00 -
         (m02 * m02 * mzz - 2.0 * m02 * m0z * m2z + m0z * m0z * m22) / det;
}

/*
 * propagation() - find propagation constant of the slot wave, returns zero if
 * there isn't any
 */
double slotline::propagation(double eps, double width) {
  const double k0 = 2.0 * pi * f / C0;
  double low      = surfaceWave(eps) * (1.0 + 1e-9);
  double high     = k0 * sqrt(eps);

  if (!(susceptance(low, eps, width) > 0.0)) {
    return 0.0;
  }
  for (int i = 0; i < 45; i++) {
    const double beta = 0.5 * (low + high);
    if (susceptance(beta, eps, width) > 0.0) {
      low = beta;
    } else {
      high = beta;
    }
  }
  return 0.5 * (low + high);
}

/*
 * calculate() - effective dielectric constant and impedance of a slot
 *
 * A current source feeding an infinitely long line sees half of its
 * characteristic impedance. According to the residue theorem this is the
 * reciprocal derivative of the susceptance. The result is identical to the
 * power-voltage definition of the impedance.
 */
bool slotline::calculate(double width) {
  if (!(f > 0.0) || !(h > 0.0) || !(width > 0.0) || !(er > 1.0)) {
    return false;
  }
  const double k0   = 2.0 * pi * f / C0;
  const double beta = propagation(er, width);
  if (!(beta > 0.0)) {
    return false;
  }
  const double db = 1e-3 * std::min(beta - k0, k0 * sqrt(er) - beta);
  const double slope =
      (susceptance(beta + db, er, width) - susceptance(beta - db, er, width)) /
      (2.0 * db);
  Z0     = 2.0 / fabs(slope);
  er_eff = (beta / k0) * (beta / k0);
  return true;
}

/*
 * conductorLosses() - losses in dB/m
 *
 * The integral of the squared current density is singular at the edges of a
 * thin metal. So it is taken up to the distance according to:
 *   L. Lewin, "A Method of Avoiding the Edge Current Divergence in
 *   Perturbation Loss Calculations", IEEE Transactions on Microwave Theory
 *   and Techniques, vol. 32, no. 7, pp. 717-719, July 1984.
 */
double slotline::conductorLosses() {
  const double edge = std::max(t, 2.0 * skindepth) / (4.0 * pi * exp(pi));
  const double rs   = 1.0 / (sigma * skindepth);
  const double k    = sqrt(er_eff) / (pi * ZF0);
  return NEPER_TO_DB * 2.0 * rs * Z0 * k * k * log(1.0 + s / edge) / s;
}

/*
 * dielectricLosses() - losses in dB/m, first order perturbation
 */
double slotline::dielectricLosses() {
  const double de = 1e-3 * (er - 1.0);
  const double slope =
      (propagation(er + de, s) - propagation(er - de, s)) / (2.0 * de);
  return NEPER_TO_DB * er * tand * slope;
}

/*
 * analyze() - analysis function
 */
void slotline::analyze() {
  getProperties();

  if (!calculate(s)) {
    /* no bound wave */
    Z0     = 0.0;
    er_eff = 0.0;
  }
  /* electrical angle in radians */
  ang_l = 2.0 * pi * f / C0 * sqrt(er_eff) * l;

  setProperty("Z0", Z0, UNIT_RES, RES_OHM);
  setProperty("Ang_l", ang_l, UNIT_ANG, ANG_RAD);

  show_results();
}

/*
 * synthesize() - synthesis function
 *
 * The impedance increases with slot width.
 */
int slotline::synthesize() {
  getProperties();
  const double target = Z0;

  double low  = 1e-3 * h;
  double high = low;
  if (!(target > 0.0) || !calculate(low) || Z0 > target) {
    return -1;
  }
  while (Z0 < target) {
    low = high;
    high *= 2.0;
    if (!calculate(high)) {
      return -1;
    }
  }
  for (int i = 0; i < 30; i++) {
    s = sqrt(low * high);
    if (!calculate(s)) {
      return -1;
    }
    if (Z0 < target) {
      low = s;
    } else {
      high = s;
    }
  }

  setProperty("S", s, UNIT_LENGTH, LENGTH_M);
  /* calculate physical length */
  l = ang_l * C0 / (2.0 * pi * f * sqrt(er_eff));
  setProperty("L", l, UNIT_LENGTH, LENGTH_M);

  show_results();
  return 0;
}

/*
 * show_results() - show results
 */
void slotline::show_results() {
  const bool valid = er_eff > 0.0;
  setResult(0, er_eff, "");
  setResult(1, valid ? conductorLosses() * l : 0.0, "dB");
  setResult(2, valid ? dielectricLosses() * l : 0.0, "dB");
  setResult(3, convertProperty("T", skindepth, UNIT_LENGTH, LENGTH_M),
            getUnit("T"));
}
