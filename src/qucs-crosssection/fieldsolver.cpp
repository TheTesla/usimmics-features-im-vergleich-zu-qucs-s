/*
 * fieldsolver.cpp - electrostatic field solver for line cross sections
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "fieldsolver.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <map>

static const double PI  = 3.14159265358979323846;
static const double C0  = 299792458.0;
static const double MU0 = 4e-7 * PI;
static const double E0  = 1.0 / (MU0 * C0 * C0);

static const int MaxPanels = 1500;

void FieldSolver::createPolygons() {
  polygons.clear();
  for (const Shape& s : shapes) {
    std::vector<Point> p;
    if (s.ellipse) {
      // Increase the size a bit to get the same area.
      const int n    = 64;
      const double k = 0.5 * sqrt(2.0 * PI / n / sin(2.0 * PI / n));
      for (int i = 0; i < n; i++) {
        const double angle = 2.0 * PI * (i + 0.5) / n;
        p.push_back({s.x + k * s.bottom * cos(angle),
                     s.y + 0.5 * s.height + k * s.height * sin(angle)});
      }
    } else {
      p.push_back({s.x - 0.5 * s.bottom, s.y});
      if (s.bottom > 0.0) {
        p.push_back({s.x + 0.5 * s.bottom, s.y});
      }
      p.push_back({s.x + 0.5 * s.top, s.y + s.height});
      if (s.top > 0.0) {
        p.push_back({s.x - 0.5 * s.top, s.y + s.height});
      }
    }
    polygons.push_back(p);
  }
}

// Returns the uppermost shape at this position or -1.
int FieldSolver::shapeAt(Point p) const {
  for (int i = static_cast<int>(polygons.size()) - 1; i >= 0; i--) {
    const std::vector<Point>& q = polygons[i];
    bool inside                 = false;
    for (size_t k = 0, m = q.size() - 1; k < q.size(); m = k++) {
      if ((q[k].y > p.y) != (q[m].y > p.y) &&
          p.x <
              (q[m].x - q[k].x) * (p.y - q[k].y) / (q[m].y - q[k].y) + q[k].x) {
        inside = !inside;
      }
    }
    if (inside) {
      return i;
    }
  }
  return -1;
}

// Returns the number of the conductor or -1.
int FieldSolver::conductorOf(int shape) const {
  if (shape < 0) {
    return -1;
  }
  switch (shapes[shape].material) {
  case Dielectric:
    break;
  case Ground:
    return 0;
  case Signal1:
    return 1;
  case Signal2:
    return 2;
  }
  return -1;
}

// Creates all boundaries, they don't intersect each other afterwards.
FieldSolver::Error FieldSolver::createSegments() {
  segments.clear();
  std::vector<std::pair<Point, Point>> edges;
  double size = 0.0;
  for (const std::vector<Point>& p : polygons) {
    for (size_t k = 0, m = p.size() - 1; k < p.size(); m = k++) {
      edges.push_back({p[m], p[k]});
      size = std::max(
          size, hypot(p[k].x - polygons[0][0].x, p[k].y - polygons[0][0].y));
    }
  }
  const double tolerance = 1e-8 * size;

  std::map<std::vector<long long>, bool> known;
  for (const auto& e : edges) {
    const Point a       = e.first;
    const double dx     = e.second.x - a.x;
    const double dy     = e.second.y - a.y;
    const double length = hypot(dx, dy);
    if (length < tolerance) {
      continue;
    }

    // positions where other edges touch this one
    std::vector<double> cuts = {0.0, 1.0};
    for (const auto& f : edges) {
      for (const Point& q : {f.first, f.second}) {
        const double t =
            ((q.x - a.x) * dx + (q.y - a.y) * dy) / length / length;
        const double distance = ((q.x - a.x) * dy - (q.y - a.y) * dx) / length;
        if (t > 0.0 && t < 1.0 && fabs(distance) < tolerance) {
          cuts.push_back(t);
        }
      }
      const double ex  = f.second.x - f.first.x;
      const double ey  = f.second.y - f.first.y;
      const double det = dx * ey - dy * ex;
      if (fabs(det) > 1e-12 * length * hypot(ex, ey)) {
        const double qx = f.first.x - a.x;
        const double qy = f.first.y - a.y;
        const double t  = (qx * ey - qy * ex) / det;
        const double u  = (qx * dy - qy * dx) / det;
        if (t > 0.0 && t < 1.0 && u > 0.0 && u < 1.0) {
          cuts.push_back(t);
        }
      }
    }
    std::sort(cuts.begin(), cuts.end());

    double last = 0.0;
    for (double t : cuts) {
      if ((t - last) * length < 3.0 * tolerance) {
        continue;
      }
      Segment s;
      s.a                = {a.x + last * dx, a.y + last * dy};
      s.b                = {a.x + t * dx, a.y + t * dy};
      last               = t;
      const Point middle = {0.5 * (s.a.x + s.b.x), 0.5 * (s.a.y + s.b.y)};

      // coincident edges are used once only
      const double grid                = 4.0 * tolerance;
      const std::vector<long long> key = {llround(middle.x / grid),
                                          llround(middle.y / grid)};
      bool found                       = false;
      for (long long i = -1; i <= 1; i++) {
        for (long long k = -1; k <= 1; k++) {
          found = found || known.count({key[0] + i, key[1] + k}) > 0;
        }
      }
      if (found) {
        continue;
      }
      known[key] = true;

      const double nx = -dy / length * 2.0 * tolerance;
      const double ny = dx / length * 2.0 * tolerance;
      s.left          = shapeAt({middle.x + nx, middle.y + ny});
      s.right         = shapeAt({middle.x - nx, middle.y - ny});

      const int c1 = conductorOf(s.left);
      const int c2 = conductorOf(s.right);
      if (c1 >= 0 && c2 >= 0) {
        if (c1 != c2) {
          return ShortCircuit;
        }
        continue;
      }
      s.conductor = std::max(c1, c2);
      if (s.conductor < 0) {
        const Shape air = {Dielectric, false, 0, 0, 0, 0, 0, 1.0, 0.0};
        const Shape& l  = s.left < 0 ? air : shapes[s.left];
        const Shape& r  = s.right < 0 ? air : shapes[s.right];
        if (l.er == r.er && l.tand == r.tand) {
          continue;
        }
      }
      segments.push_back(s);
    }
  }
  findCorners(10.0 * tolerance);
  for (Segment& s : segments) {
    s.pa = s.conductor < 0 ? 0.0 : exponent(s.a, 10.0 * tolerance);
    s.pb = s.conductor < 0 ? 0.0 : exponent(s.b, 10.0 * tolerance);
  }
  return NoError;
}

// Searches all points where the field may become infinite.
void FieldSolver::findCorners(double tolerance) {
  corners.clear();
  cornerSizes.clear();
  for (const Segment& s : segments) {
    for (const Point& p : {s.a, s.b}) {
      int count   = 0;
      bool smooth = true;
      double size = 1e300;
      for (const Segment& q : segments) {
        const bool first = hypot(q.a.x - p.x, q.a.y - p.y) < tolerance;
        if (!first && hypot(q.b.x - p.x, q.b.y - p.y) >= tolerance) {
          continue;
        }
        count++;
        const double length = hypot(q.b.x - q.a.x, q.b.y - q.a.y);
        size                = std::min(size, length);
        const double angle  = ((q.b.x - q.a.x) * (s.b.x - s.a.x) +
                              (q.b.y - q.a.y) * (s.b.y - s.a.y)) /
                             length / hypot(s.b.x - s.a.x, s.b.y - s.a.y);
        smooth = smooth && fabs(angle) > 0.97 && q.conductor == s.conductor;
      }
      if (smooth && count == 2) {
        continue;
      }
      bool found = false;
      for (const Point& q : corners) {
        found = found || hypot(q.x - p.x, q.y - p.y) < tolerance;
      }
      if (!found) {
        corners.push_back(p);
        cornerSizes.push_back(size);
      }
    }
  }
}

// At the edge of a conductor with the inner angle b, the charge density is
// proportional to r^-p with p = 1 - pi / (2*pi - b). Returns p.
double FieldSolver::exponent(Point p, double tolerance) const {
  std::vector<Point> directions;
  int conductor = -1;
  for (const Segment& s : segments) {
    const bool first = hypot(s.a.x - p.x, s.a.y - p.y) < tolerance;
    if (s.conductor < 0 ||
        (!first && hypot(s.b.x - p.x, s.b.y - p.y) >= tolerance)) {
      continue;
    }
    const Point& q = first ? s.b : s.a;
    const double d = hypot(q.x - p.x, q.y - p.y);
    directions.push_back({(q.x - p.x) / d, (q.y - p.y) / d});
    conductor = s.conductor;
  }
  if (directions.size() != 2) {
    return 0.0;
  }
  const Point& u = directions[0];
  const Point& v = directions[1];
  const double angle =
      acos(std::max(-1.0, std::min(1.0, u.x * v.x + u.y * v.y)));
  const double step  = 3.0 * tolerance;
  const Point inside = {p.x + step * (u.x + v.x), p.y + step * (u.y + v.y)};
  if (angle > 0.9 * PI || conductorOf(shapeAt(inside)) != conductor) {
    return 0.0; // smooth or an inner corner
  }
  return 1.0 - PI / (2.0 * PI - angle);
}

// Returns the ratio of the mean of the squared charge density and the square of
// its mean between the distances r1 and r2 from an edge.
static double squareFactor(double p, double r1, double r2) {
  auto mean = [&](double e) {
    return (pow(r2, 1.0 - e) - pow(r1, 1.0 - e)) / ((1.0 - e) * (r2 - r1));
  };
  return p > 0.0 ? mean(2.0 * p) / (mean(p) * mean(p)) : 1.0;
}

// Returns the distance between a point and a line.
double FieldSolver::distance(Point p, Point a, Point b) {
  const double dx = b.x - a.x;
  const double dy = b.y - a.y;
  const double t  = ((p.x - a.x) * dx + (p.y - a.y) * dy) / (dx * dx + dy * dy);
  const double u  = std::min(1.0, std::max(0.0, t));
  return hypot(p.x - a.x - u * dx, p.y - a.y - u * dy);
}

// Returns the distance between two lines that don't cross each other.
double FieldSolver::gap(Point a, Point b, Point c, Point d) {
  return std::min({distance(a, c, d), distance(b, c, d), distance(c, a, b),
                   distance(d, a, b)});
}

// Divides a boundary until the parts are small compared to the distance to
// corners and to other boundaries.
bool FieldSolver::divide(const Segment& segment, Point a, Point b, int depth) {
  const Point middle  = {0.5 * (a.x + b.x), 0.5 * (a.y + b.y)};
  const double length = hypot(b.x - a.x, b.y - a.y);
  bool fine           = depth > 1;
  double smallest     = 0.0;
  for (size_t i = 0; i < corners.size(); i++) {
    const double d = hypot(corners[i].x - middle.x, corners[i].y - middle.y);
    if (length < 5e-3 * cornerSizes[i] && d < length) {
      smallest = length;
    }
    if (length > 0.6 * d) {
      fine = false;
    }
  }
  // The charges on both sides of the same conductor don't influence each other
  // much. The factor must be above two for neighbors in one line.
  const Point& e = segment.a;
  const Point& f = segment.b;
  for (const Segment& s : segments) {
    if (!fine) {
      break;
    }
    if (&s == &segment ||
        (s.conductor >= 0 && s.conductor == segment.conductor)) {
      continue;
    }
    const double near = 1e-6 * hypot(f.x - e.x, f.y - e.y);
    if (gap(e, f, s.a, s.b) > near) {
      const bool metal = s.conductor >= 0 || segment.conductor >= 0;
      fine             = length < (metal ? 0.8 : 5.0) * gap(a, b, s.a, s.b);
    } else {
      fine = length < 2.5 * distance(middle, s.a, s.b);
    }
  }
  if (fine || smallest > 0.0 || depth > 24) {
    const double size =
        hypot(segment.b.x - segment.a.x, segment.b.y - segment.a.y);
    const double r = hypot(a.x - segment.a.x, a.y - segment.a.y) / size;
    const double q = std::min(1.0, r + length / size);
    panels.push_back({a, b, segment.conductor, segment.left, segment.right,
                      r + q < 1.0
                          ? squareFactor(segment.pa, r, q)
                          : squareFactor(segment.pb, 1.0 - q, 1.0 - r)});
    return panels.size() < MaxPanels;
  }
  return divide(segment, a, middle, depth + 1) &&
         divide(segment, middle, b, depth + 1);
}

static double epsilon(double er, double, double) {
  return er;
}
static std::complex<double> epsilon(double er, double tand,
                                    std::complex<double>) {
  return std::complex<double>(er, -er * tand);
}

/*
 * Boundary element method, the unknowns are the total charges (free ones and
 * the ones of the polarization) divided by the permittivity of free space:
 *   C. Wei, R. F. Harrington, J. R. Mautz, T. K. Sarkar, "Multiconductor
 *   Transmission Lines in Multilayered Dielectric Media", IEEE Transactions on
 *   Microwave Theory and Techniques, vol. 32, no. 4, pp. 439-450, April 1984.
 */
