/***************************************************************************
                              eyediagram.cpp
                             ----------------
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

/*!
  \class EyeDiagram
  \brief The EyeDiagram class implements the eye diagram for digital signals
*/

#if HAVE_CONFIG_H
#include <config.h>
#endif

#include "eyediagram.h"

#include <QRegularExpression>

#include <algorithm>
#include <cmath>

namespace {

// Same rule as in RectDiagram: keep the sign of real numbers, use the
// magnitude of complex ones.
double realValue(const double* y) {
  return (std::fabs(y[1]) > 1e-250) ? std::hypot(y[0], y[1]) : y[0];
}

// Clips a line to the rectangle (0, 0)-(w, h), Liang-Barsky algorithm.
// Returns false if no part of the line is visible.
bool clipLine(QPointF& a, QPointF& b, double w, double h) {
  const double dx   = b.x() - a.x();
  const double dy   = b.y() - a.y();
  const double p[4] = {-dx, dx, -dy, dy};
  const double q[4] = {a.x(), w - a.x(), a.y(), h - a.y()};
  double first = 0.0, last = 1.0;

  for (int i = 0; i < 4; i++) {
    if (p[i] == 0.0) { // parallel to this border
      if (q[i] < 0.0) {
        return false;
      }
      continue;
    }
    const double r = q[i] / p[i];
    if (p[i] < 0.0) {
      first = std::max(first, r);
    } else {
      last = std::min(last, r);
    }
  }
  if (first > last) {
    return false;
  }

  const QPointF start = a;
  if (last < 1.0) {
    b = start + last * QPointF(dx, dy);
  }
  if (first > 0.0) {
    a = start + first * QPointF(dx, dy);
  }
  return true;
}

} // namespace

EyeDiagram::EyeDiagram(int _cx, int _cy) : RectDiagram(_cx, _cy) {
  Name         = "Eye";
  symbolPeriod = 0.0; // automatic
  timeOffset   = 0.0;
  period       = 0.5;
  startTime    = 0.0;
}

EyeDiagram::~EyeDiagram() {}

// ------------------------------------------------------------
// Also used to place markers, so any time is folded into the visible window.
void EyeDiagram::calcCoordinate(const double* xD, const double* yD,
                                const double* zD, float* px, float* py,
                                Axis const* pa) const {
  const double length = windowLength();
  const double left   = std::min(xAxis.low, xAxis.up);
  double x            = std::fmod(*xD - startTime - left, length);
  if (x < 0.0) {
    x += length;
  }
  x += left;
  RectDiagram::calcCoordinate(&x, yD, zD, px, py, pa);
}

// ------------------------------------------------------------
std::vector<double> EyeDiagram::findCrossings(const double* time,
                                              const double* values, int count) {
  std::vector<double> crossings;
  double low = INFINITY, high = -INFINITY;
  for (int i = 0; i < count; i++) {
    const double y = realValue(values + 2 * i);
    if (std::isfinite(y)) {
      low  = std::min(low, y);
      high = std::max(high, y);
    }
  }
  if (!(high > low)) {
    return crossings;
  }

  // The hysteresis avoids multiple crossings caused by noise or ringing.
  const double threshold  = 0.5 * (low + high);
  const double hysteresis = 0.1 * (high - low);

  int state        = 0; // -1: low, 1: high, 0: not known yet
  bool pending     = false;
  double candidate = 0.0;
  for (int i = 0; i < count; i++) {
    const double y = realValue(values + 2 * i) - threshold;
    if (i > 0) {
      const double yOld = realValue(values + 2 * (i - 1)) - threshold;
      if ((yOld < 0.0) != (y < 0.0)) {
        candidate = time[i - 1] + (time[i] - time[i - 1]) * yOld / (yOld - y);
        pending   = true;
      }
    }

    const int newState = (y > hysteresis) ? 1 : ((y < -hysteresis) ? -1 : 0);
    if (newState != 0 && newState != state) {
      if (state != 0 && pending) {
        crossings.push_back(candidate);
      }
      state   = newState;
      pending = false;
    }
  }
  return crossings;
}

