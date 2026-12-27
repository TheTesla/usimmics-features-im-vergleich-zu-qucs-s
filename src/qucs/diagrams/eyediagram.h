/***************************************************************************
                               eyediagram.h
                              --------------
    begin                : Sun Dec 27 2026
    copyright            : (C) 2026 by the Qucs-S team
 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#ifndef EYEDIAGRAM_H
#define EYEDIAGRAM_H

#include "rectdiagram.h"

#include <vector>

/*!
  \brief Overlays consecutive sections of a transient waveform.

  The x-axis spans two symbol periods. The symbol period is either given by
  the user or recovered from the threshold crossings of the first graph.
*/
class EyeDiagram : public RectDiagram {
public:
  EyeDiagram(int _cx = 0, int _cy = 0);
  ~EyeDiagram();

  Diagram* newOne() override;
  static Element* info(QString&, char*&, bool getNewOne = false);

  void calcCoordinate(const double*, const double*, const double*, float*,
                      float*, Axis const*) const override;
  void getAxisLimits(Graph*) override;

  /// Symbol period actually used for drawing
  double usedPeriod() const { return period; }

  double symbolPeriod; ///< user-defined symbol period, 0 means "automatic"
  double timeOffset;   ///< additional shift of the eye along the x-axis

  /// Times at which the waveform passes the middle between its extreme values
  static std::vector<double> findCrossings(const double* time,
                                           const double* values, int count);
  /// Fits an equidistant time grid to the crossings
  static bool recoverClock(const std::vector<double>& crossings, double& period,
                           double& phase);
  /// Mean position of the crossings within a symbol of known period
  static double recoverPhase(const std::vector<double>& crossings,
                             double period);

protected:
  void calcData(Graph*) override;
  void saveSettings(QString&) const override;
  bool loadSettings(const QString&) override;

private:
  void updateTimeBase(const Graph*);
  double windowLength() const { return 2.0 * period; }

  double period;    // symbol period in use
  double startTime; // time that is mapped to x = 0
};

#endif