template <typename T>
bool FieldSolver::solve(bool air, std::vector<std::vector<T>>& charges,
                        T (&capacitance)[2][2]) const {
  std::vector<const Panel*> used;
  for (const Panel& p : panels) {
    if (!air || p.conductor >= 0) {
      used.push_back(&p);
    }
  }
  auto permittivity = [&](int shape) {
    if (air || shape < 0) {
      return T(1.0);
    }
    return epsilon(shapes[shape].er, shapes[shape].tand, T());
  };

  const int n          = static_cast<int>(used.size()) + 1;
  const int excitation = static_cast<int>(charges.size());
  const int columns    = n + excitation;
  std::vector<T> m(static_cast<size_t>(n) * columns, T(0.0));

  for (int i = 0; i < n - 1; i++) {
    const Panel& p  = *used[i];
    const double x  = 0.5 * (p.a.x + p.b.x);
    const double y  = 0.5 * (p.a.y + p.b.y);
    const double lp = hypot(p.b.x - p.a.x, p.b.y - p.a.y);
    // normal vector points to the left
    const double nx = -(p.b.y - p.a.y) / lp;
    const double ny = (p.b.x - p.a.x) / lp;
    const T left    = permittivity(p.left);
    const T right   = permittivity(p.right);
    T* row          = &m[static_cast<size_t>(i) * columns];
    for (int k = 0; k < n - 1; k++) {
      const Panel& q  = *used[k];
      const double lq = hypot(q.b.x - q.a.x, q.b.y - q.a.y);
      const double ux = (q.b.x - q.a.x) / lq;
      const double uy = (q.b.y - q.a.y) / lq;
      // coordinates of observation point relative to the source
      const double u     = (x - q.a.x) * ux + (y - q.a.y) * uy;
      const double v     = i == k ? 0.0 : -(x - q.a.x) * uy + (y - q.a.y) * ux;
      const double t1    = -u;
      const double t2    = lq - u;
      const double r1    = log(t1 * t1 + v * v);
      const double r2    = log(t2 * t2 + v * v);
      const double angle = v == 0.0 ? 0.0 : atan(t2 / v) - atan(t1 / v);
      if (p.conductor >= 0) {
        row[k] = -(0.5 * (t2 * r2 - t1 * r1) - lq + v * angle) / (2.0 * PI);
      } else if (i == k) {
        row[k] = 0.5 * (left + right);
      } else {
        const double eu = -0.5 * (r2 - r1) / (2.0 * PI);
        const double ev = angle / (2.0 * PI);
        row[k]          = (left - right) *
                 (eu * (ux * nx + uy * ny) + ev * (-uy * nx + ux * ny));
      }
    }
    if (p.conductor >= 0) {
      row[n - 1] = T(1.0); // reference potential
      for (int e = 0; e < excitation; e++) {
        row[n + e] = T(p.conductor == e + 1 ? 1.0 : 0.0);
      }
    }
  }
  // total charge must be zero
  for (int k = 0; k < n - 1; k++) {
    const Panel& q = *used[k];
    m[static_cast<size_t>(n - 1) * columns + k] =
        T(hypot(q.b.x - q.a.x, q.b.y - q.a.y));
  }

  // Gaussian elimination
  for (int i = 0; i < n; i++) {
    int pivot = i;
    for (int k = i + 1; k < n; k++) {
      if (std::abs(m[static_cast<size_t>(k) * columns + i]) >
          std::abs(m[static_cast<size_t>(pivot) * columns + i])) {
        pivot = k;
      }
    }
    T* a = &m[static_cast<size_t>(i) * columns];
    if (pivot != i) {
      std::swap_ranges(a, a + columns,
                       &m[static_cast<size_t>(pivot) * columns]);
    }
    if (std::abs(a[i]) == 0.0) {
      return false;
    }
    const T inverse = 1.0 / a[i];
    for (int k = i + 1; k < n; k++) {
      T* b      = &m[static_cast<size_t>(k) * columns];
      const T f = b[i] * inverse;
      if (f != T(0.0)) {
        for (int j = i + 1; j < columns; j++) {
          b[j] -= f * a[j];
        }
      }
    }
  }
  for (int e = 0; e < excitation; e++) {
    std::vector<T> q(n);
    for (int i = n - 1; i >= 0; i--) {
      const T* a = &m[static_cast<size_t>(i) * columns];
      T sum      = a[n + e];
      for (int k = i + 1; k < n; k++) {
        sum -= a[k] * q[k];
      }
      q[i] = sum / a[i];
    }
    // free charges
    for (int i = 0; i < n - 1; i++) {
      const Panel& p = *used[i];
      if (p.conductor > 0 && p.conductor <= excitation) {
        const int outside = conductorOf(p.left) >= 0 ? p.right : p.left;
        capacitance[p.conductor - 1][e] += E0 * permittivity(outside) * q[i] *
                                           hypot(p.b.x - p.a.x, p.b.y - p.a.y);
      }
    }
    charges[e] = q;
  }
  return true;
}

