/*
 * qucsinstruments.cpp - main window of the instrument control
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "qucsinstruments.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QGridLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStatusBar>
#include <QTextStream>

#include <cmath>

static const quint16 DefaultPort = 5025; // SCPI without VXI-11

// ************************************************************
struct Command {
  const char* text;
  const char* description;
};
struct CommandGroup {
  const char* name;
  std::vector<Command> commands;
};

// Commands of IEEE 488.2 and of the SCPI-99 standard. The instruments support
// a part of them only.
static const std::vector<CommandGroup> CommandGroups = {
    {QT_TRANSLATE_NOOP("QucsInstruments", "General"),
     {{"*IDN?", QT_TRANSLATE_NOOP("QucsInstruments", "manufacturer and type")},
      {"*RST", QT_TRANSLATE_NOOP("QucsInstruments", "default settings")},
      {"*CLS", QT_TRANSLATE_NOOP("QucsInstruments", "delete all errors")},
      {"*OPC?", QT_TRANSLATE_NOOP("QucsInstruments", "wait until ready")},
      {"*TST?", QT_TRANSLATE_NOOP("QucsInstruments", "self-test")},
      {"SYST:ERR?", QT_TRANSLATE_NOOP("QucsInstruments", "next error")}}},
    {QT_TRANSLATE_NOOP("QucsInstruments", "Multimeter"),
     {{"MEAS:VOLT:DC?", QT_TRANSLATE_NOOP("QucsInstruments", "DC voltage")},
      {"MEAS:VOLT:AC?", QT_TRANSLATE_NOOP("QucsInstruments", "AC voltage")},
      {"MEAS:CURR:DC?", QT_TRANSLATE_NOOP("QucsInstruments", "DC current")},
      {"MEAS:RES?", QT_TRANSLATE_NOOP("QucsInstruments", "resistance")},
      {"MEAS:FRES?",
       QT_TRANSLATE_NOOP("QucsInstruments", "resistance with four wires")},
      {"MEAS:FREQ?", QT_TRANSLATE_NOOP("QucsInstruments", "frequency")},
      {"READ?",
       QT_TRANSLATE_NOOP("QucsInstruments", "measure with present settings")}}},
    {QT_TRANSLATE_NOOP("QucsInstruments", "Power Supply"),
     {{"VOLT 3.3", QT_TRANSLATE_NOOP("QucsInstruments", "set voltage")},
      {"CURR 0.1", QT_TRANSLATE_NOOP("QucsInstruments", "set current limit")},
      {"OUTP ON", QT_TRANSLATE_NOOP("QucsInstruments", "switch on")},
      {"OUTP OFF", QT_TRANSLATE_NOOP("QucsInstruments", "switch off")},
      {"MEAS:VOLT?", QT_TRANSLATE_NOOP("QucsInstruments", "output voltage")},
      {"MEAS:CURR?", QT_TRANSLATE_NOOP("QucsInstruments", "output current")}}},
    {QT_TRANSLATE_NOOP("QucsInstruments", "Signal Generator"),
     {{"FREQ 1e9", QT_TRANSLATE_NOOP("QucsInstruments", "frequency in Hz")},
      {"POW -10 dBm", QT_TRANSLATE_NOOP("QucsInstruments", "output power")},
      {"OUTP ON", QT_TRANSLATE_NOOP("QucsInstruments", "switch on")},
      {"OUTP OFF", QT_TRANSLATE_NOOP("QucsInstruments", "switch off")}}},
    {QT_TRANSLATE_NOOP("QucsInstruments", "Spectrum Analyzer"),
     {{"FREQ:STAR 1e6", QT_TRANSLATE_NOOP("QucsInstruments", "start in Hz")},
      {"FREQ:STOP 3e9", QT_TRANSLATE_NOOP("QucsInstruments", "stop in Hz")},
      {"BAND 100e3",
       QT_TRANSLATE_NOOP("QucsInstruments", "resolution bandwidth in Hz")},
      {"INIT:CONT OFF", QT_TRANSLATE_NOOP("QucsInstruments", "single sweep")},
      {"INIT;*OPC?",
       QT_TRANSLATE_NOOP("QucsInstruments", "sweep and wait for its end")},
      {"FORM ASC", QT_TRANSLATE_NOOP("QucsInstruments", "data as text")},
      {"TRAC? TRACE1",
       QT_TRANSLATE_NOOP("QucsInstruments", "read the curve")}}}};

// ************************************************************
QucsInstruments::QucsInstruments()
    : connection(this), remaining(0), connecting(false) {
  setWindowIcon(QPixmap(":/bitmaps/big.qucs.xpm"));
  setWindowTitle("Qucs Instrument Control " PACKAGE_VERSION);

  QMenu* fileMenu = menuBar()->addMenu(tr("&File"));
  fileMenu->addAction(tr("&Run Script..."), QKeySequence::Open, this,
                      SLOT(slotRunScript()));
  fileMenu->addAction(tr("&Save as Dataset..."), QKeySequence::Save, this,
                      SLOT(slotSaveDataset()));
  fileMenu->addSeparator();
  fileMenu->addAction(tr("E&xit"), QKeySequence(Qt::CTRL | Qt::Key_Q), this,
                      SLOT(slotQuit()));

  QMenu* helpMenu = menuBar()->addMenu(tr("&Help"));
  helpMenu->addAction(tr("Help..."), QKeySequence(Qt::Key_F1), this,
                      SLOT(slotHelpIntro()));
  helpMenu->addAction(tr("&About QucsInstruments..."), this,
                      SLOT(slotHelpAbout()));
  helpMenu->addAction(tr("About Qt..."), this, SLOT(slotHelpAboutQt()));

  QWidget* main = new QWidget(this);
  setCentralWidget(main);
  QGridLayout* all = new QGridLayout(main);

  // ...........................................................
  QGroupBox* connectionGroup = new QGroupBox(tr("Connection"));
  QGridLayout* grid          = new QGridLayout(connectionGroup);
  interfaceBox               = new QComboBox;
  interfaceBox->setObjectName("interface");
  interfaceBox->addItem(tr("Network"));
  interfaceBox->addItem(tr("Serial Port"));
  addressBox = new QComboBox;
  addressBox->setObjectName("address");
  addressBox->setEditable(true);
  searchButton = new QPushButton(tr("Search"));
  rateLabel    = new QLabel(tr("Baud Rate:"));
  rateBox      = new QComboBox;
  rateBox->addItems({"1200", "2400", "4800", "9600", "19200", "38400", "57600",
                     "115200", "230400", "460800", "921600"});
  rateBox->setCurrentText("9600");
  terminatorBox = new QComboBox;
  terminatorBox->addItem("LF", QByteArray("\n"));
  terminatorBox->addItem("CR LF", QByteArray("\r\n"));
  terminatorBox->addItem("CR", QByteArray("\r"));
  timeoutBox = new QDoubleSpinBox;
  timeoutBox->setObjectName("timeout");
  timeoutBox->setRange(0.1, 600.0);
  timeoutBox->setValue(5.0);
  timeoutBox->setSuffix(" s");
  connectButton = new QPushButton(tr("Connect"));
  grid->addWidget(new QLabel(tr("Interface:")), 0, 0);
  grid->addWidget(interfaceBox, 0, 1);
  grid->addWidget(new QLabel(tr("Address:")), 0, 2);
  grid->addWidget(addressBox, 0, 3);
  grid->addWidget(searchButton, 0, 4);
  grid->addWidget(connectButton, 0, 5);
  grid->addWidget(new QLabel(tr("End of Command:")), 1, 0);
  grid->addWidget(terminatorBox, 1, 1);
  grid->addWidget(new QLabel(tr("Time Limit:")), 1, 2);
  grid->addWidget(timeoutBox, 1, 3);
  grid->addWidget(rateLabel, 1, 4);
  grid->addWidget(rateBox, 1, 5);
  grid->setColumnStretch(3, 1);
  all->addWidget(connectionGroup, 0, 0, 1, 2);

  // ...........................................................
  QGroupBox* controlGroup = new QGroupBox(tr("Control"));
  grid                    = new QGridLayout(controlGroup);
  commandBox              = new QComboBox;
  commandBox->setObjectName("command");
  commandBox->setEditable(true);
  commandBox->setInsertPolicy(QComboBox::NoInsert);
  commandBox->setCurrentText("*IDN?");
  sendButton = new QPushButton(tr("Send"));
  countBox   = new QSpinBox;
  countBox->setObjectName("count");
  countBox->setRange(1, 1000000);
  intervalBox = new QDoubleSpinBox;
  intervalBox->setObjectName("interval");
  intervalBox->setDecimals(3);
  intervalBox->setRange(0.0, 86400.0);
  intervalBox->setValue(1.0);
  intervalBox->setSuffix(" s");
  grid->addWidget(new QLabel(tr("Command:")), 0, 0);
  grid->addWidget(commandBox, 0, 1, 1, 4);
  grid->addWidget(sendButton, 0, 5);
  grid->addWidget(new QLabel(tr("Number:")), 1, 0);
  grid->addWidget(countBox, 1, 1);
  grid->addWidget(new QLabel(tr("Interval:")), 1, 2);
  grid->addWidget(intervalBox, 1, 3);
  scriptButton = new QPushButton(tr("Run Script..."));
  stopButton   = new QPushButton(tr("Stop"));
  grid->addWidget(scriptButton, 1, 4);
  grid->addWidget(stopButton, 1, 5);
  log = new QPlainTextEdit;
  log->setObjectName("log");
  log->setReadOnly(true);
  log->setMaximumBlockCount(10000);
  log->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
  log->setMinimumSize(420, 220);
  grid->addWidget(log, 2, 0, 1, 6);
  QPushButton* clearButton = new QPushButton(tr("Clear"));
  saveButton               = new QPushButton(tr("Save as Dataset..."));
  grid->addWidget(clearButton, 3, 0);
  grid->addWidget(saveButton, 3, 4, 1, 2);
  grid->setColumnStretch(1, 1);
  grid->setColumnStretch(3, 1);
  all->addWidget(controlGroup, 1, 0);

  // ...........................................................
  QGroupBox* listGroup    = new QGroupBox(tr("SCPI Commands"));
  QVBoxLayout* listLayout = new QVBoxLayout(listGroup);
  groupBox                = new QComboBox;
  for (const CommandGroup& g : CommandGroups) {
    groupBox->addItem(tr(g.name));
  }
  commandList = new QListWidget;
  commandList->setObjectName("commands");
  commandList->setMinimumWidth(280);
  listLayout->addWidget(groupBox);
  listLayout->addWidget(commandList);
  all->addWidget(listGroup, 1, 1);
  all->setColumnStretch(0, 1);

  connect(interfaceBox, SIGNAL(currentIndexChanged(int)),
          SLOT(slotInterface(int)));
  connect(searchButton, SIGNAL(clicked()), SLOT(slotSearch()));
  connect(connectButton, SIGNAL(clicked()), SLOT(slotConnect()));
  connect(sendButton, SIGNAL(clicked()), SLOT(slotSend()));
  connect(commandBox->lineEdit(), SIGNAL(returnPressed()), SLOT(slotSend()));
  connect(scriptButton, SIGNAL(clicked()), SLOT(slotRunScript()));
  connect(stopButton, SIGNAL(clicked()), SLOT(slotStop()));
  connect(clearButton, SIGNAL(clicked()), SLOT(slotClear()));
  connect(saveButton, SIGNAL(clicked()), SLOT(slotSaveDataset()));
  connect(groupBox, SIGNAL(currentIndexChanged(int)), SLOT(slotGroup(int)));
  connect(commandList, &QListWidget::itemActivated, this,
          [=](QListWidgetItem* item) {
            commandBox->setCurrentText(item->data(Qt::UserRole).toString());
            commandBox->setFocus();
          });

  connect(&connection, SIGNAL(connected()), SLOT(slotConnected()));
  connect(&connection, SIGNAL(disconnected()), SLOT(slotDisconnected()));
  connect(&connection, SIGNAL(sent(QString)), SLOT(slotSent(QString)));
  connect(&connection, SIGNAL(received(QString, QByteArray)),
          SLOT(slotReceived(QString, QByteArray)));
  connect(&connection, SIGNAL(failed(QString)), SLOT(slotFailed(QString)));
  connect(&connection, SIGNAL(finished()), SLOT(slotFinished()));
  repeatTimer.setSingleShot(true);
  repeatTimer.setTimerType(Qt::PreciseTimer);
  connect(&repeatTimer, SIGNAL(timeout()), SLOT(slotRepeat()));

  slotGroup(0);
  slotInterface(0);
  updateButtons();
}

QucsInstruments::~QucsInstruments() {
  connection.disconnect(this);
}

// ************************************************************
void QucsInstruments::updateButtons() {
  const bool open = connection.isOpen();
  const bool busy = connection.isBusy() || remaining > 0;
  connectButton->setText(open || connecting ? tr("Disconnect") : tr("Connect"));
  for (QWidget* w :
       std::initializer_list<QWidget*>{interfaceBox, addressBox, searchButton,
                                       rateBox, terminatorBox, timeoutBox}) {
    w->setEnabled(!open && !connecting);
  }
  sendButton->setEnabled(open && !busy);
  scriptButton->setEnabled(open && !busy);
  stopButton->setEnabled(open && busy);
  saveButton->setEnabled(!data.empty());
}

void QucsInstruments::slotInterface(int index) {
  const bool serial = index == 1;
  rateLabel->setVisible(serial);
  rateBox->setVisible(serial);
  searchButton->setVisible(serial);
  addressBox->clear();
  if (serial) {
    slotSearch();
  } else {
    addressBox->setEditText(QString("192.168.0.1:%1").arg(DefaultPort));
  }
}

void QucsInstruments::slotSearch() {
  addressBox->clear();
  if (!ScpiConnection::hasSerial()) {
    statusBar()->showMessage(
        tr("This program was built without support of serial ports."));
    return;
  }
  addressBox->addItems(ScpiConnection::serialPorts());
  statusBar()->showMessage(
      tr("%n serial port(s) found.", nullptr, addressBox->count()), 5000);
}

// ************************************************************
void QucsInstruments::slotConnect() {
  if (connection.isOpen() || connecting) {
    connecting = false;
    remaining  = 0;
    repeatTimer.stop();
    connection.close();
    updateButtons();
    return;
  }

  const QString address = addressBox->currentText().trimmed();
  connection.setTimeout(qRound(1000.0 * timeoutBox->value()));
  connection.setTerminator(terminatorBox->currentData().toByteArray());
  if (interfaceBox->currentIndex() == 1) {
    connection.openSerial(address, rateBox->currentText().toInt());
    return;
  }

  // An IPv6 address needs brackets in front of a port number.
  QString host          = address;
  bool ok               = true;
  int port              = DefaultPort;
  const qsizetype colon = address.lastIndexOf(':');
  if (address.startsWith('[')) {
    const qsizetype end = address.indexOf(']');
    host                = address.mid(1, end - 1);
    if (colon > end) {
      port = address.mid(colon + 1).toInt(&ok);
    }
    ok = ok && end > 0;
  } else if (address.count(':') == 1) {
    host = address.left(colon);
    port = address.mid(colon + 1).toInt(&ok);
  }
  if (!ok || host.isEmpty() || port < 1 || port > 65535) {
    slotFailed(tr("The address is not valid."));
    return;
  }
  connecting = true;
  statusBar()->showMessage(tr("Connecting..."));
  updateButtons();
  connection.openNetwork(host, static_cast<quint16>(port));
}

void QucsInstruments::slotConnected() {
  connecting = false;
  statusBar()->showMessage(tr("Connected."));
  updateButtons();
}

void QucsInstruments::slotDisconnected() {
  connecting = false;
  remaining  = 0;
  repeatTimer.stop();
  statusBar()->showMessage(tr("Disconnected."));
  updateButtons();
}

// ************************************************************
void QucsInstruments::slotSend() {
  const QString command = commandBox->currentText().trimmed();
  if (command.isEmpty() || !sendButton->isEnabled()) {
    return;
  }
  const int known = commandBox->findText(command, Qt::MatchFixedString |
                                                      Qt::MatchCaseSensitive);
  if (known < 0) {
    commandBox->insertItem(0, command);
  }
  commandBox->setCurrentText(command);
  data.clear();
  remaining = countBox->value();
  slotRepeat();
}

// Sends the command once.
void QucsInstruments::slotRepeat() {
  if (remaining <= 0) {
    return;
  }
  if (connection.isBusy()) {
    // The instrument is slower than the interval.
    repeatTimer.start(1);
    return;
  }
  remaining--;
  if (remaining > 0) {
    repeatTimer.start(qRound(1000.0 * intervalBox->value()));
  }
  connection.send({commandBox->currentText()});
  updateButtons();
}

void QucsInstruments::slotStop() {
  remaining = 0;
  repeatTimer.stop();
  connection.stop();
  updateButtons();
}

void QucsInstruments::slotSent(const QString& command) {
  log->appendPlainText("> " + command);
}

void QucsInstruments::slotReceived(const QString&, const QByteArray& answer) {
  bool binary = false;
  for (char c : answer) {
    const unsigned char code = static_cast<unsigned char>(c);
    binary                   = binary || (code < 32 && c != '\t' && c != '\r');
  }
  if (binary) {
    log->appendPlainText(tr("< (%1 bytes of binary data)").arg(answer.size()));
    return;
  }
  const QString text = QString::fromUtf8(answer);
  log->appendPlainText("< " + text);

  if (data.empty()) {
    clock.start();
  }
  Measurement m;
  m.time = 1e-3 * clock.elapsed();
  for (const QString& part : text.split(',')) {
    bool ok;
    const double value = part.trimmed().toDouble(&ok);
    if (!ok || !std::isfinite(value)) {
      return; // no measurement
    }
    m.values.push_back(value);
  }
  data.push_back(m);
}

void QucsInstruments::slotFailed(const QString& message) {
  connecting = false;
  remaining  = 0;
  repeatTimer.stop();
  log->appendPlainText("! " + message);
  statusBar()->showMessage(message);
  updateButtons();
}

void QucsInstruments::slotFinished() {
  updateButtons();
}

// ************************************************************
void QucsInstruments::slotGroup(int index) {
  commandList->clear();
  for (const Command& c : CommandGroups[index].commands) {
    QListWidgetItem* item = new QListWidgetItem(
        QString("%1  (%2)").arg(c.text, tr(c.description)), commandList);
    item->setData(Qt::UserRole, QString(c.text));
  }
}

void QucsInstruments::slotClear() {
  log->clear();
  if (!connection.isBusy()) {
    data.clear();
  }
  updateButtons();
}

// ************************************************************
// Sends all lines of a file. Lines beginning with "//" are comments.
bool QucsInstruments::runScript(const QString& name) {
  QFile file(name);
  if (!connection.isOpen() || connection.isBusy() || remaining > 0 ||
      !file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    return false;
  }
  QStringList commands;
  QTextStream stream(&file);
  while (!stream.atEnd()) {
    const QString line = stream.readLine().trimmed();
    if (!line.isEmpty() && !line.startsWith("//")) {
      commands << line;
    }
  }
  data.clear();
  connection.send(commands);
  updateButtons();
  return true;
}

void QucsInstruments::slotRunScript() {
  if (!scriptButton->isEnabled()) {
    return;
  }
  const QString name =
      QFileDialog::getOpenFileName(this, tr("Run Script"), QString(),
                                   tr("Text Files (*.txt);;All Files (*)"));
  if (!name.isEmpty() && !runScript(name)) {
    QMessageBox::critical(this, tr("Error"), tr("Cannot read the file."));
  }
}

// ************************************************************
// Several answers are written over the time, a single one over the index.
bool QucsInstruments::saveDataset(const QString& name) {
  if (data.empty()) {
    return false;
  }
  const size_t columns = data[0].values.size();
  for (const Measurement& m : data) {
    if (m.values.size() != columns) {
      return false; // different kinds of answers
    }
  }
  QFile file(name);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
    return false;
  }
  QTextStream stream(&file);
  stream.setRealNumberNotation(QTextStream::ScientificNotation);
  stream.setRealNumberPrecision(12);
  stream << "<Qucs Dataset " PACKAGE_VERSION ">\n";
  if (data.size() == 1) {
    stream << "<indep index " << columns << ">\n";
    for (size_t i = 0; i < columns; i++) {
      stream << "  " << static_cast<double>(i + 1) << "\n";
    }
    stream << "</indep>\n<dep value index>\n";
    for (double value : data[0].values) {
      stream << "  " << value << "\n";
    }
    stream << "</dep>\n";
  } else {
    stream << "<indep time " << data.size() << ">\n";
    for (const Measurement& m : data) {
      stream << "  " << m.time << "\n";
    }
    stream << "</indep>\n";
    for (size_t i = 0; i < columns; i++) {
      stream << "<dep value";
      if (columns > 1) {
        stream << i + 1;
      }
      stream << " time>\n";
      for (const Measurement& m : data) {
        stream << "  " << m.values[i] << "\n";
      }
      stream << "</dep>\n";
    }
  }
  stream.flush();
  return stream.status() == QTextStream::Ok && file.error() == QFile::NoError;
}

void QucsInstruments::slotSaveDataset() {
  if (data.empty()) {
    return;
  }
  const QString name = QFileDialog::getSaveFileName(this, tr("Save as Dataset"),
                                                    "measurement.dat",
                                                    tr("Qucs Dataset (*.dat)"));
  if (!name.isEmpty() && !saveDataset(name)) {
    QMessageBox::critical(
        this, tr("Error"),
        tr("Cannot write the file, or the answers have different sizes."));
  }
}

// ************************************************************
void QucsInstruments::slotHelpIntro() {
  QMessageBox::information(
      this, tr("Help"),
      tr("This program controls measurement instruments with SCPI commands.\n\n"
         "Network: enter the host name or IP address and the port, usually "
         "5025. Serial port: choose the same baud rate as in the instrument, "
         "it uses 8 data bits, no parity and 1 stop bit. GPIB instruments need "
         "an adapter with network or serial port.\n\n"
         "The program waits for an answer after each command with a question "
         "mark. A script is a text file with one command per line. \"wait "
         "500\" makes a break of 500 ms and lines beginning with // are "
         "comments.\n\n"
         "The numbers received by the last command or script can be saved as "
         "dataset and be used in the diagrams of Qucs-S."));
}

void QucsInstruments::slotHelpAbout() {
  QMessageBox::about(
      this, tr("About..."),
      "Qucs Instrument Control " PACKAGE_VERSION "\n" +
          tr("Remote control of measurement instruments") +
          "\n\nThis is free software; see the source for copying conditions."
          "\nThere is NO warranty; not even for MERCHANTABILITY or "
          "\nFITNESS FOR A PARTICULAR PURPOSE.");
}

void QucsInstruments::slotHelpAboutQt() {
  QMessageBox::aboutQt(this, tr("About Qt"));
}

void QucsInstruments::slotQuit() {
  qApp->quit();
}
