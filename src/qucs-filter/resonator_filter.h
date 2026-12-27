/*
 * resonator_filter.h - band pass with coupled LC resonators
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef RESONATOR_FILTER_H
#define RESONATOR_FILTER_H

#include "filter.h"

// parallel LC resonators being coupled by capacitors
class Resonator_Filter : public Filter {
public:
  static QString* createSchematic(tFilter*);
};

#endif // RESONATOR_FILTER_H