FieldSolver::Error FieldSolver::calculate(double frequency,
                                          double resistivity) {
  bool used[3] = {false, false, false};
  bool lossy   = false;
  for (size_t i = 0; i < shapes.size(); i++) {
    if (conductorOf(i) >= 0) {
      used[conductorOf(i)] = true;
    }
    lossy = lossy || (shapes[i].material == Dielectric && shapes[i].tand > 0.0);
  }
  if (!used[1]) {
    return NoSignal;
  }
  if (!used[0] && !used[2]) {
    return NoReference;
  }
  // Without ground, the second conductor is the return path.
  lineCount = used[0] && used[2] ? 2 : 1;

  createPolygons();
  const Error error = createSegments();
  if (error != NoError) {
    return error;
  }
  panels.clear();
  for (const Segment& s : segments) {
    if (!divide(s, s.a, s.b, 0)) {
      return TooComplex;
    }
  }

  typedef std::complex<double> Complex;
  std::vector<std::vector<double>> q0(lineCount), q1(lineCount);
  double c0[2][2]  = {{0, 0}, {0, 0}};
  double cr[2][2]  = {{0, 0}, {0, 0}};
  Complex cc[2][2] = {{0, 0}, {0, 0}};
  if (!solve(true, q0, c0)) {
    return Failed;
  }
  if (lossy) {
    std::vector<std::vector<Complex>> q(lineCount);
    if (!solve(false, q, cc)) {
      return Failed;
    }
  } else {
    if (!solve(false, q1, cr)) {
      return Failed;
    }
    for (int i = 0; i < 2; i++) {
      for (int k = 0; k < 2; k++) {
        cc[i][k] = cr[i][k];
      }
    }
  }

  for (int i = 0; i < 2; i++) {
    for (int k = 0; k < 2; k++) {
      c[i][k] = cc[i][k].real();
      l[i][k] = 0.0;
    }
  }
  const double k = 1.0 / (C0 * C0);
  if (lineCount == 1) {
    l[0][0] = k / c0[0][0];
  } else {
    const double det = c0[0][0] * c0[1][1] - c0[0][1] * c0[1][0];
    l[0][0]          = k * c0[1][1] / det;
    l[1][1]          = k * c0[0][0] / det;
    l[0][1] = l[1][0] = -0.5 * k * (c0[0][1] + c0[1][0]) / det;
  }

  // ratio of losses and transported power, conductor surface resistance
  const double rs = sqrt(PI * frequency * MU0 * resistivity);
  auto getLine    = [&](double factor) {
    // factor = 0 for a single line, 1 for even mode and -1 for odd mode
    const double air   = c0[0][0] + factor * 0.5 * (c0[0][1] + c0[1][0]);
    const Complex real = cc[0][0] + factor * 0.5 * (cc[0][1] + cc[1][0]);
    Line line;
    line.er_eff  = real.real() / air;
    line.z0      = 1.0 / (C0 * sqrt(real.real() * air));
    line.alpha_d = PI * frequency / C0 * sqrt(line.er_eff) * fabs(real.imag()) /
                   real.real();
    double sum = 0.0;
    int i      = 0;
    for (const Panel& p : panels) {
      if (p.conductor >= 0) {
        const double q = q0[0][i] + (factor != 0.0 ? factor * q0[1][i] : 0.0);
        sum += p.shape * q * q * hypot(p.b.x - p.a.x, p.b.y - p.a.y);
        i++;
      }
    }
    sum *= E0 * E0 / (air * air);
    line.alpha_c = rs * sum / (2.0 * line.z0) / (factor != 0.0 ? 2.0 : 1.0);
    return line;
  };
  symmetry = lineCount == 2 && fabs(c[0][0] - c[1][1]) < 5e-3 * c[0][0] &&
             fabs(l[0][0] - l[1][1]) < 5e-3 * l[0][0];
  if (lineCount == 1) {
    single = getLine(0.0);
  } else {
    even = getLine(1.0);
    odd  = getLine(-1.0);
  }
  return NoError;
}
