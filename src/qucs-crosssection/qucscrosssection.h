/*
 * qucscrosssection.h - main window of the cross section calculator
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef QUCSCROSSSECTION_H
#define QUCSCROSSSECTION_H

#include <QFont>
#include <QMainWindow>
#include <QString>
#include <QWidget>

#include <vector>

#include "fieldsolver.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

struct tQucsSettings {
  int x, y; // position of main window
  QFont font;
  QString LangDir;
  QString Language;
};

extern struct tQucsSettings QucsSettings;

// Shows the cross section.
class CrossSectionView : public QWidget {
  Q_OBJECT
public:
  explicit CrossSectionView(QWidget* parent = nullptr);
  void setShapes(const std::vector<FieldSolver::Shape>& list);

protected:
  void paintEvent(QPaintEvent*) override;

private:
  std::vector<FieldSolver::Shape> shapes;
};

class QucsCrossSection : public QMainWindow {
  Q_OBJECT
public:
  QucsCrossSection();
  ~QucsCrossSection();

private slots:
  void slotExample(int);
  void slotAdd();
  void slotRemove();
  void slotUp();
  void slotDown();
  void slotChanged();
  void slotCalculate();
  void slotToClipboard();
  void slotOpen();
  void slotSave();
  void slotHelpIntro();
  void slotHelpAbout();
  void slotHelpAboutQt();
  void slotQuit();

private:
  enum Column {
    ColMaterial,
    ColForm,
    ColX,
    ColY,
    ColBottom,
    ColTop,
    ColHeight,
    ColEr,
    ColTand,
    ColumnCount
  };

  QTableWidget* table;
  CrossSectionView* view;
  QComboBox* exampleBox;
  QComboBox* unitBox;
  QLineEdit* frequencyEdit;
  QComboBox* frequencyBox;
  QLineEdit* lengthEdit;
  QLineEdit* resistivityEdit;
  QLabel* resultLabel;
  QPushButton* calculateButton;
  QPushButton* copyButton;
  QString schematic; // component for the clipboard
  bool updating;

  void insertRow(int row, const FieldSolver::Shape& shape);
  FieldSolver::Shape shapeOf(int row, bool& valid) const;
  void moveRow(int step);

public slots:
  bool load(const QString& name);
  bool save(const QString& name);
};

#endif // QUCSCROSSSECTION_H
