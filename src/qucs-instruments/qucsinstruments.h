/*
 * qucsinstruments.h - main window of the instrument control
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef QUCSINSTRUMENTS_H
#define QUCSINSTRUMENTS_H

#include <QElapsedTimer>
#include <QFont>
#include <QMainWindow>
#include <QString>
#include <QTimer>

#include <vector>

#include "scpiconnection.h"

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

struct tQucsSettings {
  int x, y; // position of main window
  QFont font;
  QString LangDir;
  QString Language;
};

extern struct tQucsSettings QucsSettings;

class QucsInstruments : public QMainWindow {
  Q_OBJECT
public:
  QucsInstruments();
  ~QucsInstruments();

public slots:
  bool runScript(const QString& name);
  bool saveDataset(const QString& name);

private slots:
  void slotInterface(int);
  void slotSearch();
  void slotConnect();
  void slotConnected();
  void slotDisconnected();
  void slotSend();
  void slotRepeat();
  void slotStop();
  void slotSent(const QString&);
  void slotReceived(const QString&, const QByteArray&);
  void slotFailed(const QString&);
  void slotFinished();
  void slotGroup(int);
  void slotRunScript();
  void slotSaveDataset();
  void slotClear();
  void slotHelpIntro();
  void slotHelpAbout();
  void slotHelpAboutQt();
  void slotQuit();

private:
  struct Measurement {
    double time; // since the first one
    std::vector<double> values;
  };

  ScpiConnection connection;
  QComboBox* interfaceBox;
  QComboBox* addressBox;
  QPushButton* searchButton;
  QLabel* rateLabel;
  QComboBox* rateBox;
  QComboBox* terminatorBox;
  QDoubleSpinBox* timeoutBox;
  QPushButton* connectButton;
  QComboBox* commandBox;
  QSpinBox* countBox;
  QDoubleSpinBox* intervalBox;
  QPushButton* sendButton;
  QPushButton* scriptButton;
  QPushButton* stopButton;
  QPushButton* saveButton;
  QPlainTextEdit* log;
  QComboBox* groupBox;
  QListWidget* commandList;

  std::vector<Measurement> data;
  QElapsedTimer clock;
  QTimer repeatTimer;
  int remaining; // number of repetitions
  bool connecting;

  void updateButtons();
};

#endif // QUCSINSTRUMENTS_H
