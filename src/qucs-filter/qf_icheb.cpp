/*
 * qf_icheb.cpp - inverse Chebyshev filter
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <QString>

#include "qf_icheb.h"

#include <algorithm>
#include <cmath>
#include <complex>

namespace qf {

static const qf_float PI = std::acos(qf_float(-1));

icheb::icheb(int order, qf_float amin, qf_float fc, qf_float fs, qf_float imp,
             qf_float bw, qft type, bool is_tee)
    : filter(ICHEB, type, imp, fc, bw, is_tee), th_(0), valid_(false) {
  ord_ = order;
  if (order < 3 || (order & 1) == 0 || !(amin > 0) || !normalize(fs)) {
    return;
  }

  // The zero being next to the pass band should be placed in the middle. If
  // this leads to negative components, all other sequences are tried.
  const int m = (ord_ - 1) / 2;
  std::vector<int> sequence;
  for (int u = m; u > 0; u -= 2) {
    sequence.push_back(u);
  }
  for (int u = (m & 1) ? 2 : 1; u < m; u += 2) {
    sequence.push_back(u);
  }
  for (int i = 0; i < 1000 && !valid_; i++) {
    values(amin, sequence);
    valid_ = check(amin);
    std::next_permutation(sequence.begin(), sequence.end());
  }
  if (valid_) {
    synth();
  }
}

// Calculates the edges of the low-pass prototype.
bool icheb::normalize(qf_float fs) {
  if (!(fs > 0)) {
    return false;
  }
  switch (type_) {
  case LOWPASS:
    th_ = fc_ / fs;
    break;
  case HIGHPASS:
    th_ = fs / fc_;
    break;
  case BANDPASS:
    th_ = bw_ / std::abs(fs - (fc_ * fc_) / fs);
    break;
  case BANDSTOP: // bandwidth becomes distance of pass band edges
    th_ = bw_ / std::abs(fs - (fc_ * fc_) / fs);
    bw_ = std::abs(fs - (fc_ * fc_) / fs);
    break;
  }
  return th_ > 0 && th_ < 1;
}

// Divides by (x - root), the remainder is known to be zero.
static void divide(std::vector<qf_float>& p, qf_float root) {
  for (size_t i = p.size() - 1; i > 1; i--) {
    p[i - 1] += root * p[i];
  }
  p.erase(p.begin());
}

static qf_float eval(const std::vector<qf_float>& p, qf_float x) {
  qf_float y = 0;
  for (size_t i = p.size(); i > 0; i--) {
    y = y * x + p[i - 1];
  }
  return y;
}

// The stop band edge is at 1 rad/s:
//   |S21|^2 = 1 / (1 + 1/(c*T(1/w))^2),  T = Chebyshev polynomial
// The input admittance with open output is s*N(s^2)/D(s^2). The transmission
// zeros are extracted from it like described for Cauer filters by:
//   R. Saal, E. Ulbrich, "On the Design of Filters by Synthesis", IRE
//   Transactions on Circuit Theory, vol. 5, no. 4, pp. 284-327, Dec. 1958.
void icheb::values(qf_float amin, const std::vector<int>& sequence) {
  // The poles are the reciprocals of the ones of a Chebyshev filter.
  const qf_float n        = ord_;
  const qf_float ripple   = sqrt(pow(qf_float(10), amin / 10) - 1);
  const qf_float angle    = asinh(ripple * cosh(n * acosh(1 / th_))) / n;
  std::vector<qf_float> e = {1 / sinh(angle), 1}; // denominator of S21
  for (unsigned u = 1; u <= (ord_ - 1) / 2; u++) {
    const qf_float a = cos(u * PI / n);
    const qf_float c = 1 / (cosh(angle) * cosh(angle) - a * a);
    const qf_float b = 2 * a * sinh(angle) * c;
    e.insert(e.begin(), 2, 0);
    for (size_t i = 0; i + 1 < e.size(); i++) {
      e[i] += b * e[i + 1] + (i + 2 < e.size() ? c * e[i + 2] : 0);
    }
  }
  // The numerator of S11 is s^n.
  e.back() += 1;
  std::vector<qf_float> N, D;
  for (size_t i = 0; i < e.size(); i += 2) {
    D.push_back(e[i]);
    N.push_back(e[i + 1]);
  }

  proto_subsecs_.clear();
  for (int u : sequence) {
    const qf_float a = cos((2 * u - 1) * PI / (2 * n));
    const qf_float x = -1 / (a * a);

    // remove shunt capacitor to get a zero at the wanted frequency
    subsection shunt;
    shunt.wiring  = Wiring::SHUNT;
    shunt.content = Content::CAPA;
    shunt.capa_v  = eval(N, x) / eval(D, x);
    for (size_t i = 0; i < D.size(); i++) {
      N[i] -= shunt.capa_v * D[i];
    }
    divide(N, x);

    // remove series resonator
    subsection series;
    series.wiring  = Wiring::SERIES;
    series.content = Content::PARA_CAPA_INDUC;
    series.capa_v  = x * eval(N, x) / eval(D, x);
    series.indc_v  = -1 / (series.capa_v * x);
    for (size_t i = 0; i < N.size(); i++) {
      D[i + 1] -= N[i] / series.capa_v;
    }
    divide(D, x);

    proto_subsecs_.push_back(shunt);
    proto_subsecs_.push_back(series);
  }
  subsection last;
  last.wiring  = Wiring::SHUNT;
  last.content = Content::CAPA;
  last.capa_v  = N[0] / D[0];
  proto_subsecs_.push_back(last);

  // change reference frequency to pass band edge
  for (subsection& v : proto_subsecs_) {
    v.capa_v *= th_;
    v.indc_v *= th_;
  }
}

// Returns false, if a component is negative or if the calculation wasn't
// accurate enough.
bool icheb::check(qf_float amin) const {
  typedef std::complex<qf_float> complex;
  for (const subsection& v : proto_subsecs_) {
    if (!(v.capa_v > 0 && v.indc_v >= 0)) {
      return false;
    }
  }

  // Chebyshev polynomial, argument is stop band edge divided by frequency
  auto chebyshev = [this](qf_float x) {
    return x > 1 ? cosh(ord_ * acosh(x)) : cos(ord_ * acos(x));
  };
  for (qf_float w = 0.05; w < 3 / th_; w *= 1.05) {
    complex voltage = 1, current = 1; // starting at the output
    for (size_t i = proto_subsecs_.size(); i > 0; i--) {
      const subsection& v = proto_subsecs_[i - 1];
      const complex y(0, w * v.capa_v);
      if (v.wiring == Wiring::SHUNT) {
        current += y * voltage;
      } else {
        voltage += current / (y + complex(0, -1 / (w * v.indc_v)));
      }
    }
    const qf_float d = chebyshev(1 / th_) / chebyshev(1 / (w * th_));
    const qf_float wanted =
        1 / sqrt(1 + (pow(qf_float(10), amin / 10) - 1) * d * d);
    if (!(std::abs(2 / std::abs(voltage + current) - wanted) < 1e-4)) {
      return false;
    }
  }
  return true;
}

void icheb::synth() {
  for (subsection& v : proto_subsecs_) {
    switch (type_) {
    case LOWPASS:
      v.transform_lp(subsecs_, imp_, fc_);
      break;
    case HIGHPASS:
      v.transform_hp(subsecs_, imp_, fc_);
      break;
    case BANDPASS:
      v.transform_bp(subsecs_, imp_, fc_, bw_);
      break;
    case BANDSTOP:
      v.transform_bs(subsecs_, imp_, fc_, bw_);
      break;
    }
  }
  if (is_tee_) {
    for (subsection& v : subsecs_) {
      v.pi_tee_switch();
    }
  }
}

} // namespace qf
