/*
 * prototype.cpp - low-pass prototypes calculated from the poles
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "prototype.h"

#include <cmath>

namespace prototype {

typedef long double Real;
typedef std::complex<Real> Complex;
typedef std::vector<Real> Polynomial; // item i is the coefficient of s^i

/*
 * Characteristic function of the optimum filter and its derivative. The
 * argument is the square of the angular frequency.
 *   A. Papoulis, "Optimum Filters with Monotonic Response", Proceedings of the
 *   IRE, vol. 46, no. 3, pp. 606-609, March 1958.
 *   M. Fukada, "Optimum Filters of Even Orders with Monotonic Response", IRE
 *   Transactions on Circuit Theory, vol. 6, no. 3, pp. 277-281, Sept. 1959.
 */
static Complex integrand(int order, Complex t) {
  const bool odd = order & 1;
  const int last = (order - 1) / 2;
  Complex p0 = 1.0L, p1 = t, sum = 0.0L;
  for (int i = 0; i <= last; i++) { // p0 is the Legendre polynomial P_i
    if (odd || ((last - i) & 1) == 0) {
      sum += Real(2 * i + 1) * p0;
    }
    const Complex p2 =
        (Real(2 * i + 3) * t * p1 - Real(i + 1) * p0) / Real(i + 2);
    p0 = p1;
    p1 = p2;
  }
  const Real n = last + 1;
  return odd ? sum * sum / (2.0L * n * n)
             : (t + Real(1.0L)) * sum * sum / (n * (n + 1.0L));
}

static Complex characteristic(int order, Complex x, Complex& derivative) {
  // Gauss-Legendre integration is exact for polynomials
  const Real PI    = std::acos(-1.0L);
  const Complex dt = x; // half length of the path from -1 to 2x-1
  const int n      = order / 2 + 1;
  Complex sum      = 0.0L;
  for (int i = 0; i < n; i++) {
    Real z = std::cos(PI * (i + 0.75L) / (n + 0.5L)), slope = 1.0L;
    for (int k = 0; k < 10; k++) {
      Real p0 = 1.0L, p1 = z;
      for (int m = 2; m <= n; m++) {
        const Real p2 = ((2 * m - 1) * z * p1 - (m - 1) * p0) / m;
        p0            = p1;
        p1            = p2;
      }
      slope = n * (z * p1 - p0) / (z * z - 1.0L);
      z -= p1 / slope;
    }
    sum += 2.0L / ((1.0L - z * z) * slope * slope) *
           integrand(order, dt * (z + 1.0L) - Real(1.0L));
  }
  derivative = 2.0L * integrand(order, 2.0L * x - Real(1.0L));
  return sum * dt;
}

/*
 * Solves "characteristic + offset = 0" (method of Ehrlich and Aberth). The
 * first "zeros" solutions are known to be zero. The result contains the
 * solutions having a negative real part in the s-plane.
 */
static std::vector<Complex> solve(int order, Real offset, int zeros) {
  std::vector<Complex> x(order, Complex(0.0L));
  for (int i = zeros; i < order; i++) {
    x[i] = Complex(0.5L) + std::polar(0.8L, 0.4L + 6.2831853L * i / order);
  }
  for (int loop = 0; loop < 200; loop++) {
    Real change = 0.0L;
    for (int i = zeros; i < order; i++) {
      Complex derivative;
      const Complex value = characteristic(order, x[i], derivative) + offset;
      if (value == Complex(0.0L)) {
        continue;
      }
      Complex sum = derivative / value;
      for (int k = 0; k < order; k++) {
        if (k != i) {
          sum -= Real(1.0L) / (x[i] - x[k]);
        }
      }
      x[i] -= Real(1.0L) / sum;
      change =
          std::max(change, std::abs(sum) > 0 ? 1.0L / std::abs(sum) : 0.0L);
    }
    if (change < 1e-17L) {
      break;
    }
  }
  for (Complex& v : x) {
    v = -std::sqrt(-v); // x = -s^2
  }
  return x;
}

static Polynomial multiply(const std::vector<Complex>& roots) {
  std::vector<Complex> c(1, Complex(1.0L));
  for (const Complex& r : roots) {
    c.push_back(Complex(0.0L));
    for (size_t i = c.size() - 1; i > 0; i--) {
      c[i] = c[i - 1] - r * c[i];
    }
    c[0] *= -r;
  }
  Polynomial p;
  for (const Complex& v : c) {
    p.push_back(v.real());
  }
  return p;
}

/*
 * Continued fraction of a reactance function. "high" and "low" contain only
 * even or only odd powers, the degree of "high" is larger by one.
 */
static std::vector<double> ladder(Polynomial high, Polynomial low) {
  std::vector<double> values;
  for (size_t degree = high.size() - 1; degree > 0; degree--) {
    const Real g = high[degree] / low[degree - 1];
    values.push_back(static_cast<double>(g));
    for (size_t i = degree; i > 0; i--) {
      high[i] -= g * low[i - 1];
    }
    std::swap(high, low);
  }
  return values;
}

std::vector<std::complex<double>> legendrePoles(int order) {
  std::vector<std::complex<double>> poles;
  for (const Complex& p : solve(order, 1.0L, 0)) {
    poles.push_back(std::complex<double>(p));
  }
  return poles;
}

std::vector<double> legendreLadder(int order) {
  // denominator and numerator of the input reflection coefficient
  const Polynomial e = multiply(solve(order, 1.0L, 0));
  const Polynomial f = multiply(solve(order, 0.0L, order & 1 ? 1 : 2));

  Polynomial high(order + 1, 0.0L), low(order + 1, 0.0L);
  for (int i = 0; i <= order; i++) {
    if (((order - i) & 1) == 0) {
      high[i] = e[i] + f[i];
    } else {
      low[i] = e[i] - f[i];
    }
  }
  return ladder(high, low);
}

std::vector<double> singlyTerminated(const std::vector<Factor>& factors) {
  Polynomial d(1, 1.0L);
  for (const Factor& f : factors) {
    const size_t n = d.size();
    d.resize(n + (f.b == 0.0 ? 1 : 2), 0.0L);
    for (size_t i = d.size() - 1; i > 0; i--) {
      d[i] += f.a * d[i - 1] + (i > 1 ? f.b * d[i - 2] : 0.0L);
    }
  }
  const int order = static_cast<int>(d.size()) - 1;
  Polynomial high(order + 1, 0.0L), low(order + 1, 0.0L);
  for (int i = 0; i <= order; i++) {
    (((order - i) & 1) == 0 ? high : low)[i] = d[i];
  }
  // the calculation starts at the load
  const std::vector<double> values = ladder(high, low);
  return std::vector<double>(values.rbegin(), values.rend());
}

} // namespace prototype
