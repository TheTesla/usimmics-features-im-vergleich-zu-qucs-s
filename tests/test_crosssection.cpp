// line cross sections: field solver compared with exact solutions, dialog
#include "fieldsolver.h"
#include "qucscrosssection.h"
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QElapsedTimer>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QRegularExpression>
#include <QTableWidget>
#include <cmath>
#include <cstdio>

typedef FieldSolver F;
static int bad = 0;
static void chk(const char* n, double v, double r, double tol) {
  const bool ok = std::fabs(v - r) <= tol * std::fabs(r);
  bad += !ok;
  printf("%s %-40s %.6g (expected %.6g)\n", ok ? "OK  " : "FAIL", n, v, r);
}
static void yes(const char* n, bool ok) {
  bad += !ok;
  printf("%s %s\n", ok ? "OK  " : "FAIL", n);
}

static F::Shape rect(F::Material m, double x, double y, double w, double h,
                     double er = 1, double td = 0) {
  return {m, false, x * 1e-3, y * 1e-3, w * 1e-3, w * 1e-3, h * 1e-3, er, td};
}
static F::Shape round(F::Material m, double x, double y, double d,
                      double er = 1, double td = 0) {
  return {m,        true,     x * 1e-3, (y - d / 2) * 1e-3, d * 1e-3,
          d * 1e-3, d * 1e-3, er,       td};
}
static F solve(std::initializer_list<F::Shape> s, F::Error want = F::NoError) {
  F f;
  for (const F::Shape& x : s) {
    f.addShape(x);
  }
  const F::Error e = f.calculate(1e9, 1.72e-8);
  if (e != want) {
    printf("FAIL solver returned %d instead of %d\n", e, want);
    bad++;
  }
  return f;
}

