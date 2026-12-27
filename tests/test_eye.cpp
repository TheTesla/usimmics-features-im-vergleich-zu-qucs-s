#include "diagrams/diagramdialog.h"
#include "diagrams/diagrams.h"
#include "main.h"
#include "misc.h"
#include "module.h"
#include "qucs.h"
#include "schematic.h"
#include <QApplication>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QTabWidget>
#include <QTextStream>
#include <cstdio>
static int bad = 0;
static void ok(const char* n, bool b, double v = 0) {
  bad += !b;
  printf("%s %s (%g)\n", b ? "OK  " : "FAIL", n, v);
}
static void shot(Diagram& d, const QString& f) {
  QImage i(2 * 560, 2 * 420, QImage::Format_RGB32);
  i.fill(Qt::white);
  QPainter p(&i);
  p.scale(2, 2);
  p.setFont(QucsSettings.font);
  d.cx = 70;
  d.cy = 340;
  d.paint(&p);
  p.end();
  i.save(f);
}
static int pts(Graph* g) {
  int n = 0;
  for (auto& q : *g) {
    if (q.isGraphEnd()) {
      break;
    }
    n += q.isPt();
  }
  return n;
}
static int strokes(Graph* g) {
  int n = 0;
  for (auto& q : *g) {
    if (q.isGraphEnd()) {
      break;
    }
    n += q.isStrokeEnd();
  }
  return n;
}
int main(int c, char** v) {
  QApplication a(c, v);
  QString D                     = v[1];
  QucsSettings.font             = QFont("DejaVu Sans", 10);
  QucsSettings.DefaultSimulator = spicecompat::simQucsator;
  EyeDiagram e;
  e.x2     = 440;
  e.y2     = 300;
  auto* g  = new Graph(&e, "tran.v(out)");
  g->Color = Qt::blue;
  g->Thick = 0;
  e.Graphs.append(g);
  QElapsedTimer t;
  t.start();
  e.loadGraphData(D + "/eye.dat");
  printf("load %lld ms, %d samples\n", (long long)t.elapsed(),
         g->axis(0)->count);
  ok("period recovered", std::fabs(e.usedPeriod() - 0.4e-9) < 0.4e-9 * 2e-3,
     e.usedPeriod());
  ok("points drawn", pts(g) >= g->axis(0)->count, pts(g));
  printf("strokes %d\n", strokes(g));
  bool in = true;
  for (auto& q : *g) {
    if (q.isGraphEnd()) {
      break;
    }
    if (q.isPt() && !(q.getScrX() >= 0 && q.getScrX() <= e.x2 + .01 &&
                      q.getScrY() >= 0 && q.getScrY() <= e.y2 + .01)) {
      in = false;
    }
  }
  ok("all points inside", in);
  // eye must be open in the centre: no trace near middle voltage at x = T and
  // 0.5*2T
  {
    double lo = 1e9, hi = -1e9,
           yc = e.y2 * (0 - e.yAxis.low) / (e.yAxis.up - e.yAxis.low),
           xc = e.x2 * (e.usedPeriod() - e.xAxis.low) /
                (e.xAxis.up - e.xAxis.low);
    double m = 1e9;
    for (auto& q : *g) {
      if (q.isPt() && std::fabs(q.getScrX() - xc) < 8) {
        m = std::min(m, std::fabs(q.getScrY() - yc));
      }
    }
    ok("eye open in the centre", m > e.y2 * 0.2, m);
  }
  shot(e, D + "/eye_auto.png");
  // marker
  auto* m = new Marker(g, 0, int(e.x2 / 2), -150);
  g->Markers.append(m);
  m->createText();
  ok("marker inside", m->cx >= 0 && m->cx <= e.x2, m->cx);
  puts(qPrintable(m->Text));
  g->Markers.clear();
  // manual period, offset
  e.symbolPeriod = 0.4e-9;
  e.timeOffset   = 0.1e-9;
  e.recalcGraphData();
  ok("manual period", e.usedPeriod() == 0.4e-9);
  shot(e, D + "/eye_offset.png");
  // round trip
  e.whiteBackground = true;
  QString s         = e.save();
  EyeDiagram f;
  QTextStream ts(&s);
  QString L = ts.readLine();
  ok("load", f.load(L, &ts));
  ok("period kept", f.symbolPeriod == e.symbolPeriod);
  ok("offset kept", f.timeOffset == e.timeOffset);
  ok("graph kept", f.Graphs.size() == 1);
  ok("same text", f.save() == e.save());
  // rectangular diagram rejects unknown eye line / stays unchanged
  RectDiagram r;
  ok("rect file format unchanged", !r.save().contains("<eye"));
  // zoom
  e.timeOffset      = 0;
  e.xAxis.autoScale = false;
  e.xAxis.limit_min = 0.2e-9;
  e.xAxis.limit_max = 0.6e-9;
  e.xAxis.step      = 1e-10;
  e.yAxis.autoScale = false;
  e.yAxis.limit_min = -0.3;
  e.yAxis.limit_max = 0.3;
  e.yAxis.step      = 0.1;
  e.recalcGraphData();
  shot(e, D + "/eye_zoom.png");
  in = true;
  for (auto& q : *g) {
    if (q.isGraphEnd()) {
      break;
    }
    if (q.isPt() && (q.getScrX() > e.x2 + .01 || q.getScrY() > e.y2 + .01)) {
      in = false;
    }
  }
  ok("zoom clipped", in);
  // three eyes
  e.xAxis.limit_min = 0;
  e.xAxis.limit_max = 1.2e-9;
  e.xAxis.step      = 2e-10;
  e.yAxis.autoScale = true;
  e.recalcGraphData();
  shot(e, D + "/eye_three.png");
  e.xAxis.autoScale = true;
  // far too small period: nothing drawn, no hang
  t.restart();
  e.symbolPeriod = 1e-18;
  e.recalcGraphData();
  ok("tiny period", pts(g) == 0 && t.elapsed() < 1000, t.elapsed());
  e.symbolPeriod = 1;
  e.recalcGraphData();
  ok("huge period", pts(g) > 0, pts(g));
  e.symbolPeriod = 0;
  g->Style       = GRAPHSTYLE_CIRCLE;
  e.recalcGraphData();
  ok("symbols", pts(g) >= g->axis(0)->count * 0.98, pts(g));
  g->Style     = GRAPHSTYLE_SOLID;
  g->colorMode = Graph::ColorMode::Gradient;
  e.recalcGraphData();
  shot(e, D + "/eye_gradient.png");
  g->colorMode = Graph::ColorMode::Solid;
  e.recalcGraphData();
  // constant signal, two samples, no data
  {
    EyeDiagram k;
    auto* h = new Graph(&k, "x");
    k.Graphs.append(h);
    k.recalcGraphData();
    ok("no data", true);
    h->mutable_axes().append(new DataX("time", new double[2]{0, 1}, 2));
    h->cPointsY = new double[4]{1, 0, 1, 0};
    h->countY   = 1;
    k.recalcGraphData();
    ok("constant signal", std::isfinite(k.usedPeriod()) && k.usedPeriod() > 0,
       k.usedPeriod());
    delete[] h->cPointsY;
    h->cPointsY = new double[8]{0, 0, 1, 0, 1, 0, 0, 0};
    h->countY   = 2;
    k.recalcGraphData();
    ok("two branches", pts(h) >= 4, pts(h));
  }
  // clock patterns
  {
    std::vector<double> x;
    for (int i : {0, 1, 2, 4, 5, 9, 10, 12, 13, 17, 18, 19}) {
      x.push_back(3e-9 + i * 1e-9 + ((i % 2) ? 2e-11 : -2e-11));
    }
    double p, ph;
    ok("clock from crossings",
       EyeDiagram::recoverClock(x, p, ph) && std::fabs(p - 1e-9) < 1e-11, p);
  }
  printf("failures: %d\n", bad);
  return bad;
}