// ------------------------------------------------------------
bool EyeDiagram::recoverClock(const std::vector<double>& crossings,
                              double& period, double& phase) {
  if (crossings.size() < 3) {
    return false;
  }

  std::vector<double> intervals;
  for (std::size_t i = 1; i < crossings.size(); i++) {
    intervals.push_back(crossings[i] - crossings[i - 1]);
  }

  // The shortest intervals are single symbols, average them to get a first
  // estimation.
  const double shortest = *std::min_element(intervals.begin(), intervals.end());
  if (!(shortest > 0.0)) {
    return false;
  }
  double sum = 0.0;
  int number = 0;
  for (double interval : intervals) {
    if (interval < 1.5 * shortest) {
      sum += interval;
      number++;
    }
  }
  double estimate = sum / number;

  // Number the crossings by symbols and perform a linear regression. Repeat
  // it, because a better period may change the numbering.
  for (int pass = 0; pass < 3; pass++) {
    std::vector<double> index(1, 0.0);
    for (double interval : intervals) {
      index.push_back(index.back() +
                      std::max(1.0, std::round(interval / estimate)));
    }

    double meanIndex = 0.0, meanTime = 0.0;
    for (std::size_t i = 0; i < index.size(); i++) {
      meanIndex += index[i];
      meanTime += crossings[i] - crossings[0]; // keep the precision
    }
    meanIndex /= double(index.size());
    meanTime /= double(index.size());

    double covariance = 0.0, variance = 0.0;
    for (std::size_t i = 0; i < index.size(); i++) {
      const double d = index[i] - meanIndex;
      covariance += d * (crossings[i] - crossings[0] - meanTime);
      variance += d * d;
    }
    estimate = covariance / variance;
    phase    = crossings[0] + meanTime - estimate * meanIndex;
  }

  period = estimate;
  return std::isfinite(period) && period > 0.0;
}

// ------------------------------------------------------------
double EyeDiagram::recoverPhase(const std::vector<double>& crossings,
                                double period) {
  // Circular mean, because crossings scatter around the symbol border.
  double re = 0.0, im = 0.0;
  for (double t : crossings) {
    const double angle = 2.0 * M_PI * std::fmod(t, period) / period;
    re += std::cos(angle);
    im += std::sin(angle);
  }
  return std::atan2(im, re) / (2.0 * M_PI) * period;
}

// ------------------------------------------------------------
/*!
   Determines symbol period and start of the first window. The eyes are
   centred, i.e. the crossings lie at 0.5 and 1.5 symbol periods.
*/
void EyeDiagram::updateTimeBase(const Graph* g) {
  const DataX* pD = g->axis(0);
  const int count = pD->count;
  const std::vector<double> crossings =
      findCrossings(pD->Points, g->cPointsY, count);

  double phase = 0.0;
  if (symbolPeriod > 0.0) {
    period = symbolPeriod;
    if (!crossings.empty()) {
      phase = recoverPhase(crossings, period);
    } else {
      phase = pD->Points[0] + 0.5 * period;
    }
  } else if (!recoverClock(crossings, period, phase)) {
    // No clock found: show the whole waveform.
    period = 0.5 * (pD->Points[count - 1] - pD->Points[0]);
    if (!std::isfinite(period) || period <= 0.0) {
      period = 0.5;
    }
    phase = pD->Points[0] + 0.5 * period;
  }
  startTime = phase - 0.5 * period - timeOffset;
}

// ------------------------------------------------------------
void EyeDiagram::getAxisLimits(Graph* pg) {
  // The first graph with valid data defines the time base of all graphs in
  // order to preserve the delay between them.
  for (const Graph* g : std::as_const(Graphs)) {
    if (g->cPointsY && g->axis(0) && g->axis(0)->count > 0) {
      if (g == pg) {
        updateTimeBase(g);
      }
      break;
    }
  }

  Diagram::getAxisLimits(pg);
  if (pg->axis(0)) {
    xAxis.min = 0.0;
    xAxis.max = windowLength();
  }
}

