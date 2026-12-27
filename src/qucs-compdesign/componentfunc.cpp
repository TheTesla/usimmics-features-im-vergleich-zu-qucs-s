/*
 * componentfunc.cpp - calculation of coils, capacitors and cavities
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "componentfunc.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace component {

static const double PI  = 3.14159265358979323846;
static const double C0  = 299792458.0;
static const double MU0 = 4e-7 * PI;
static const double E0  = 1.0 / (MU0 * C0 * C0);
static const double Z0  = MU0 * C0;

/*
 * Complete elliptic integrals of first and second kind, the argument is the
 * complementary modulus.
 */
static void elliptic(double kc, double& k, double& e) {
  double a = 1.0, b = kc, sum = 0.5 * (1.0 - kc * kc), power = 0.5;
  for (int i = 0; i < 30 && fabs(a - b) > 1e-16 * a; i++) {
    const double c = 0.5 * (a - b);
    const double d = sqrt(a * b);
    a              = 0.5 * (a + b);
    b              = d;
    power *= 2.0;
    sum += power * c * c;
  }
  k = 0.5 * PI / a;
  e = k * (1.0 - sum);
}

/*
 * Mutual inductance of two coaxial circular loops (J. C. Maxwell).
 */
static double loopMutual(double r1, double r2, double distance) {
  const double far  = hypot(r1 + r2, distance);
  const double near = hypot(r1 - r2, distance);
  double k, e;
  elliptic(near / far, k, e);
  const double m = 4.0 * r1 * r2 / (far * far);
  return MU0 * far * ((1.0 - 0.5 * m) * k - e);
}

/*
 * Inductance of a circular loop made of round wire with uniform current
 * density.
 */
static double loopSelf(double radius, double wireRadius) {
  return MU0 * radius * (log(8.0 * radius / wireRadius) - 1.75);
}

/*
 * Cylindrical single-layer coil: current sheet (L. Lorenz, H. Nagaoka) and
 * corrections for round wire according to:
 *   E. B. Rosa, "Calculation of the Self-Inductance of Single-Layer Coils",
 *   Bulletin of the Bureau of Standards, vol. 2, no. 2, pp. 161-187, 1906.
 */
double solenoidInductance(double turns, double diameter, double length,
                          double wire) {
  const double diagonal = hypot(diameter, length);
  const double k        = diameter / diagonal;
  const double kc       = length / diagonal;
  double ek, ee;
  elliptic(kc, ek, ee);
  const double sheet = MU0 * turns * turns * diameter * diameter /
                       (3.0 * length) *
                       (kc / (k * k) * (ek - ee) + ee / kc - k / kc);

  const double pitch = length / turns;
  const double form  = 1.25 - log(2.0 * pitch / wire);
  const double n     = turns;
  const double mutual =
      n > 1.0 ? log(2.0 * PI) - 1.5 - log(n) / (6.0 * n) - 0.33084236 / n -
                    1.0 / (120.0 * n * n * n) + 1.0 / (504.0 * pow(n, 5.0))
              : 0.0;
  return sheet - 0.5 * MU0 * diameter * turns * (form + mutual);
}

double solenoidWireLength(double turns, double diameter, double length) {
  return hypot(PI * diameter * turns, length);
}

/*
 * Self-capacitance of a coil in air with one end grounded:
 *   R. G. Medhurst, "H. F. Resistance and Self-Capacitance of Single-Layer
 *   Solenoids", Wireless Engineer, pp. 35-43 and 80-92, Feb./March 1947.
 */
double solenoidCapacitance(double diameter, double length) {
  return 1e-10 * (0.1126 * length + 0.08 * diameter +
                  0.27 * diameter * sqrt(diameter / length));
}

/*
 * Conical single-layer coil: sum of inductances of all pairs of turns
 */
double conicalInductance(int turns, double diameter1, double diameter2,
                         double length, double wire) {
  std::vector<double> radius(std::max(0, turns));
  for (int i = 0; i < turns; i++) {
    radius[i] = 0.5 * (diameter1 + (diameter2 - diameter1) * (i + 0.5) / turns);
  }
  double sum = 0.0;
  for (int i = 0; i < turns; i++) {
    sum += loopSelf(radius[i], 0.5 * wire);
    for (int k = 0; k < i; k++) {
      sum += 2.0 * loopMutual(radius[i], radius[k], (i - k) * length / turns);
    }
  }
  return sum;
}

double conicalWireLength(double turns, double diameter1, double diameter2,
                         double length) {
  return hypot(0.5 * PI * (diameter1 + diameter2) * turns,
               hypot(length, 0.5 * (diameter2 - diameter1)));
}

/*
 * Wide coil having a bundle of wires, whose cross section is assumed to be
 * circular. Each wire occupies a square, i.e. the filling factor is pi/4.
 */
double bundleInductance(double turns, double diameter, double wire) {
  const double radius = wire * sqrt(turns / PI);
  return turns * turns * loopSelf(0.5 * diameter, radius);
}

