#include "diagrams/diagramdialog.h"
#include "diagrams/diagrams.h"
#include "main.h"
#include "misc.h"
#include "module.h"
#include "qucs.h"
#include "schematic.h"
#include <QApplication>
#include <QFile>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTabWidget>
#include <QTimer>
#include <cstdio>
bool loadSettings();
static int bad = 0;
static void ok(const char* n, bool b) {
  bad += !b;
  printf("%s %s\n", b ? "OK  " : "FAIL", n);
  fflush(stdout);
}
int main(int c, char** v) {
  QApplication a(c, v);
  QString D                     = v[1];
  QucsSettings.font             = QFont("DejaVu Sans", 10);
  QucsSettings.DefaultSimulator = spicecompat::simQucsator;
  QucsVersion                   = VersionTriplet(PACKAGE_VERSION);
  Module::registerModules();
  bool reg = false;
  for (Module* m : Category::getModules(QObject::tr("diagrams"))) {
    QString n;
    char* b = nullptr;
    if (m->info) {
      m->info(n, b, false);
      if (QString(b) == "eye") {
        reg = true;
      }
    }
  }
  ok("registered in component list", reg);
  ok("icon resource", QFile::exists(":/bitmaps/svg/eye.svg"));
  QTimer::singleShot(1500, [] {
    for (auto* w : QApplication::topLevelWidgets()) {
      if (auto* b = qobject_cast<QMessageBox*>(w)) {
        puts(qPrintable("BOX: " + b->text()));
        fflush(stdout);
        _exit(9);
      }
    }
  });
  Schematic s(nullptr, D + "/eye.dpl");
  ok("document loaded", s.loadDocument());
  ok("one diagram", s.a_Diagrams->size() == 1);
  auto* e = dynamic_cast<EyeDiagram*>(s.a_Diagrams->front());
  ok("eye type", e);
  if (!e) {
    return 1;
  }
  e->loadGraphData(D + "/eye.dat");
  auto* d = new DiagramDialog(e, &s);
  d->setAttribute(Qt::WA_DeleteOnClose, false);
  d->show();
  QLineEdit* per = nullptr;
  for (auto* l : d->findChildren<QLineEdit*>()) {
    if (l->placeholderText().startsWith("automatic")) {
      per = l;
      puts(qPrintable(l->placeholderText()));
    }
  }
  ok("period field", per);
  if (!per) {
    return 1;
  }
  for (auto* t : d->findChildren<QTabWidget*>()) {
    t->setCurrentIndex(1);
  }
  d->resize(520, 520);
  a.processEvents();
  d->grab().save(D + "/dlg.png");
  for (auto* g : d->findChildren<QGroupBox*>()) {
    if (g->title() == "x-Axis") {
      ok("x limits editable", g->isEnabledTo(d));
    }
  }
  per->setText("0.8e-9");
  for (auto* b : d->findChildren<QPushButton*>()) {
    if (b->text() == "Apply") {
      b->click();
    }
  }
  ok("period applied", e->symbolPeriod == 0.8e-9 && e->usedPeriod() == 0.8e-9);
  ok("axis follows", std::fabs(e->xAxis.up - 1.6e-9) < 1e-12);
  per->setText("");
  for (auto* b : d->findChildren<QPushButton*>()) {
    if (b->text() == "Apply") {
      b->click();
    }
  }
  ok("back to automatic",
     e->symbolPeriod == 0 && std::fabs(e->usedPeriod() - .4e-9) < 1e-12);
  printf("failures: %d\n", bad);
  fflush(stdout);
  _exit(bad);
}