// ------------------------------------------------------------
/*!
   Calculates the screen coordinates of all sections of the waveform. If the
   visible time range is longer than two symbol periods, the sections overlap.
*/
void EyeDiagram::calcData(Graph* g) {
  if (!g->cPointsY || g->numAxes() < 1) {
    return;
  }

  const int count      = g->axis(0)->count;
  const double* time   = g->axis(0)->Points;
  const double* values = g->cPointsY;
  const Axis* pa       = (g->yAxisNo == 0) ? &yAxis : &zAxis;
  const bool symbols   = g->Style >= GRAPHSTYLE_STAR;

  int Size = 2 * count * g->countY + 10;
  g->resizeScrPoints(Size);
  auto p     = g->begin();
  auto p_end = g->begin() + (Size - 9); // limit of buffer
  p->setStrokeEnd();
  ++p;

  const double length = windowLength();
  const double left   = std::min(xAxis.low, xAxis.up);
  const double right  = std::max(xAxis.low, xAxis.up);

  // A window without at least one sample makes no sense. It would only waste
  // time and memory if the user enters a much too small symbol period.
  const double firstWindow =
      count > 0 ? std::floor((time[0] - startTime - right) / length) : 0.0;
  const double lastWindow =
      count > 0 ? std::ceil((time[count - 1] - startTime - left) / length)
                : -1.0;
  const bool valid = lastWindow - firstWindow <= double(count) + 4.0;

  const auto toScreen = [&](int i, double shift) {
    const double x = time[i] - shift;
    float px, py;
    RectDiagram::calcCoordinate(&x, values + 2 * i, nullptr, &px, &py, pa);
    return QPointF(px, py);
  };
  const auto addPoint = [&](const QPointF& point, int i) {
    FIT_MEMORY_SIZE; // need to enlarge memory block ?
    p->setScr(float(point.x()), float(point.y()));
    p->setIndep(time[i]);
    ++p;
  };

  for (int branch = g->countY; branch > 0; branch--) {
    bool empty = true; // nothing drawn for this branch yet ?
    int start  = 0;    // first sample that may belong to the window

    for (double w = firstWindow; valid && w <= lastWindow; w += 1.0) {
      const double shift = startTime + w * length;
      while (start + 1 < count && time[start + 1] < shift + left) {
        start++;
      }

      if (symbols) {
        for (int i = start; i < count && time[i] <= shift + right; i++) {
          const QPointF point = toScreen(i, shift);
          if (insideDiagram(float(point.x()), float(point.y()))) {
            addPoint(point, i);
          }
        }
        continue;
      }

      bool penDown = false;
      for (int i = start; i + 1 < count && time[i] <= shift + right; i++) {
        QPointF a         = toScreen(i, shift);
        const QPointF end = toScreen(i + 1, shift);
        QPointF b         = end;
        if (!clipLine(a, b, x2, y2)) {
          penDown = false;
          continue;
        }
        if (!penDown) {
          if (!empty) {
            FIT_MEMORY_SIZE;
            p->setStrokeEnd();
            ++p;
          }
          addPoint(a, i);
          empty = false;
        }
        addPoint(b, i + 1);
        penDown = (b == end);
      }
    }

    FIT_MEMORY_SIZE;
    p->setBranchEnd();
    ++p;
    values += 2 * count;
  }
  p->setGraphEnd();
}

// ------------------------------------------------------------
void EyeDiagram::saveSettings(QString& s) const {
  s += QStringLiteral("  <eye period=\"%1\" offset=\"%2\"/>\n")
           .arg(symbolPeriod, 0, 'g', 12)
           .arg(timeOffset, 0, 'g', 12);
}

// ------------------------------------------------------------
bool EyeDiagram::loadSettings(const QString& s) {
  static const QRegularExpression rx(
      "^<eye period=\"([^\"]*)\" offset=\"([^\"]*)\"/>$");
  const QRegularExpressionMatch match = rx.match(s);
  if (!match.hasMatch()) {
    return false;
  }

  bool periodOk, offsetOk;
  const double newPeriod = match.captured(1).toDouble(&periodOk);
  const double newOffset = match.captured(2).toDouble(&offsetOk);
  if (!periodOk || !offsetOk || newPeriod < 0.0) {
    return false;
  }
  symbolPeriod = newPeriod;
  timeOffset   = newOffset;
  return true;
}

// ------------------------------------------------------------
Diagram* EyeDiagram::newOne() {
  return new EyeDiagram();
}

// ------------------------------------------------------------
Element* EyeDiagram::info(QString& Name, char*& BitmapFile, bool getNewOne) {
  Name       = QObject::tr("Eye Diagram");
  BitmapFile = (char*)"eye";

  if (getNewOne) {
    return new EyeDiagram();
  }
  return 0;
}