/*
 * Planar spiral, current sheet approximation:
 *   S. S. Mohan et al., "Simple Accurate Expressions for Planar Spiral
 *   Inductances", IEEE Journal of Solid-State Circuits, vol. 34, no. 10,
 *   pp. 1419-1424, Oct. 1999.
 */
double spiralInductance(double turns, double outer, double inner, bool square) {
  const double average = 0.5 * (outer + inner);
  const double fill    = (outer - inner) / (outer + inner);
  const double c[4]    = {square ? 1.27 : 1.00, square ? 2.07 : 2.46,
                       square ? 0.18 : 0.00, square ? 0.13 : 0.20};
  return 0.5 * MU0 * turns * turns * average * c[0] *
         (log(c[1] / fill) + c[2] * fill + c[3] * fill * fill);
}

double wireResistance(double length, double wire, double rho) {
  return 4.0 * rho * length / (PI * wire * wire);
}

/*
 * Resistance of a round wire including skin effect. The ratio of the Bessel
 * functions is calculated by a continued fraction.
 */
double wireResistance(double length, double wire, double rho,
                      double frequency) {
  const double radius = 0.5 * wire;
  const double delta  = sqrt(rho / (PI * frequency * MU0));
  const std::complex<double> z =
      std::complex<double>(1.0, 1.0) * radius / delta;

  /* I1(z)/I0(z) = z/2 / (1 + (z/2)^2/(1*2) / (1 + (z/2)^2/(2*3) / ... */
  const int last = 20 + static_cast<int>(3.0 * std::min(1e4, std::abs(z)));
  std::complex<double> ratio = 1.0;
  for (int n = last; n > 0; n--) {
    ratio = 1.0 + 0.25 * z * z / (n * (n + 1.0)) / ratio;
  }
  ratio = 0.5 * z / ratio;
  return wireResistance(length, wire, rho) * (0.5 * z / ratio).real();
}

/*
 * Static capacitance per length of a microstrip line:
 *   E. Hammerstad, O. Jensen, "Accurate Models for Microstrip Computer-Aided
 *   Design", IEEE MTT-S International Microwave Symposium Digest,
 *   pp. 407-409, 1980.
 */
static double microstripCapacitance(double width, double height,
                                    double thickness, double er) {
  auto impedance = [](double u) {
    const double f = 6.0 + (2.0 * PI - 6.0) * exp(-pow(30.666 / u, 0.7528));
    return Z0 / (2.0 * PI) * log(f / u + sqrt(1.0 + 4.0 / (u * u)));
  };
  auto effective = [](double u, double eps) {
    const double a =
        1.0 +
        log((pow(u, 4.0) + pow(u / 52.0, 2.0)) / (pow(u, 4.0) + 0.432)) / 49.0 +
        log(1.0 + pow(u / 18.1, 3.0)) / 18.7;
    const double b = 0.564 * pow((eps - 0.9) / (eps + 3.0), 0.053);
    return 0.5 * (eps + 1.0) + 0.5 * (eps - 1.0) * pow(1.0 + 10.0 / u, -a * b);
  };

  const double u = width / height;
  double u1 = u, ur = u;
  if (thickness > 0.0) {
    const double t  = thickness / height;
    const double ct = 1.0 / tanh(sqrt(6.517 * u));
    u1 += t / PI * log(1.0 + 4.0 * exp(1.0) / (t * ct * ct));
    ur += 0.5 * (u1 - u) * (1.0 + 1.0 / cosh(sqrt(er - 1.0)));
  }
  const double z = impedance(ur);
  return effective(ur, er) * impedance(u1) / (z * z * C0);
}

/*
 * Capacitor with a rectangular plate above a large ground plane. The fringing
 * field of each edge is taken from an infinitely long microstrip line, the
 * one of the corners is neglected.
 */
double plateCapacitance(double width, double length, double height,
                        double thickness, double er, bool fringing) {
  const double ideal = E0 * er * width * length / height;
  if (!fringing) {
    return ideal;
  }
  return length * microstripCapacitance(width, height, thickness, er) +
         width * microstripCapacitance(length, height, thickness, er) - ideal;
}

/*
 * Two strips side by side on a thick substrate (conformal mapping). The
 * fringing fields at the ends are regarded by an additional length, which was
 * fitted to results of the method of moments. The error is below 3% for a
 * length of more than half the strip width.
 */
double stripsCapacitance(double width, double length, double gap, double er) {
  const double k = gap / (gap + 2.0 * width);
  double k1, k2, e;
  elliptic(sqrt(1.0 - k * k), k1, e);
  elliptic(k, k2, e);
  const double end = 0.16 * pow(k, 0.12) * (gap + 2.0 * width);
  return 0.5 * (er + 1.0) * E0 * (length + 2.0 * end) * k2 / k1;
}

