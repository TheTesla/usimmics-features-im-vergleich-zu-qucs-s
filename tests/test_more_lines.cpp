// slotline, coupled stripline and coupled coplanar waveguides in Transcalc
#include "qucstrans.h"
#include "transline.h"
#include <QApplication>
#include <QClipboard>
#include <QElapsedTimer>
#include <QFile>
#include <cmath>
#include <cstdio>
#include <cstring>

static int bad = 0;
static void chk(const char* n, double v, double r, double tol) {
  bool ok = std::fabs(v - r) <= tol * std::fabs(r);
  bad += !ok;
  printf("%s %-34s %.6g (expected %.6g)\n", ok ? "OK  " : "FAIL", n, v, r);
}

int main(int c, char** v) {
  QApplication a(c, v);
  QucsTranscalc w;
  w.show();
  auto call = [&](const char* s) {
    QMetaObject::invokeMethod(&w, s, Qt::DirectConnection);
  };
  auto set = [&](const char* n, double x, const char* u = nullptr) {
    w.setProperty(n, x);
    if (u) {
      w.setUnit(n, u);
    }
  };
  auto grab = [&](const char* name) {
    w.resize(w.sizeHint());
    a.processEvents();
    w.grab().save(QString("%1/%2.png").arg(v[1], name));
  };
  QElapsedTimer timer;

  // slotline, reference: closed formulas of Janaswamy and Schaubert
  struct {
    double er, s, f, eeff, z0;
  } slotData[] = {{2.22, 0.2, 3, 1.3319, 88.02},
               {3.0, 0.5, 10, 1.6284, 128.47},
               {4.0, 0.5, 10, 1.9328, 122.24},
               {9.7, 1.0, 3, 2.9158, 99.30}};
  w.setMode(QString("Slotline"));
  call("slotAnalyze");
  grab("slotline");
  for (auto& s : slotData) {
    set("Er", s.er);
    set("H", 1, "mm");
    set("T", 1, "um");
    set("S", s.s, "mm");
    set("L", 100, "mm");
    set("Freq", s.f, "GHz");
    call("slotAnalyze");
    chk("slotline Z0", w.getProperty("Z0"), s.z0, 0.03);
    const double k = w.getProperty("Ang_l") / (360 * s.f * 1e9 * 0.1 / 299792458);
    chk("slotline er_eff", k * k, s.eeff, 0.02);
    const double z = w.getProperty("Z0"), ang = w.getProperty("Ang_l");
    set("S", 3);
    set("L", 1);
    set("Z0", z);
    set("Ang_l", ang);
    timer.start();
    call("slotSynthesize");
    chk("slotline synthesis S", w.getProperty("S"), s.s, 1e-3);
    chk("slotline synthesis L", w.getProperty("L"), 100, 1e-3);
    chk("synthesis faster than 5 s", timer.elapsed() < 5000, 1, 0);
  }

  // coupled lines, reference: finite differences and Cohn (see
  // reference_coupled_lines.py)
  struct {
    const char* mode;
    double ze, zo, tol;
  } lines[] = {{"CoupledStripline", 34.098, 31.079, 1e-3},
               {"CoupledCoplanar", 127.037, 57.152, 0.015},
               {"GroundedCoupledCoplanar", 80.895, 52.826, 0.005}};
  for (auto& s : lines) {
    puts(s.mode);
    w.setMode(QString(s.mode));
    call("slotAnalyze");
    grab(s.mode);
    set("Er", 4);
    set("H", 1, "mm");
    set("T", 0.001, "um");
    set("W", 1, "mm");
    set("S", 0.5, "mm");
    if (strstr(s.mode, "Coplanar")) {
      set("G", 0.5, "mm");
    }
    set("L", 100, "mm");
    set("Freq", 1, "GHz");
    call("slotAnalyze");
    const double ze = w.getProperty("Z0e"), zo = w.getProperty("Z0o");
    const double ang = w.getProperty("Ang_l");
    chk("Z0e", ze, s.ze, s.tol);
    chk("Z0o", zo, s.zo, s.tol);
    call("slotCopyToClipBoard");
    QFile f(QString("%1/%2.sch").arg(v[1], s.mode));
    f.open(QIODevice::WriteOnly);
    f.write(QApplication::clipboard()->text().toUtf8());
    f.close();
    set("W", 0.1);
    set("S", 3);
    set("L", 1);
    set("Z0e", ze);
    set("Z0o", zo);
    set("Ang_l", ang);
    timer.start();
    call("slotSynthesize");
    printf("  %lld ms\n", (long long)timer.elapsed());
    chk("synthesis W", w.getProperty("W"), 1, 1e-3);
    chk("synthesis S", w.getProperty("S"), 0.5, 1e-3);
    chk("synthesis L", w.getProperty("L"), 100, 1e-3);
    chk("synthesis faster than 5 s", timer.elapsed() < 5000, 1, 0);
    // impossible request must leave the sizes alone
    set("Z0e", 40);
    set("Z0o", 60);
    call("slotSynthesize");
    chk("impossible impedances rejected", w.getProperty("W"), 1, 1e-3);
  }
  // strip with 0.1 mm thickness is more capacitive
  w.setMode(QString("CoupledStripline"));
  set("Z0e", 60);
  set("Z0o", 40);
  set("T", 100, "um");
  call("slotSynthesize");
  call("slotAnalyze");
  chk("thick stripline round trip Z0e", w.getProperty("Z0e"), 60, 1e-4);
  chk("thick stripline round trip Z0o", w.getProperty("Z0o"), 40, 1e-4);

  // file round trip keeps all modes
  w.saveModes(QString(v[1]) + "/modes");
  const double width = w.getProperty("W");
  set("W", 7);
  w.loadFile(QString(v[1]) + "/modes");
  w.setMode(QString("Coaxial"));
  w.setMode(QString("CoupledStripline"));
  chk("save and load", w.getProperty("W"), width, 1e-4);
  printf("failures: %d\n", bad);
  return bad;
}
