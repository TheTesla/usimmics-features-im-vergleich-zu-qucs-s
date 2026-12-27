#include "qucstrans.h"
#include "transline.h"
#include <QApplication>
#include <QClipboard>
#include <QFile>
#include <QTextStream>
#include <cmath>
#include <cstdio>

static int bad = 0;
static void chk(const char* n, double v, double r, double tol) {
  bool ok = std::fabs(v - r) <= tol * std::fabs(r);
  bad += !ok;
  printf("%s %-28s %.6g (soll %.6g)\n", ok ? "OK  " : "FAIL", n, v, r);
}
int main(int c, char** v) {
  QApplication a(c, v);
  QucsTranscalc w;
  w.show();
  w.setMode(QString("TwistedPair"));
  auto call = [&](const char* s) {
    QMetaObject::invokeMethod(&w, s, Qt::DirectConnection);
  };
  auto set = [&](const char* n, double x, const char* u = nullptr) {
    w.setProperty(n, x);
    if (u) {
      w.setUnit(n, u);
    }
  };
  set("d", 20, "mil");
  set("D", 36, "mil");
  QMetaObject::invokeMethod(&w, "slotAnalyze", Qt::DirectConnection);
  w.resize(w.sizeHint());
  a.processEvents();
  w.grab().save(QString(v[1]) + "/tp.png");
  // default: independent calculation
  double D = 36 * 25.4e-6, d = 20 * 25.4e-6, T = 50,
         th = atan(M_PI * T * D) * 180 / M_PI, q = .25 + .0004 * th * th,
         e = 1 + q * 1.3;
  chk("Z0 default", w.getProperty("Z0"),
      376.730313 / M_PI / sqrt(e) * acosh(D / d), 1e-4);
  // Cat5e-like pair of the KiCad test: 1.0 mm, 49/m -> ereff 1.395, Z0 131.2
  set("Er", 2.3);
  set("Twists", 49);
  set("D", 1.0, "mm");
  double Z = 134.5, d5 = 1.0 / cosh(Z * M_PI * sqrt(1.325) / 376.7303);
  set("d", d5, "mm");
  call("slotAnalyze");
  chk("Z0 Lefferson eq. 7", w.getProperty("Z0"), 134.5 * sqrt(1.325 / 1.36484),
      1e-3);
  set("Twists", 0);
  call("slotAnalyze");
  chk("Z0 untwisted", w.getProperty("Z0"), 134.5, 2e-3);
  // round trips
  for (const char* sel : {"d", "D"}) {
    set("Twists", 80);
    set("d", 0.5, "mm");
    set("D", 0.9, "mm");
    set("L", 2, "m");
    set("Freq", 100, "MHz");
    call("slotAnalyze");
    double z = w.getProperty("Z0"), an = w.getProperty("Ang_l");
    w.isSelected("D");
    QMetaObject::invokeMethod(&w, "slotRadioChecked",
                              Q_ARG(int, sel[0] == 'd' ? 0 : 1));
    set(sel, sel[0] == 'd' ? 0.3 : 2.0);
    set("L", 1);
    set("Z0", z);
    set("Ang_l", an);
    call("slotSynthesize");
    printf("  selected D: %d\n", w.isSelected("D"));
    chk(sel, w.getProperty(sel), sel[0] == 'd' ? 0.5 : 0.9, 1e-4);
    chk("L", w.getProperty("L"), 2, 1e-4);
  }
  call("slotCopyToClipBoard");
  QFile f(QString(v[1]) + "/tp.sch");
  f.open(QIODevice::WriteOnly);
  f.write(QApplication::clipboard()->text().toUtf8());
  f.close();
  double Z0 = w.getProperty("Z0");
  w.saveModes(QString(v[1]) + "/modes");
  set("d", 0.1);
  w.loadFile(QString(v[1]) + "/modes");
  w.setMode(QString("Coaxial"));
  w.setMode(QString("TwistedPair"));
  chk("Z0 after save/load", w.getProperty("Z0"), Z0, 1e-4);
  // every other mode still works
  for (const char* m :
       {"Microstrip", "Coplanar", "GroundedCoplanar", "Rectangular", "Coaxial",
        "CoupledMicrostrip", "Stripline"}) {
    w.setMode(QString(m));
    bad += w.getMode() != m;
  }
  chk("Stripline Z0 finite", std::isfinite(w.getProperty("Z0")), 1, 0);
  printf("failures: %d\n", bad);
  return bad;
}