/*
 * Interdigital capacitor on a substrate with metal on the bottom:
 *   G. D. Alley, "Interdigital Capacitors and Their Application to
 *   Lumped-Element Microwave Integrated Circuits", IEEE Transactions on
 *   Microwave Theory and Techniques, vol. 18, no. 12, pp. 1028-1033,
 *   Dec. 1970.
 */
double interdigitalCapacitance(int fingers, double width, double length,
                               double gap, double height, double er) {
  const double k = pow(tan(0.25 * PI * width / (width + gap)), 2.0);
  double k1, k2, e;
  elliptic(sqrt(1.0 - k * k), k1, e);
  elliptic(k, k2, e);
  const double effective = microstripCapacitance(width, height, 0.0, er) /
                           microstripCapacitance(width, height, 0.0, 1.0);
  return 2.0 * E0 * effective * k1 / k2 * (fingers - 1) * length;
}

static void sortModes(std::vector<Resonance>& modes, int count) {
  std::stable_sort(modes.begin(), modes.end(),
                   [](const Resonance& a, const Resonance& b) {
                     return a.frequency < b.frequency * (1.0 - 1e-12);
                   });
  if (static_cast<int>(modes.size()) > count) {
    modes.resize(count);
  }
}

/*
 * Resonances of a box. The numbers are the half waves along a, b and c. A
 * mode with three non-zero numbers exists twice (TE and TM).
 */
std::vector<Resonance> rectangularCavity(double a, double b, double c,
                                         double er, int count) {
  std::vector<Resonance> modes;
  const double v = 0.5 * C0 / sqrt(er);
  /* a long side has more low frequency modes */
  const double longest = std::max(a, std::max(b, c));
  auto limit           = [&](double size) {
    return 1 + static_cast<int>(ceil((count + 1) * size / longest));
  };
  for (int m = 0; m <= limit(a); m++) {
    for (int n = 0; n <= limit(b); n++) {
      for (int p = 0; p <= limit(c); p++) {
        if ((m == 0) + (n == 0) + (p == 0) > 1) {
          continue;
        }
        const char* type = m && n && p ? "TE/TM" : (p ? "TE" : "TM");
        modes.push_back(
            {QStringLiteral("%1 %2,%3,%4").arg(type).arg(m).arg(n).arg(p),
             v * hypot(m / a, hypot(n / b, p / c))});
      }
    }
  }
  sortModes(modes, count);
  return modes;
}

/*
 * Resonances of a cylinder, numbers are: periods along the circumference,
 * radial number and half waves along the length
 */
std::vector<Resonance> cylindricalCavity(double diameter, double length,
                                         double er, int count) {
  /* zeros of the Bessel functions and of their derivatives */
  static const struct {
    const char* type;
    int m, n;
    double zero;
  } table[] = {{"TE", 1, 1, 1.841183781}, {"TM", 0, 1, 2.404825558},
               {"TE", 2, 1, 3.054236928}, {"TE", 0, 1, 3.831705970},
               {"TM", 1, 1, 3.831705970}, {"TE", 3, 1, 4.201188941},
               {"TM", 2, 1, 5.135622302}, {"TE", 4, 1, 5.317553126},
               {"TE", 1, 2, 5.331442774}, {"TM", 0, 2, 5.520078110},
               {"TM", 3, 1, 6.380161896}, {"TE", 5, 1, 6.415616376},
               {"TE", 2, 2, 6.706133194}, {"TE", 0, 2, 7.015586670},
               {"TM", 1, 2, 7.015586670}};

  std::vector<Resonance> modes;
  const double v = 0.5 * C0 / sqrt(er);
  for (const auto& t : table) {
    /* a TE mode needs at least one half wave along the length */
    for (int p = t.type[1] == 'E' ? 1 : 0; p <= count; p++) {
      modes.push_back(
          {QStringLiteral("%1 %2,%3,%4").arg(t.type).arg(t.m).arg(t.n).arg(p),
           v * hypot(2.0 * t.zero / (PI * diameter), p / length)});
    }
  }
  sortModes(modes, count);
  return modes;
}

/*
 * Unloaded quality factor of the lowest mode, conductor losses only. The
 * electric field of this mode is parallel to the shortest side.
 */
double rectangularCavityQ(double a, double b, double c, double er, double rho) {
  double x[] = {a, b, c};
  std::sort(x, x + 3);
  const double h  = x[0];
  const double w  = x[1];
  const double l  = x[2];
  const double k  = PI * hypot(1.0 / w, 1.0 / l);
  const double f  = k * C0 / (2.0 * PI * sqrt(er));
  const double rs = sqrt(PI * f * MU0 * rho);
  return pow(k * w * l, 3.0) * h * Z0 / sqrt(er) /
         (2.0 * PI * PI * rs *
          (2.0 * w * w * w * h + 2.0 * h * l * l * l + w * w * w * l +
           w * l * l * l));
}

} // namespace component
