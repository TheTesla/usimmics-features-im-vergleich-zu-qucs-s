// component designer, reference values see reference_components.py
#include "qucscompdesign.h"
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <cmath>
#include <cstdio>

static int bad = 0;
static void chk(const char* n, double v, double r, double tol) {
  const bool ok = std::fabs(v - r) <= tol * std::fabs(r);
  bad += !ok;
  printf("%s %-34s %.6g (expected %.6g)\n", ok ? "OK  " : "FAIL", n, v, r);
}

int main(int c, char** v) {
  QApplication a(c, v);
  QucsCompDesign w;
  w.show();
  a.processEvents();
  auto* type   = w.findChildren<QComboBox*>().first();
  auto edits   = [&] { return w.findChildren<QLineEdit*>(); };
  auto* button = w.findChild<QPushButton*>();
  // all visible texts of the result box
  auto result = [&](const char* name) {
    const auto labels = w.findChildren<QLabel*>();
    for (int i = 0; i + 1 < labels.size(); i++) {
      const QStringList names = labels[i]->text().split('\n');
      for (int k = 0; k < names.size(); k++) {
        if (names[k] == QString(name) + ":") {
          for (int j = i + 1; j < labels.size(); j++) {
            const QStringList values = labels[j]->text().split('\n');
            if (values.size() != names.size()) {
              continue;
            }
            const QStringList x = values[k].split(' ');
            double y            = x[0].toDouble();
            if (x.size() > 1 && x[1].size() > 1) {
              const int p = QString("fpnum kMG").indexOf(x[1][0]);
              if (p >= 0 && x[1] != "m") {
                y *= std::pow(10.0, 3 * (p - 5));
              }
            }
            return y;
          }
        }
      }
    }
    return std::nan("");
  };
  auto clip = [&](const char* name) {
    button->click();
    QFile f(QString("%1/%2.sch").arg(v[1], name));
    f.open(QIODevice::WriteOnly);
    f.write(QApplication::clipboard()->text().toUtf8());
  };

  for (int i = 0; i < type->count(); i++) {
    type->setCurrentIndex(i);
    // changes of the layout need more than one pass
    for (int k = 0; k < 5; k++) {
      a.processEvents();
    }
    // the window must grow by itself, if there are more results
    chk("window is big enough", w.height() >= w.minimumSizeHint().height(), 1,
        0);
    w.grab().save(QString("%1/comp%2.png").arg(v[1]).arg(i));
  }
  chk("number of components", type->count(), 10, 0);

  type->setCurrentText("Cylindrical Coil");
  chk("cylindrical coil", result("Inductance"), 0.9521e-6, 0.005);
  chk("wire length", result("Wire Length"), 0.3143, 1e-3);
  chk("DC resistance", result("DC Resistance"), 0.1721, 1e-3);
  clip("coil");
  // wire thicker than the pitch
  edits()[3]->setText("0.5");
  chk("too many turns rejected", button->isEnabled(), 0, 0);
  edits()[3]->setText("");
  chk("empty field rejected", button->isEnabled(), 0, 0);
  edits()[3]->setText("0.2");
  chk("valid again", button->isEnabled(), 1, 0);

  type->setCurrentText("Conical Coil");
  chk("conical coil", result("Inductance"), 1.2462e-6, 0.005);
  edits()[1]->setText("5");
  edits()[2]->setText("5");
  chk("cone without slope is a cylinder", result("Inductance"), 0.9521e-6,
      0.005);
  edits()[0]->setText("2.5");
  chk("half turn rejected", button->isEnabled(), 0, 0);

  type->setCurrentText("Round Spiral Coil");
  // Mohan: 0.5*mu0*N^2*d_avg*(ln(2.46/fill)+0.2*fill^2)
  chk("round spiral", result("Inductance"),
      2e-7 * M_PI * 25 * 0.015 * (std::log(2.46 * 1.5) + 0.2 / 2.25), 1e-3);
  type->setCurrentText("Plate Capacitor");
  chk("plate capacitor", result("Capacitance"), 20.25e-12, 0.01);
  chk("ideal plate capacitor", result("without Fringing Field"), 17.354e-12,
      1e-3);
  clip("cap");
  type->setCurrentText("Parallel Strips Capacitor");
  chk("parallel strips", result("Capacitance"), 3.30e-12, 0.03);
  type->setCurrentText("Interdigital Capacitor");
  chk("one more finger", [&] {
    const double x = result("Capacitance");
    edits()[0]->setText("5");
    return result("Capacitance") / x;
  }(), 4.0 / 3.0, 2e-3);
  type->setCurrentText("Rectangular Cavity");
  chk("box TE 1,0,1", result("TE 1,0,1"), 0.5 * 299792458 * std::hypot(50, 25),
      1e-3);
  chk("no clipboard for cavity", button->isEnabled(), 0, 0);
  type->setCurrentText("Cylindrical Cavity");
  chk("cylinder TM 0,1,0", result("TM 0,1,0"),
      2.404825558 * 299792458 / (2 * M_PI * 0.01), 1e-3);
  printf("failures: %d\n", bad);
  return bad;
}
