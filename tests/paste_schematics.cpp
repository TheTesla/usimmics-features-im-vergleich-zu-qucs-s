// Puts schematics into the clipboard, pastes them like a user into an empty
// schematic of Qucs-S and stores the result as *_t.sch.
// usage: paste_schematics DIR
#include "extsimkernels/spicecompat.h"
#include "main.h"
#include "misc.h"
#include "module.h"
#include "qucs.h"
#include "schematic.h"
#include <QtWidgets>
#include <cstdio>

bool loadSettings();
static int bad = 0;

int main(int c, char** v) {
  QApplication a(c, v);
  QDir dir(v[1]);
  loadSettings();
  QucsSettings.DefaultSimulator    = spicecompat::simQucsator;
  QucsSettings.firstRun            = false;
  QucsSettings.maxUndo             = 20;
  QucsVersion                      = VersionTriplet(PACKAGE_VERSION);
  QucsSettings.QucsWorkDir.setPath(dir.absolutePath());
  QucsSettings.qucsWorkspaceDir.setPath(dir.absolutePath());
  QTimer closer;
  QObject::connect(&closer, &QTimer::timeout, [] {
    if (auto* box =
            qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
      printf("message: %s\n", qPrintable(box->text()));
      bad++;
      box->reject();
    }
  });
  closer.start(20);
  Module::registerModules();
  QucsMain = new QucsApp(false);
  QucsMain->resize(1200, 800);
  QucsMain->show();
  a.processEvents();
  QAction* paste = nullptr;
  for (auto* x : QucsMain->findChildren<QAction*>()) {
    if (x->shortcut() == QKeySequence(QKeySequence::Paste)) {
      paste = x;
    }
  }
  if (!paste) {
    puts("no paste action");
    return 1;
  }

  int count = 0;
  for (const QString& name : dir.entryList({"*.sch"})) {
    if (name.endsWith("_t.sch")) {
      continue;
    }
    QFile f(dir.filePath(name));
    f.open(QIODevice::ReadOnly);
    QApplication::clipboard()->setText(QString::fromUtf8(f.readAll()));
    QucsMain->slotFileNew();
    a.processEvents();
    if (paste->isChecked()) { // still active from last time
      paste->trigger();
    }
    auto* doc = dynamic_cast<Schematic*>(QucsMain->getDoc());
    paste->trigger();
    a.processEvents();
    const QPointF p(300, 200);
    const QPointF g = doc->viewport()->mapToGlobal(p);
    auto send = [&](QEvent::Type t, Qt::MouseButton b, Qt::MouseButtons bs) {
      QMouseEvent e(t, p, g, b, bs, Qt::NoModifier);
      QApplication::sendEvent(doc->viewport(), &e);
      a.processEvents();
    };
    send(QEvent::MouseMove, Qt::NoButton, Qt::NoButton);
    send(QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton);
    send(QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton);
    if (doc->a_DocComps.empty()) {
      printf("FAIL nothing pasted: %s\n", qPrintable(name));
      bad++;
      continue;
    }
    doc->setDocName(dir.absoluteFilePath(name.chopped(4) + "_t.sch"));
    doc->save();
    count++;
  }
  printf("%d schematics pasted, failures: %d\n", count, bad);
  fflush(stdout);
  _exit(bad > 0);
}
