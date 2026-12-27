// Drives the dialog of qucs-filter and stores the schematics for
// check_filters.py. File name: type_class_realization_order[_options].sch
#include "qucsfilter.h"
#include "../qucs/extsimkernels/spicecompat.h"
#include <cstdio>

static QStringList messages;
static int bad = 0;

int main(int c, char** v) {
  QApplication a(c, v);
  QucsSettings.DefaultSimulator = spicecompat::simQucsator;
  QucsFilter w;
  w.show();
  QTimer closer;
  QObject::connect(&closer, &QTimer::timeout, [] {
    if (auto* box =
            qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
      messages << box->text();
      box->accept();
    }
  });
  closer.start(5);

  QMap<QString, QLineEdit*> edits;
  QMap<QString, QComboBox*> combos;
  auto* grid = qobject_cast<QGridLayout*>(
      w.findChildren<QGroupBox*>().first()->layout());
  const char* names[] = {"real", "type", "class", "order",     "start",   "stop",
                         "fs",   "ripple", "atten", "impedance", "resonator"};
  for (int i = 0; i < 11; i++) {
    QWidget* e = grid->itemAtPosition(i, 1)->widget();
    if (auto* l = qobject_cast<QLineEdit*>(e)) {
      edits[names[i]] = l;
    } else {
      combos[names[i]] = qobject_cast<QComboBox*>(e);
    }
  }
  auto pick = [&](const char* n, const QString& text) {
    const int i = combos[n]->findText(text);
    if (i < 0) {
      printf("FAIL missing entry %s\n", qPrintable(text));
      bad++;
      return;
    }
    if (combos[n]->isEnabled()) {
      combos[n]->setCurrentIndex(i);
      emit combos[n]->activated(i);
    }
  };
  // returns true, if a schematic was created
  auto run = [&](const QString& type, const QString& cls, const QString& real,
                 int order, const QString& stop, const QString& ripple) {
    pick("class", "Low pass"); // unlocks the realization
    pick("real", real);
    pick("type", type);
    pick("class", cls);
    edits["order"]->setText(QString::number(order));
    edits["stop"]->setText(stop);
    edits["ripple"]->setText(ripple);
    messages.clear();
    QApplication::clipboard()->setText("");
    for (auto* b : w.findChildren<QPushButton*>()) {
      b->click();
    }
    const QString s = QApplication::clipboard()->text();
    if (s.isEmpty()) {
      return false;
    }
    QString name =
        QStringList({type, cls, real, QString::number(order), stop, ripple})
            .join('_')
            .replace(' ', '-');
    QFile f(QString(v[1]) + "/" + name + ".sch");
    f.open(QIODevice::WriteOnly);
    f.write(s.toUtf8());
    return true;
  };
  auto good = [&](const QString& type, const QString& cls, const QString& real,
                  int order, const QString& stop = "2",
                  const QString& ripple = "0.1") {
    if (!run(type, cls, real, order, stop, ripple)) {
      printf("FAIL no result: %s %s %s %d: %s\n", qPrintable(type),
             qPrintable(cls), qPrintable(real), order,
             qPrintable(messages.join(" / ")));
      bad++;
    }
  };
  auto refuse = [&](const QString& type, const QString& cls,
                    const QString& real, int order,
                    const QString& stop = "2") {
    const bool ok =
        !run(type, cls, real, order, stop, "0.1") && !messages.isEmpty();
    printf("%s refused: %s %s %s %d: %s\n", ok ? "OK  " : "FAIL",
           qPrintable(type), qPrintable(cls), qPrintable(real), order,
           qPrintable(messages.join(" / ")));
    bad += !ok;
  };

  const QString pi = "LC ladder (pi type)", tee = "LC ladder (tee type)";
  const QString eqn = "Equation-defined", lc = "Coupled LC resonators";
  for (const QString& cls : {"Low pass", "High pass", "Band pass", "Band stop"}) {
    edits["fs"]->setText(cls == "High pass" ? "0.33333333" : "3");
    for (const QString& real : {pi, tee}) {
      for (int n : {2, 3, 4, 7}) {
        good("Legendre", cls, real, n);
      }
      for (int n : {3, 5, 7, 9}) {
        good("Inverse Chebyshev", cls, real, n);
      }
      good("Butterworth", cls, real, 3);
      good("Cauer", cls, real, 3);
    }
    for (const QString& type :
         {"Butterworth", "Legendre", "Chebyshev", "Bessel"}) {
      good(type, cls, eqn, 5);
      good(type, cls, tee, 5);
      good(type, cls, pi, 5);
    }
  }
  edits["fs"]->setText("3");
  good("Legendre", "Low pass", eqn, 4);
  good("Legendre", "Low pass", pi, 15);
  good("Inverse Chebyshev", "Low pass", pi, 11);
  for (int n : {2, 3, 4, 5, 9}) {
    good("Butterworth", "Diplexer", tee, n);
    good("Butterworth", "Triplexer", tee, n);
  }
  for (const QString& cls : {"Diplexer", "Triplexer"}) {
    good("Chebyshev", cls, tee, 3);
    good("Bessel", cls, tee, 3);
    good("Legendre", cls, tee, 5);
  }
  for (const QString& type : {"Butterworth", "Bessel", "Legendre", "Chebyshev"}) {
    good(type, "Band pass", lc, 3, "1.02");
    good(type, "Band pass", lc, 5, "1.02");
  }
  good("Bessel", "Band pass", lc, 3, "1.1");
  good("Legendre", "Band pass", lc, 4, "1.02");

  refuse("Legendre", "Low pass", pi, 16);
  refuse("Inverse Chebyshev", "Low pass", pi, 4);
  refuse("Inverse Chebyshev", "Low pass", pi, 19);
  refuse("Inverse Chebyshev", "Diplexer", tee, 3);
  refuse("Cauer", "Triplexer", tee, 3);
  refuse("Cauer", "Low pass", eqn, 3);
  refuse("Inverse Chebyshev", "Band pass", lc, 3, "1.1");
  refuse("Chebyshev", "Diplexer", tee, 4);
  refuse("Bessel", "Band pass", lc, 3, "2");
  edits["fs"]->setText("0.5"); // stop band inside of the pass band
  refuse("Inverse Chebyshev", "Low pass", pi, 3);
  edits["fs"]->setText("3");

  pick("class", "Triplexer");
  w.grab().save(QString(v[1]) + "/filter.png");
  printf("failures: %d\n", bad);
  return bad;
}
