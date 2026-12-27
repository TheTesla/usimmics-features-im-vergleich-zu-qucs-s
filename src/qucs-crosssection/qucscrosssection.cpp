/*
 * qucscrosssection.cpp - main window of the cross section calculator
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

#include "qucscrosssection.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>

#include <algorithm>
#include <cmath>

static const double C0 = 299792458.0;
static const double DB = 8.685889638; // 20 / ln(10)

typedef FieldSolver FS;

// ************************************************************
CrossSectionView::CrossSectionView(QWidget* parent) : QWidget(parent) {
  setMinimumSize(420, 200);
}

void CrossSectionView::setShapes(const std::vector<FS::Shape>& list) {
  shapes = list;
  update();
}

void CrossSectionView::paintEvent(QPaintEvent*) {
  QPainter painter(this);
  painter.setRenderHint(QPainter::Antialiasing);
  painter.fillRect(rect(), QColor(240, 250, 255));

  QRectF area;
  for (const FS::Shape& s : shapes) {
    const double w = s.ellipse ? s.bottom : std::max(s.bottom, s.top);
    area |= QRectF(s.x - 0.5 * w, s.y, w, s.height);
  }
  if (area.isEmpty()) {
    return;
  }
  const double scale =
      0.92 * std::min(width() / area.width(), height() / area.height());
  auto point = [&](double x, double y) {
    return QPointF(0.5 * width() + scale * (x - area.center().x()),
                   0.5 * height() - scale * (y - area.center().y()));
  };

  for (const FS::Shape& s : shapes) {
    QColor color;
    switch (s.material) {
    case FS::Dielectric:
      color = s.er > 1.0 ? QColor(150, 200, 150) : QColor(240, 250, 255);
      color = color.darker(100 + std::min(60, static_cast<int>(4.0 * s.er)));
      break;
    case FS::Ground:
      color = QColor(255, 165, 30);
      break;
    case FS::Signal1:
      color = QColor(220, 0, 0);
      break;
    case FS::Signal2:
      color = QColor(0, 60, 220);
      break;
    }
    // The outline keeps thin layers visible.
    painter.setPen(QPen(color.darker(120), 1.0));
    painter.setBrush(color);
    if (s.ellipse) {
      painter.drawEllipse(point(s.x, s.y + 0.5 * s.height),
                          0.5 * scale * s.bottom, 0.5 * scale * s.height);
    } else {
      painter.drawPolygon(QPolygonF(
          {point(s.x - 0.5 * s.bottom, s.y), point(s.x + 0.5 * s.bottom, s.y),
           point(s.x + 0.5 * s.top, s.y + s.height),
           point(s.x - 0.5 * s.top, s.y + s.height)}));
    }
  }
}

// ************************************************************
struct Example {
  const char* name;
  std::vector<FS::Shape> shapes; // sizes in mm
};

static const std::vector<Example> Examples = {
    {QT_TRANSLATE_NOOP("QucsCrossSection", "Microstrip Line"),
     {{FS::Ground, false, 0, -0.035, 10, 10, 0.035, 1, 0},
      {FS::Dielectric, false, 0, 0, 10, 10, 0.5, 4.5, 0.02},
      {FS::Signal1, false, 0, 0.5, 0.93, 0.87, 0.035, 1, 0}}},
    {QT_TRANSLATE_NOOP("QucsCrossSection", "Microstrip Line with Solder Mask"),
     {{FS::Ground, false, 0, -0.035, 10, 10, 0.035, 1, 0},
      {FS::Dielectric, false, 0, 0, 10, 10, 0.5, 4.5, 0.02},
      {FS::Dielectric, false, 0, 0.5, 10, 10, 0.02, 3.5, 0.025},
      {FS::Dielectric, false, 0, 0.52, 1.0, 0.94, 0.035, 3.5, 0.025},
      {FS::Signal1, false, 0, 0.5, 0.93, 0.87, 0.035, 1, 0}}},
    {QT_TRANSLATE_NOOP("QucsCrossSection", "Coupled Microstrip Lines"),
     {{FS::Ground, false, 0, -0.035, 10, 10, 0.035, 1, 0},
      {FS::Dielectric, false, 0, 0, 10, 10, 0.5, 4.5, 0.02},
      {FS::Signal1, false, -0.5, 0.5, 0.8, 0.8, 0.035, 1, 0},
      {FS::Signal2, false, 0.5, 0.5, 0.8, 0.8, 0.035, 1, 0}}},
    {QT_TRANSLATE_NOOP("QucsCrossSection", "Coplanar Line"),
     {{FS::Dielectric, false, 0, 0, 12, 12, 0.6, 9.8, 0.001},
      {FS::Ground, false, -3.2, 0.6, 5, 5, 0.01, 1, 0},
      {FS::Ground, false, 3.2, 0.6, 5, 5, 0.01, 1, 0},
      {FS::Signal1, false, 0, 0.6, 0.8, 0.8, 0.01, 1, 0}}},
    {QT_TRANSLATE_NOOP("QucsCrossSection", "Stripline off Center"),
     {{FS::Dielectric, false, 0, 0, 10, 10, 1.5, 4.5, 0.02},
      {FS::Ground, false, 0, -0.035, 10, 10, 0.035, 1, 0},
      {FS::Ground, false, 0, 1.5, 10, 10, 0.035, 1, 0},
      {FS::Signal1, false, 0, 0.5, 0.5, 0.45, 0.035, 1, 0}}},
    {QT_TRANSLATE_NOOP("QucsCrossSection", "Coaxial Cable"),
     {{FS::Ground, true, 0, 0, 4.0, 4.0, 4.0, 1, 0},
      {FS::Dielectric, true, 0, 0.5, 3.0, 3.0, 3.0, 2.25, 0.0004},
      {FS::Signal1, true, 0, 1.55, 0.9, 0.9, 0.9, 1, 0}}},
    {QT_TRANSLATE_NOOP("QucsCrossSection", "Ribbon Cable Pair"),
     {{FS::Dielectric, true, -0.635, 0, 0.9, 0.9, 0.9, 3.0, 0.02},
      {FS::Dielectric, true, 0.635, 0, 0.9, 0.9, 0.9, 3.0, 0.02},
      {FS::Dielectric, false, 0, 0.35, 0.6, 0.6, 0.2, 3.0, 0.02},
      {FS::Signal1, true, -0.635, 0.26, 0.38, 0.38, 0.38, 1, 0},
      {FS::Signal2, true, 0.635, 0.26, 0.38, 0.38, 0.38, 1, 0}}},
    {QT_TRANSLATE_NOOP("QucsCrossSection", "Wire above Ground"),
     {{FS::Ground, false, 0, -0.1, 30, 30, 0.1, 1, 0},
      {FS::Signal1, true, 0, 1.5, 1, 1, 1, 1, 0}}}};

// ************************************************************
QucsCrossSection::QucsCrossSection() : updating(false) {
  setWindowIcon(QPixmap(":/bitmaps/big.qucs.xpm"));
  setWindowTitle("Qucs Line Cross Section " PACKAGE_VERSION);

  QMenu* fileMenu = menuBar()->addMenu(tr("&File"));
  fileMenu->addAction(tr("&Open..."), QKeySequence::Open, this,
                      SLOT(slotOpen()));
  fileMenu->addAction(tr("&Save as..."), QKeySequence::Save, this,
                      SLOT(slotSave()));
  fileMenu->addSeparator();
  fileMenu->addAction(tr("E&xit"), QKeySequence(Qt::CTRL | Qt::Key_Q), this,
                      SLOT(slotQuit()));

  QMenu* helpMenu = menuBar()->addMenu(tr("&Help"));
  helpMenu->addAction(tr("Help..."), QKeySequence(Qt::Key_F1), this,
                      SLOT(slotHelpIntro()));
  helpMenu->addAction(tr("&About QucsCrossSection..."), this,
                      SLOT(slotHelpAbout()));
  helpMenu->addAction(tr("About Qt..."), this, SLOT(slotHelpAboutQt()));

  QWidget* main = new QWidget(this);
  setCentralWidget(main);
  QGridLayout* all = new QGridLayout(main);

  // ...........................................................
  QGroupBox* pictureGroup    = new QGroupBox(tr("Cross Section"));
  QVBoxLayout* pictureLayout = new QVBoxLayout(pictureGroup);
  view                       = new CrossSectionView;
  pictureLayout->addWidget(view);
  all->addWidget(pictureGroup, 0, 0);

  QGroupBox* shapeGroup = new QGroupBox(tr("Shapes (later ones cover others)"));
  QGridLayout* shapeGrid = new QGridLayout(shapeGroup);
  exampleBox             = new QComboBox;
  for (const Example& e : Examples) {
    exampleBox->addItem(tr(e.name));
  }
  exampleBox->setObjectName("example");
  shapeGrid->addWidget(new QLabel(tr("Example:")), 0, 0);
  shapeGrid->addWidget(exampleBox, 0, 1);
  unitBox = new QComboBox;
  unitBox->addItem("mm", 1e-3);
  unitBox->addItem("um", 1e-6);
  unitBox->addItem("mil", 25.4e-6);
  shapeGrid->addWidget(new QLabel(tr("Unit:")), 0, 2, Qt::AlignRight);
  shapeGrid->addWidget(unitBox, 0, 3);

  table = new QTableWidget(0, ColumnCount);
  table->setObjectName("shapes");
  table->setHorizontalHeaderLabels({tr("Material"), tr("Form"), tr("Middle x"),
                                    tr("Bottom y"), tr("Width below"),
                                    tr("Width above"), tr("Height"), tr("er"),
                                    tr("tan(d)")});
  table->setSelectionBehavior(QAbstractItemView::SelectRows);
  table->setSelectionMode(QAbstractItemView::SingleSelection);
  table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
  table->setMinimumSize(700, 200);
  shapeGrid->addWidget(table, 1, 0, 1, 4);

  QHBoxLayout* buttons = new QHBoxLayout;
  shapeGrid->addLayout(buttons, 2, 0, 1, 4);
  auto addButton = [&](const QString& text, const char* slot) {
    QPushButton* button = new QPushButton(text);
    connect(button, SIGNAL(clicked()), slot);
    buttons->addWidget(button);
  };
  addButton(tr("Add"), SLOT(slotAdd()));
  addButton(tr("Remove"), SLOT(slotRemove()));
  addButton(tr("Up"), SLOT(slotUp()));
  addButton(tr("Down"), SLOT(slotDown()));
  all->addWidget(shapeGroup, 1, 0, 1, 2);

  // ...........................................................
  QGroupBox* resultGroup  = new QGroupBox(tr("Calculation"));
  QGridLayout* resultGrid = new QGridLayout(resultGroup);
  frequencyEdit           = new QLineEdit("1");
  frequencyBox            = new QComboBox;
  frequencyBox->addItem("GHz", 1e9);
  frequencyBox->addItem("MHz", 1e6);
  frequencyBox->addItem("kHz", 1e3);
  lengthEdit      = new QLineEdit("10");
  resistivityEdit = new QLineEdit("1.72e-8");
  frequencyEdit->setObjectName("frequency");
  lengthEdit->setObjectName("length");
  resistivityEdit->setObjectName("resistivity");
  resultGrid->addWidget(new QLabel(tr("Frequency:")), 0, 0);
  resultGrid->addWidget(frequencyEdit, 0, 1);
  resultGrid->addWidget(frequencyBox, 0, 2);
  resultGrid->addWidget(new QLabel(tr("Line Length:")), 1, 0);
  resultGrid->addWidget(lengthEdit, 1, 1);
  resultGrid->addWidget(new QLabel(tr("(unit of shapes)")), 1, 2);
  resultGrid->addWidget(new QLabel(tr("Resistivity:")), 2, 0);
  resultGrid->addWidget(resistivityEdit, 2, 1);
  resultGrid->addWidget(new QLabel("Ohm m"), 2, 2);
  calculateButton = new QPushButton(tr("Calculate"));
  calculateButton->setDefault(true);
  resultGrid->addWidget(calculateButton, 3, 0, 1, 3);
  resultLabel = new QLabel;
  resultLabel->setObjectName("result");
  resultLabel->setTextFormat(Qt::RichText);
  resultLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  resultLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
  resultLabel->setMinimumSize(390, 200);
  resultGrid->addWidget(resultLabel, 4, 0, 1, 3);
  resultGrid->setRowStretch(4, 1);
  copyButton = new QPushButton(tr("Copy to Clipboard"));
  resultGrid->addWidget(copyButton, 5, 0, 1, 3);
  all->addWidget(resultGroup, 0, 1);
  all->setColumnStretch(0, 1);
  all->setRowStretch(0, 1);

  connect(exampleBox, SIGNAL(activated(int)), SLOT(slotExample(int)));
  connect(unitBox, SIGNAL(activated(int)), SLOT(slotChanged()));
  connect(frequencyBox, SIGNAL(activated(int)), SLOT(slotChanged()));
  for (QLineEdit* edit : {frequencyEdit, lengthEdit, resistivityEdit}) {
    connect(edit, SIGNAL(textChanged(QString)), SLOT(slotChanged()));
    connect(edit, SIGNAL(returnPressed()), SLOT(slotCalculate()));
  }
  connect(table, SIGNAL(cellChanged(int, int)), SLOT(slotChanged()));
  connect(calculateButton, SIGNAL(clicked()), SLOT(slotCalculate()));
  connect(copyButton, SIGNAL(clicked()), SLOT(slotToClipboard()));
  slotExample(0);
}

QucsCrossSection::~QucsCrossSection() {}

// ************************************************************
// Sizes are inserted without changing the unit.
void QucsCrossSection::insertRow(int row, const FS::Shape& s) {
  updating = true;
  table->insertRow(row);
  QComboBox* material = new QComboBox;
  material->addItems(
      {tr("Dielectric"), tr("Ground"), tr("Signal 1"), tr("Signal 2")});
  material->setCurrentIndex(s.material);
  QComboBox* form = new QComboBox;
  form->addItems({tr("Trapezoid"), tr("Ellipse")});
  form->setCurrentIndex(s.ellipse ? 1 : 0);
  table->setCellWidget(row, ColMaterial, material);
  table->setCellWidget(row, ColForm, form);
  const double values[] = {s.x, s.y, s.bottom, s.top, s.height, s.er, s.tand};
  for (int i = 0; i < ColumnCount - ColX; i++) {
    table->setItem(row, ColX + i,
                   new QTableWidgetItem(QString::number(values[i], 'g', 8)));
  }
  connect(material, SIGNAL(activated(int)), SLOT(slotChanged()));
  connect(form, SIGNAL(activated(int)), SLOT(slotChanged()));
  updating = false;
}

// ************************************************************
FS::Shape QucsCrossSection::shapeOf(int row, bool& valid) const {
  double v[ColumnCount] = {};
  valid                 = true;
  for (int i = ColX; i < ColumnCount; i++) {
    bool ok = false;
    v[i]    = table->item(row, i)->text().toDouble(&ok);
    valid   = valid && ok && std::isfinite(v[i]);
  }
  FS::Shape s;
  s.material = static_cast<FS::Material>(
      static_cast<QComboBox*>(table->cellWidget(row, ColMaterial))
          ->currentIndex());
  s.ellipse = static_cast<QComboBox*>(table->cellWidget(row, ColForm))
                  ->currentIndex() == 1;
  s.x      = v[ColX];
  s.y      = v[ColY];
  s.bottom = v[ColBottom];
  s.top    = v[ColTop];
  s.height = v[ColHeight];
  s.er     = v[ColEr];
  s.tand   = v[ColTand];
  valid    = valid && s.height > 0.0 && s.bottom >= 0.0;
  if (s.ellipse) {
    valid = valid && s.bottom > 0.0;
  } else {
    valid = valid && s.top >= 0.0 && s.bottom + s.top > 0.0;
  }
  if (s.material == FS::Dielectric) {
    valid = valid && s.er >= 1.0 && s.tand >= 0.0;
  }
  return s;
}

// ************************************************************
void QucsCrossSection::slotExample(int index) {
  table->setRowCount(0);
  unitBox->setCurrentIndex(0);
  for (const FS::Shape& s : Examples[index].shapes) {
    insertRow(table->rowCount(), s);
  }
  slotCalculate();
}

void QucsCrossSection::slotAdd() {
  const int row = table->currentRow();
  bool valid    = false;
  FS::Shape s   = {FS::Dielectric, false, 0, 0, 1, 1, 1, 1, 0};
  if (row >= 0) {
    s = shapeOf(row, valid);
  }
  insertRow(row < 0 ? table->rowCount() : row + 1, s);
  table->selectRow(row < 0 ? table->rowCount() - 1 : row + 1);
  slotChanged();
}

void QucsCrossSection::slotRemove() {
  if (table->currentRow() >= 0) {
    table->removeRow(table->currentRow());
    slotChanged();
  }
}

void QucsCrossSection::moveRow(int step) {
  const int row    = table->currentRow();
  const int target = row + step;
  if (row < 0 || target < 0 || target >= table->rowCount()) {
    return;
  }
  bool valid;
  const FS::Shape s = shapeOf(row, valid);
  table->removeRow(row);
  insertRow(target, s);
  table->selectRow(target);
  slotChanged();
}

void QucsCrossSection::slotUp() {
  moveRow(-1);
}

void QucsCrossSection::slotDown() {
  moveRow(1);
}

// ************************************************************
// Updates the picture and removes the outdated results.
void QucsCrossSection::slotChanged() {
  if (updating) {
    return;
  }
  std::vector<FS::Shape> shapes;
  for (int row = 0; row < table->rowCount(); row++) {
    bool valid;
    const FS::Shape s = shapeOf(row, valid);
    if (valid) {
      shapes.push_back(s);
    }
  }
  view->setShapes(shapes);
  resultLabel->clear();
  copyButton->setEnabled(false);
}

// ************************************************************
void QucsCrossSection::slotCalculate() {
  slotChanged();
  auto showError = [&](const QString& text) {
    resultLabel->setText("<font color=\"#FF0000\">" + text + "</font>");
  };

  const double unit = unitBox->currentData().toDouble();
  FieldSolver solver;
  for (int row = 0; row < table->rowCount(); row++) {
    bool valid;
    FS::Shape s = shapeOf(row, valid);
    if (!valid) {
      showError(tr("Shape %1 is not valid.").arg(row + 1));
      return;
    }
    s.x *= unit;
    s.y *= unit;
    s.bottom *= unit;
    s.top *= unit;
    s.height *= unit;
    solver.addShape(s);
  }
  bool ok1, ok2, ok3;
  const double frequency = frequencyEdit->text().toDouble(&ok1) *
                           frequencyBox->currentData().toDouble();
  const double length      = lengthEdit->text().toDouble(&ok2) * unit;
  const double resistivity = resistivityEdit->text().toDouble(&ok3);
  if (!ok1 || !ok2 || !ok3 || !(frequency > 0.0) || !(length > 0.0) ||
      !(resistivity >= 0.0)) {
    showError(tr("Frequency and length must be positive."));
    return;
  }

  QApplication::setOverrideCursor(Qt::WaitCursor);
  const FS::Error error = solver.calculate(frequency, resistivity);
  QApplication::restoreOverrideCursor();
  switch (error) {
  case FS::NoError:
    break;
  case FS::NoSignal:
    showError(tr("A shape made of \"Signal 1\" is needed."));
    return;
  case FS::NoReference:
    showError(tr("Ground or \"Signal 2\" is needed as return path."));
    return;
  case FS::ShortCircuit:
    showError(tr("Different conductors touch each other."));
    return;
  case FS::TooComplex:
    showError(tr("The cross section is too complex."));
    return;
  case FS::Failed:
    showError(tr("The calculation failed."));
    return;
  }

  QString text = "<table cellspacing=\"3\">";
  auto row     = [&](const QString& name, const QStringList& values) {
    text += "<tr><td>" + name + "</td>";
    for (const QString& v : values) {
      text += "<td align=\"right\">&nbsp;" + v + "</td>";
    }
    text += "</tr>";
  };
  auto num = [](double x) { return QString::number(x, 'g', 5); };
  auto deg = [&](const FS::Line& l) {
    return num(360.0 * frequency / C0 * sqrt(l.er_eff) * length);
  };

  if (solver.lines() == 1) {
    const FS::Line& l = solver.single;
    row(tr("Impedance"), {num(l.z0) + " Ohm"});
    row(tr("Effective Permittivity"), {num(l.er_eff)});
    row(tr("Electrical Length"), {deg(l) + " deg"});
    row(tr("Conductor Losses"), {num(DB * l.alpha_c) + " dB/m"});
    row(tr("Dielectric Losses"), {num(DB * l.alpha_d) + " dB/m"});
    row(tr("Capacitance"), {num(1e12 * solver.c[0][0]) + " pF/m"});
    row(tr("Inductance"), {num(1e9 * solver.l[0][0]) + " nH/m"});

    // The component has no permittivity, so use the electrical length.
    const double k = sqrt(l.er_eff);
    schematic = QStringLiteral("<TLIN Line1 1 100 100 -26 20 0 0 \"%1 Ohm\" 1 "
                               "\"%2 mm\" 1 \"%3 dB\" 0 \"26.85\" 0>\n")
                    .arg(l.z0)
                    .arg(1e3 * length * k)
                    .arg(DB * (l.alpha_c + l.alpha_d) / k);
  } else {
    if (solver.symmetrical()) {
      const FS::Line& e = solver.even;
      const FS::Line& o = solver.odd;
      row("", {tr("Even"), tr("Odd"), ""});
      row(tr("Impedance"), {num(e.z0), num(o.z0), "Ohm"});
      row(tr("Effective Permittivity"), {num(e.er_eff), num(o.er_eff), ""});
      row(tr("Electrical Length"), {deg(e), deg(o), "deg"});
      row(tr("Conductor Losses"),
          {num(DB * e.alpha_c), num(DB * o.alpha_c), "dB/m"});
      row(tr("Dielectric Losses"),
          {num(DB * e.alpha_d), num(DB * o.alpha_d), "dB/m"});
      row(tr("Differential Impedance"), {"", num(2.0 * o.z0), "Ohm"});
      row(tr("Common Mode Impedance"), {num(0.5 * e.z0), "", "Ohm"});
      schematic =
          QStringLiteral("<CTLIN Line1 1 100 100 -26 37 0 0 \"%1 Ohm\" 1 \"%2 "
                         "Ohm\" 1 \"%3 mm\" 1 \"%4\" 0 \"%5\" 0 \"%6 dB\" 0 "
                         "\"%7 dB\" 0 \"26.85\" 0>\n")
              .arg(e.z0)
              .arg(o.z0)
              .arg(1e3 * length)
              .arg(e.er_eff)
              .arg(o.er_eff)
              .arg(DB * (e.alpha_c + e.alpha_d))
              .arg(DB * (o.alpha_c + o.alpha_d));
    } else {
      row(tr("The lines are not equal."), {});
    }
    row("C11, C22, C12",
        {num(1e12 * solver.c[0][0]), num(1e12 * solver.c[1][1]),
         num(1e12 * solver.c[0][1]), "pF/m"});
    row("L11, L22, L12", {num(1e9 * solver.l[0][0]), num(1e9 * solver.l[1][1]),
                          num(1e9 * solver.l[0][1]), "nH/m"});
  }
  resultLabel->setText(text + "</table>");
  copyButton->setEnabled(solver.lines() == 1 || solver.symmetrical());
}

// ************************************************************
// Puts the component as schematic into the clipboard.
void QucsCrossSection::slotToClipboard() {
  QApplication::clipboard()->setText(
      "<Qucs Schematic " PACKAGE_VERSION ">\n<Components>\n" + schematic +
      "</Components>\n<Wires>\n</Wires>\n<Diagrams>\n</Diagrams>\n"
      "<Paintings>\n</Paintings>\n");
}

// ************************************************************
bool QucsCrossSection::save(const QString& name) {
  QSettings file(name, QSettings::IniFormat);
  file.clear();
  file.setValue("unit", unitBox->currentText());
  file.setValue("frequency", frequencyEdit->text());
  file.setValue("frequencyUnit", frequencyBox->currentText());
  file.setValue("length", lengthEdit->text());
  file.setValue("resistivity", resistivityEdit->text());
  file.beginWriteArray("shapes");
  for (int row = 0; row < table->rowCount(); row++) {
    file.setArrayIndex(row);
    file.setValue("material",
                  static_cast<QComboBox*>(table->cellWidget(row, ColMaterial))
                      ->currentIndex());
    file.setValue("form",
                  static_cast<QComboBox*>(table->cellWidget(row, ColForm))
                      ->currentIndex());
    QStringList values;
    for (int i = ColX; i < ColumnCount; i++) {
      values << table->item(row, i)->text();
    }
    file.setValue("values", values);
  }
  file.endArray();
  file.sync();
  return file.status() == QSettings::NoError;
}

bool QucsCrossSection::load(const QString& name) {
  QSettings file(name, QSettings::IniFormat);
  std::vector<FS::Shape> shapes;
  const int count = file.beginReadArray("shapes");
  for (int i = 0; i < count; i++) {
    file.setArrayIndex(i);
    const int material       = file.value("material", -1).toInt();
    const int form           = file.value("form", -1).toInt();
    const QStringList values = file.value("values").toStringList();
    if (material < 0 || material > FS::Signal2 || form < 0 || form > 1 ||
        values.size() != ColumnCount - ColX) {
      return false;
    }
    shapes.push_back(
        {static_cast<FS::Material>(material), form == 1, values[0].toDouble(),
         values[1].toDouble(), values[2].toDouble(), values[3].toDouble(),
         values[4].toDouble(), values[5].toDouble(), values[6].toDouble()});
  }
  file.endArray();
  if (file.status() != QSettings::NoError || shapes.empty()) {
    return false;
  }

  table->setRowCount(0);
  for (const FS::Shape& s : shapes) {
    insertRow(table->rowCount(), s);
  }
  unitBox->setCurrentText(file.value("unit", "mm").toString());
  frequencyBox->setCurrentText(file.value("frequencyUnit", "GHz").toString());
  frequencyEdit->setText(file.value("frequency", "1").toString());
  lengthEdit->setText(file.value("length", "10").toString());
  resistivityEdit->setText(file.value("resistivity", "1.72e-8").toString());
  slotCalculate();
  return true;
}

void QucsCrossSection::slotOpen() {
  const QString name = QFileDialog::getOpenFileName(
      this, tr("Open Cross Section"), QString(), tr("Cross Section (*.xsec)"));
  if (!name.isEmpty() && !load(name)) {
    QMessageBox::critical(this, tr("Error"), tr("Cannot read the file."));
  }
}

void QucsCrossSection::slotSave() {
  QString name =
      QFileDialog::getSaveFileName(this, tr("Save Cross Section"), "line.xsec",
                                   tr("Cross Section (*.xsec)"));
  if (!name.isEmpty() && !save(name)) {
    QMessageBox::critical(this, tr("Error"), tr("Cannot write the file."));
  }
}

// ************************************************************
void QucsCrossSection::slotHelpIntro() {
  QMessageBox::information(
      this, tr("Help"),
      tr("This program calculates transmission lines of any cross section with "
         "one or two signal conductors. The cross section consists of "
         "trapezoids and ellipses. If they overlap, the later one is used.\n\n"
         "Without ground, the second signal conductor is the return path.\n\n"
         "The calculation assumes quasi-TEM waves, so the cross section must "
         "be small compared to the wavelength. For the losses, the conductors "
         "must be thicker than the skin depth."));
}

void QucsCrossSection::slotHelpAbout() {
  QMessageBox::about(
      this, tr("About..."),
      "Qucs Line Cross Section " PACKAGE_VERSION "\n" +
          tr("Calculation of transmission lines with any cross section") +
          "\n\nThis is free software; see the source for copying conditions."
          "\nThere is NO warranty; not even for MERCHANTABILITY or "
          "\nFITNESS FOR A PARTICULAR PURPOSE.");
}

void QucsCrossSection::slotHelpAboutQt() {
  QMessageBox::aboutQt(this, tr("About Qt"));
}

void QucsCrossSection::slotQuit() {
  qApp->quit();
}
