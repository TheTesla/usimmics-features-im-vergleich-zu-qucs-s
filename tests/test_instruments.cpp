// instrument control with a simulated instrument (network and serial port)
#include "qucsinstruments.h"
#include "scpiconnection.h"
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QFile>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSocketNotifier>
#include <QSpinBox>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <cstdio>
#include <fcntl.h>
#include <functional>
#include <stdlib.h>
#include <termios.h>
#include <unistd.h>

static int bad = 0;
static void yes(const char* n, bool ok) {
  bad += !ok;
  printf("%s %s\n", ok ? "OK  " : "FAIL", n);
}
static bool waitFor(std::function<bool()> f, int ms = 5000) {
  QElapsedTimer t;
  t.start();
  while (!f() && t.elapsed() < ms) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
  }
  return f();
}

struct Instrument {
  QByteArray buffer;
  QList<QByteArray> commands;
  int count = 0;
  std::function<void(const QByteArray&)> write;

  void input(const QByteArray& text) {
    buffer += text;
    int end;
    while ((end = buffer.indexOf('\n')) >= 0) {
      const QByteArray c = buffer.left(end).trimmed();
      buffer.remove(0, end + 1);
      commands << c;
      if (c == "*IDN?") {
        write("QUCS,Test ins");
        QTimer::singleShot(30, [this] { write("trument,0,1.0\r\n"); });
      } else if (c == "MEAS:VOLT?") {
        write("+1." + QByteArray::number(count++) + "E+00\n");
      } else if (c == "TRAC?") {
        write("-10.5, -20,3e-1\n");
      } else if (c == "CURV?") {
        write("#21");
        QTimer::singleShot(30, [this] { write("0ab\nde\n"); });
        QTimer::singleShot(60, [this] { write(QByteArray("\0g\nx\n", 5)); });
      }
    }
  }
};