int main(int c, char** v) {
  QApplication a(c, v);
  const QString dir = QString(v[1]) + "/";
  const double c0 = 299792458.0, eta = 376.730313;
  const double rs = std::sqrt(M_PI * 1e9 * 4e-7 * M_PI * 1.72e-8);

  // coaxial line, exact
  F f            = solve({round(F::Ground, 0, 0, 4),
                          round(F::Dielectric, 0, 0, 3, 2.2, 1e-3),
                          round(F::Signal1, 0, 0, 1)});
  const double z = eta / 2 / M_PI * std::log(3.0) / std::sqrt(2.2);
  chk("coaxial: impedance", f.single.z0, z, 1e-3);
  chk("coaxial: permittivity", f.single.er_eff, 2.2, 1e-3);
  chk("coaxial: conductor losses", f.single.alpha_c,
      rs / 4 / M_PI / z * (2e3 + 2e3 / 3), 5e-3);
  chk("coaxial: dielectric losses", f.single.alpha_d,
      M_PI * 1e9 / c0 * std::sqrt(2.2) * 1e-3, 2e-3);
  // off center
  f = solve({round(F::Ground, 0, 0, 4), round(F::Dielectric, 0, 0, 3, 1.0001),
             round(F::Signal1, 0.6, 0, 1)});
  chk("eccentric coaxial: impedance", f.single.z0,
      eta / 2 / M_PI * std::acosh((9.0 + 1.0 - 4 * 0.36) / (2 * 3.0)), 1e-3);
  // two wires
  f = solve({round(F::Signal1, -1.5, 0, 1), round(F::Signal2, 1.5, 0, 1)});
  const double zt = eta / M_PI * std::acosh(3.0);
  chk("two wires: impedance", f.single.z0, zt, 1e-3);
  chk("two wires: conductor losses", f.single.alpha_c,
      rs / (M_PI * 1e-3 * zt) * 3 / std::sqrt(8.0), 5e-3);
  // wire above ground
  f = solve({rect(F::Ground, 0, -1, 400, 1), round(F::Signal1, 0, 2, 1)});
  chk("wire above ground: impedance", f.single.z0,
      eta / 2 / M_PI * std::acosh(4.0), 5e-3);
  // thin coupled stripline, Cohn: 32.89 / 29.86 Ohm for W=B, S=B/2, er=4
  f = solve({rect(F::Ground, 0, -0.1, 20, 1.2),
             rect(F::Dielectric, 0, 0, 20, 1, 4),
             rect(F::Signal1, -0.75, 0.4999, 1, 0.0002),
             rect(F::Signal2, 0.75, 0.4999, 1, 0.0002)});
  const double u = std::tanh(M_PI / 2), w = std::tanh(M_PI / 2 * 1.5);
  auto K = [](double k) { // complete elliptic integral
    double x = 1, y = std::sqrt(1 - k * k);
    for (int i = 0; i < 20; i++) {
      const double t = (x + y) / 2;
      y              = std::sqrt(x * y);
      x              = t;
    }
    return M_PI / 2 / x;
  };
  auto cohn = [&](double k) {
    return eta / 4 / 2 * K(std::sqrt(1 - k * k)) / K(k);
  };
  chk("coupled stripline: even mode", f.even.z0, cohn(u * w), 3e-3);
  chk("coupled stripline: odd mode", f.odd.z0, cohn(u / w), 3e-3);
  yes("coupled stripline: symmetrical", f.symmetrical() && f.lines() == 2);
  // microstrip, Hammerstad/Jensen: 0.2 % for er = 9.8, u = 1, t = 0
  f = solve({rect(F::Ground, 0, -0.1, 40, 0.1),
             rect(F::Dielectric, 0, 0, 40, 1, 9.8),
             rect(F::Signal1, 0, 1, 1, 0.0002)});
  chk("microstrip: permittivity", f.single.er_eff, 6.5745, 1e-2);
  chk("microstrip: impedance", f.single.z0, 49.35, 1e-2);
  // Conductor losses compared with the incremental inductance rule: the
  // surface of all conductors is moved by d (no substrate).
  auto etched = [&](double d) {
    const double slope = 0.03 / 0.035, side = std::hypot(1.0, slope);
    F::Shape line      = rect(F::Signal1, 0, 0.5 + d, 0.93, 0.035 - 2 * d);
    line.bottom -= 2e-3 * d * (side + slope);
    line.top = 0.87e-3 - 2e-3 * d * (side - slope);
    return solve({rect(F::Ground, 0, -0.035, 10, 0.035 - d),
                  line});
  };
  f = etched(0);
  chk("microstrip: conductor losses", f.single.alpha_c,
      rs / (4e-7 * M_PI) *
          (etched(5e-4).l[0][0] - etched(-5e-4).l[0][0]) / 1e-6 / 2 /
          f.single.z0,
      1e-2);
  // different lines
  f = solve({rect(F::Ground, 0, -0.1, 20, 0.1),
             rect(F::Dielectric, 0, 0, 20, 1, 4), rect(F::Signal1, -1, 1, 1, .02),
             rect(F::Signal2, 1, 1, 2, .02)});
  yes("different lines", f.lines() == 2 && !f.symmetrical() &&
                             std::fabs(f.c[0][1] / f.c[1][0] - 1) < 5e-3);
  // errors
  solve({rect(F::Ground, 0, 0, 1, 1)}, F::NoSignal);
  solve({rect(F::Signal1, 0, 0, 1, 1)}, F::NoReference);
  solve({rect(F::Ground, 0, 0, 1, 1), rect(F::Signal1, 0, 1, 1, 1)},
        F::ShortCircuit);

  // dialog
  QucsCrossSection q;
  q.show();
  auto call = [&](const char* s) {
    QMetaObject::invokeMethod(&q, s, Qt::DirectConnection);
  };
  auto box    = q.findChild<QComboBox*>("example");
  auto label  = q.findChild<QLabel*>("result");
  auto table  = q.findChild<QTableWidget*>("shapes");
  auto number = [&](const QString& name) {
    QRegularExpression e(name + "</td><td align=\"right\">&nbsp;([-+.e\\d]+)");
    return e.match(label->text()).captured(1).toDouble();
  };
  for (int i = 0; i < box->count(); i++) {
    QElapsedTimer t;
    t.start();
    box->setCurrentIndex(i);
    QMetaObject::invokeMethod(&q, "slotExample", Q_ARG(int, i));
    const double ms = t.elapsed();
    for (int k = 0; k < 8; k++) {
      a.processEvents();
    }
    printf("%-34s Z0 = %.5g, er_eff = %.5g, %.0f ms\n",
           qPrintable(box->currentText()), number("Impedance"),
           number("Effective Permittivity"), ms);
    yes("example calculated",
        number("Impedance") > 10 && number("Effective Permittivity") >= 0.999);
    q.grab().save(dir + QString("example%1.png").arg(i));
    call("slotToClipboard");
    QFile out(dir + QString("example%1.sch").arg(i));
    out.open(QIODevice::WriteOnly);
    out.write(a.clipboard()->text().toUtf8());
    QFile text(dir + QString("example%1.txt").arg(i));
    text.open(QIODevice::WriteOnly);
    text.write(label->text().toUtf8());
  }

  // file, editing
  const QString last = label->text();
  bool ok            = false;
  QMetaObject::invokeMethod(&q, "save", Q_RETURN_ARG(bool, ok),
                            Q_ARG(QString, dir + "a.xsec"));
  yes("saved", ok);
  QMetaObject::invokeMethod(&q, "slotExample", Q_ARG(int, 0));
  yes("result changed", label->text() != last);
  QMetaObject::invokeMethod(&q, "load", Q_RETURN_ARG(bool, ok),
                            Q_ARG(QString, dir + "a.xsec"));
  yes("loaded", ok && label->text() == last);
  QMetaObject::invokeMethod(&q, "load", Q_RETURN_ARG(bool, ok),
                            Q_ARG(QString, dir + "missing.xsec"));
  yes("missing file refused", !ok && label->text() == last);
  const int rows = table->rowCount();
  table->selectRow(0);
  call("slotAdd");
  yes("row added, result cleared",
      table->rowCount() == rows + 1 && label->text().isEmpty());
  call("slotDown");
  yes("row moved", table->currentRow() == 2);
  table->item(2, 6)->setText("x");
  call("slotCalculate");
  yes("invalid shape reported", label->text().contains("Shape 3"));
  call("slotRemove");
  call("slotCalculate");
  yes("same result again", label->text() == last);
  printf("failures: %d\n", bad);
  return bad != 0;
}
