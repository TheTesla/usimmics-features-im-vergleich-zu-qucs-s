/*
 * qucscompdesign.h - main window of the component designer
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef QUCSCOMPDESIGN_H
#define QUCSCOMPDESIGN_H

#include <QFont>
#include <QMainWindow>
#include <QString>
#include <QStringList>

#include <functional>
#include <vector>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;

struct tQucsSettings {
  int x, y; // position of main window
  QFont font;
  QString LangDir;
  QString Language;
};

extern struct tQucsSettings QucsSettings;

class QucsCompDesign : public QMainWindow {
  Q_OBJECT
public:
  QucsCompDesign();
  ~QucsCompDesign();

private slots:
  void slotTypeChanged(int);
  void slotCalculate();
  void slotToClipboard();
  void slotHelpIntro();
  void slotHelpAbout();
  void slotHelpAboutQt();
  void slotQuit();

private:
  enum Kind { Number, Integer, Length, Frequency, Resistivity, Permittivity };

  struct Parameter {
    QString name;
    Kind kind;
    QString value;
    int unit; // index of default unit
  };

  struct Results {
    QStringList lines;      // name and value, separated by tabulator
    double inductance  = 0; // component for the clipboard
    double capacitance = 0;
    double resistance  = 0;
    QString error;
  };

  struct Component {
    QString name;
    QString picture;
    std::vector<Parameter> parameters;
    std::function<Results(const std::vector<double>&)> calculate;
  };

  struct Row {
    QLabel* label;
    QLineEdit* edit;
    QComboBox* unit;
  };

  static const int MaxRows = 6;

  std::vector<Component> components;
  Row rows[MaxRows];
  QComboBox* typeBox;
  QLabel* picture;
  QLabel* resultNames;
  QLabel* resultValues;
  QPushButton* copyButton;
  Results results;
  bool updating;

  void createComponents();
};

#endif // QUCSCOMPDESIGN_H
