/*
 * fieldsolver.h - electrostatic field solver for line cross sections
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef FIELDSOLVER_H
#define FIELDSOLVER_H

#include <vector>

/*
 * Calculates quasi-TEM transmission lines consisting of one or two signal
 * conductors and a ground. The space around them is unbounded. Each shape
 * covers the ones that were added before. All sizes are in meters.
 */
class FieldSolver {
public:
  enum Material { Dielectric, Ground, Signal1, Signal2 };
  enum Error {
    NoError,
    NoSignal,
    NoReference,
    ShortCircuit,
    TooComplex,
    Failed
  };

  struct Shape {
    Material material;
    bool ellipse;       /* trapezoid otherwise */
    double x, y;        /* middle of the lower side */
    double bottom, top; /* widths, an ellipse uses the first one */
    double height;
    double er, tand; /* dielectrics only */
  };

  struct Line {
    double z0;
    double er_eff;
    double alpha_c; /* conductor losses in Np/m */
    double alpha_d; /* dielectric losses in Np/m */
  };

  void addShape(const Shape& shape) { shapes.push_back(shape); }

  Error calculate(double frequency, double resistivity);

  /* number of signal conductors with ground */
  int lines() const { return lineCount; }
  /* is the difference between both lines negligible? */
  bool symmetrical() const { return symmetry; }

  /* single line, or even and odd mode of two equal lines */
  Line single, even, odd;
  /* capacitance and inductance per length */
  double c[2][2], l[2][2];

private:
  struct Point {
    double x, y;
  };
  struct Segment {
    Point a, b;
    int conductor;   /* -1 = boundary between dielectrics */
    int left, right; /* shapes, -1 = air */
    double pa, pb;   /* the charge rises with r^-p towards the ends */
  };
  struct Panel {
    Point a, b;
    int conductor;
    int left, right;
    double shape; /* mean of squared charge / square of mean charge */
  };

  std::vector<Shape> shapes;
  std::vector<std::vector<Point>> polygons;
  std::vector<Segment> segments;
  std::vector<Panel> panels;
  std::vector<Point> corners;
  std::vector<double> cornerSizes;
  int lineCount = 0;
  bool symmetry = false;

  static double distance(Point p, Point a, Point b);
  static double gap(Point a, Point b, Point c, Point d);
  void createPolygons();
  int shapeAt(Point p) const;
  int conductorOf(int shape) const;
  Error createSegments();
  void findCorners(double tolerance);
  double exponent(Point p, double tolerance) const;
  bool divide(const Segment& segment, Point a, Point b, int depth);
  template <typename T>
  bool solve(bool air, std::vector<std::vector<T>>& charges,
             T (&capacitance)[2][2]) const;
};

#endif // FIELDSOLVER_H