int main(int c, char** v) {
  QApplication a(c, v);
  const QString dir = QString(v[1]) + "/";

  // answers
  QByteArray b = "1.5\r\n#15a\nb\nc\r\nrest", r;
  yes("text answer", ScpiConnection::takeAnswer(b, r) && r == "1.5");
  yes("binary answer", ScpiConnection::takeAnswer(b, r) && r == "a\nb\nc");
  yes("incomplete answer", !ScpiConnection::takeAnswer(b, r) && b == "rest");
  b = "#H1F\n";
  yes("hexadecimal answer", ScpiConnection::takeAnswer(b, r) && r == "#H1F");
  for (const char* part : {"#", "#3", "#30", "#3003ab", "#3003abc"}) {
    b = part;
    yes("incomplete block", !ScpiConnection::takeAnswer(b, r) && b == part);
  }

  QucsInstruments w;
  w.show();
  auto call    = [&](const char* s) {
    QMetaObject::invokeMethod(&w, s, Qt::DirectConnection);
  };
  auto address  = w.findChild<QComboBox*>("address");
  auto command  = w.findChild<QComboBox*>("command");
  auto log      = w.findChild<QPlainTextEdit*>("log");
  auto count    = w.findChild<QSpinBox*>("count");
  auto interval = w.findChild<QDoubleSpinBox*>("interval");
  auto link     = w.findChild<ScpiConnection*>();
  auto text     = [&] { return log->toPlainText(); };
  auto button   = [&](const QString& name) {
    for (QPushButton* p : w.findChildren<QPushButton*>()) {
      if (p->text() == name) {
        return p->isEnabled();
      }
    }
    return false;
  };
  auto query = [&](const char* s) {
    command->setCurrentText(s);
    call("slotSend");
  };
  auto read = [&](const QString& name) {
    QFile f(dir + name);
    f.open(QIODevice::ReadOnly);
    return f.readAll();
  };

  // network
  Instrument device;
  QTcpServer server;
  QTcpSocket* socket = nullptr;
  server.listen(QHostAddress::LocalHost);
  QObject::connect(&server, &QTcpServer::newConnection, [&] {
    socket       = server.nextPendingConnection();
    device.write = [&](const QByteArray& x) {
      if (socket) {
        socket->write(x);
        socket->flush();
      }
    };
    QObject::connect(socket, &QTcpSocket::readyRead,
                     [&] { device.input(socket->readAll()); });
  });
  yes("buttons without connection", !button("Send") && button("Connect"));
  address->setEditText(QString("127.0.0.1:%1").arg(server.serverPort()));
  w.findChild<QDoubleSpinBox*>("timeout")->setValue(0.4);
  call("slotConnect");
  yes("connected", waitFor([&] { return link->isOpen(); }));
  yes("buttons with connection", button("Send") && button("Disconnect"));

  query("*IDN?");
  yes("busy", !button("Send") && button("Stop"));
  yes("identification", waitFor([&] {
        return text() == "> *IDN?\n< QUCS,Test instrument,0,1.0";
      }));
  yes("text isn't stored", !button("Save as Dataset..."));

  count->setValue(5);
  interval->setValue(0.05);
  QElapsedTimer t;
  t.start();
  query("MEAS:VOLT?");
  yes("repetition", waitFor([&] { return text().contains("< +1.4E+00"); }) &&
                        t.elapsed() >= 190 && t.elapsed() < 1500);
  waitFor([&] { return button("Send"); });
  yes("number of repetitions",
      device.commands.count("MEAS:VOLT?") == 5 && button("Send"));
  bool ok = false;
  QMetaObject::invokeMethod(&w, "saveDataset", Q_RETURN_ARG(bool, ok),
                            Q_ARG(QString, dir + "time.dat"));
  const QByteArray d = read("time.dat");
  yes("dataset over time",
      ok && d.startsWith("<Qucs Dataset ") && d.contains("<indep time 5>") &&
          d.contains("<dep value time>\n  1.0") &&
          d.contains("  1.400000000000e+00\n</dep>"));

  count->setValue(1);
  query("TRAC?");
  waitFor([&] { return button("Send"); });
  QMetaObject::invokeMethod(&w, "saveDataset", Q_RETURN_ARG(bool, ok),
                            Q_ARG(QString, dir + "index.dat"));
  yes("dataset over index",
      ok && read("index.dat").contains(
                "<dep value index>\n  -1.050000000000e+01\n  "
                "-2.000000000000e+01\n  3.000000000000e-01\n</dep>"));

  query("CURV?");
  yes("binary data", waitFor([&] {
        return text().endsWith("< (10 bytes of binary data)");
      }));

  QFile script(dir + "script.txt");
  script.open(QIODevice::WriteOnly);
  script.write("// comment\nOUTP ON\n\nwait 150\nMEAS:VOLT?\nVOLT 2\n");
  script.close();
  device.commands.clear();
  t.start();
  QMetaObject::invokeMethod(&w, "runScript", Q_RETURN_ARG(bool, ok),
                            Q_ARG(QString, script.fileName()));
  waitFor([&] { return device.commands.size() == 3; });
  yes("script", ok && t.elapsed() >= 150 &&
                    device.commands == QList<QByteArray>{"OUTP ON",
                                                         "MEAS:VOLT?",
                                                         "VOLT 2"});
  waitFor([&] { return button("Send"); });
  for (int i = 0; i < 8; i++) {
    a.processEvents();
  }
  w.grab().save(dir + "instruments.png");

  count->setValue(3);
  query("DEAF?");
  yes("time limit", waitFor([&] {
        return text().endsWith("! No answer to \"DEAF?\".");
      }));
  yes("no further repetition", button("Send") && link->isOpen());
  count->setValue(1000);
  interval->setValue(0);
  query("MEAS:VOLT?");
  waitFor([&] { return device.commands.count("MEAS:VOLT?") > 20; });
  call("slotStop");
  const int n = device.commands.count("MEAS:VOLT?");
  waitFor([] { return false; }, 100);
  yes("stopped", device.commands.count("MEAS:VOLT?") <= n + 1);

  count->setValue(1);
  query("DEAF?");
  waitFor([&] { return device.commands.last() == "DEAF?"; });
  socket->close();
  yes("connection lost", waitFor([&] { return !link->isOpen(); }) &&
                             text().contains("closed the connection") &&
                             button("Connect"));
  server.close();
  call("slotConnect");
  yes("connection refused",
      waitFor([&] { return text().contains("refused"); }) && button("Connect"));
  address->setEditText("host:port");
  call("slotConnect");
  yes("invalid address", text().endsWith("address is not valid."));

  // serial port
  if (ScpiConnection::hasSerial()) {
    const int master = posix_openpt(O_RDWR | O_NOCTTY);
    grantpt(master);
    unlockpt(master);
    termios settings;
    tcgetattr(master, &settings);
    cfmakeraw(&settings);
    tcsetattr(master, TCSANOW, &settings);
    device.commands.clear();
    device.write = [=](const QByteArray& x) {
      if (::write(master, x.constData(), x.size()) != x.size()) {
        printf("FAIL cannot write\n");
      }
    };
    QSocketNotifier notifier(master, QSocketNotifier::Read);
    QObject::connect(&notifier, &QSocketNotifier::activated, [&] {
      char x[256];
      const int size = ::read(master, x, sizeof(x));
      if (size > 0) {
        device.input(QByteArray(x, size));
      } else {
        notifier.setEnabled(false);
      }
    });
    w.findChild<QComboBox*>("interface")->setCurrentIndex(1);
    address->setEditText(ptsname(master));
    call("slotConnect");
    yes("serial port opened", link->isOpen());
    log->clear();
    query("*IDN?");
    yes("identification", waitFor([&] {
          return text() == "> *IDN?\n< QUCS,Test instrument,0,1.0";
        }));
    query("CURV?");
    yes("binary data", waitFor([&] {
          return text().endsWith("< (10 bytes of binary data)");
        }));
    call("slotConnect");
    yes("serial port closed", !link->isOpen() && button("Connect"));
    address->setEditText("/dev/missing");
    call("slotConnect");
    yes("missing port", text().contains("! ") && !link->isOpen());
  }
  printf("failures: %d\n", bad);
  return bad != 0;
}
