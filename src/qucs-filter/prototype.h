/*
 * prototype.h - low-pass prototypes calculated from the poles
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef PROTOTYPE_H
#define PROTOTYPE_H

#include <complex>
#include <vector>

namespace prototype {

const int MaxLegendreOrder = 15;

/* poles of the optimum filter, cut-off (3dB) is at 1 rad/s */
std::vector<std::complex<double>> legendrePoles(int order);

/* ladder values between two resistors of 1 ohm */
std::vector<double> legendreLadder(int order);

/*
 * Values of a ladder between an ideal voltage source and 1 ohm. The first one
 * is the series inductance at the source. Each item of "factors" stands for
 * 1 + a*s + b*s^2 in the denominator of the transfer function.
 */
struct Factor {
  double a, b;
};
std::vector<double> singlyTerminated(const std::vector<Factor>& factors);

} // namespace prototype

#endif // PROTOTYPE_H
