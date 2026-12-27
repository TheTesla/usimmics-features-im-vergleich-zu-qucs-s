/*
 * qf_icheb.h - inverse Chebyshev filter
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef QF_ICHEB_H
#define QF_ICHEB_H

#include "qf_filter.h"

#include <vector>

namespace qf {

class icheb : public filter {
public:
  /* attenuation in dB at the pass band edge, order must be odd */
  icheb(int order, qf_float amin, qf_float fc, qf_float fs, qf_float imp,
        qf_float bw, qft type, bool is_tee);

  /* false, if the filter can't be realized */
  bool valid() const { return valid_; }

  virtual void synth();

private:
  qf_float th_; // pass band edge divided by stop band edge
  bool valid_;

  bool normalize(qf_float fs);
  void values(qf_float amin, const std::vector<int>& sequence);
  bool check(qf_float amin) const;
};

} // namespace qf

#endif // QF_ICHEB_H
