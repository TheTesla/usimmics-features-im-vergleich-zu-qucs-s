/*
 * qucscompdesign.cpp - main window of the component designer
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

#include "componentfunc.h"
#include "qucscompdesign.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDoubleValidator>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>

#include <cmath>

static const double PI = 3.14159265358979323846;

struct Unit {
  const char* name;
  double factor;
};

static const std::vector<Unit> LengthUnits = {
    {"um", 1e-6}, {"mm", 1e-3},     {"cm", 1e-2},
    {"m", 1.0},   {"mil", 25.4e-6}, {"in", 25.4e-3}};
static const std::vector<Unit> FrequencyUnits = {
    {"Hz", 1.0}, {"kHz", 1e3}, {"MHz", 1e6}, {"GHz", 1e9}};
static const std::vector<Unit> ResistivityUnits = {{"Ohm m", 1.0}};
static const std::vector<Unit> NoUnits;

// Writes a number with four significant digits and a prefix.
static QString toString(double value, const QString& unit) {
  static const char* prefix[] = {"f", "p", "n", "u", "m", "", "k", "M", "G"};
  if (value == 0.0 || !std::isfinite(value)) {
    return QString::number(value) + " " + unit;
  }
  int index =
      5 + static_cast<int>(std::floor(std::log10(std::fabs(value)) / 3));
  index = qBound(0, index, 8);
  return QString::number(value * std::pow(10.0, 3 * (5 - index)), 'g', 4) +
         " " + prefix[index] + unit;
}

QucsCompDesign::QucsCompDesign() : updating(false) {
  QWidget* centralWidget = new QWidget(this);
  setCentralWidget(centralWidget);

  setWindowIcon(QPixmap(":/bitmaps/big.qucs.xpm"));
  setWindowTitle("Qucs Component Designer " PACKAGE_VERSION);

  // --------  create menubar  -------------------
  QMenu* fileMenu   = new QMenu(tr("&File"), this);
  QAction* fileQuit = new QAction(tr("&Quit"), this);
  fileQuit->setShortcut(QKeySequence::Quit);
  connect(fileQuit, SIGNAL(triggered(bool)), SLOT(slotQuit()));
  fileMenu->addAction(fileQuit);

  QMenu* helpMenu   = new QMenu(tr("&Help"), this);
  QAction* helpHelp = new QAction(tr("&Help"), this);
  helpHelp->setShortcut(Qt::Key_F1);
  connect(helpHelp, SIGNAL(triggered(bool)), SLOT(slotHelpIntro()));
  helpMenu->addAction(helpHelp);
  QAction* helpAbout = new QAction(tr("&About"), this);
  connect(helpAbout, SIGNAL(triggered(bool)), SLOT(slotHelpAbout()));
  helpMenu->addAction(helpAbout);
  helpMenu->addSeparator();
  QAction* helpAboutQt = new QAction(tr("About Qt..."), this);
  connect(helpAboutQt, SIGNAL(triggered(bool)), SLOT(slotHelpAboutQt()));
  helpMenu->addAction(helpAboutQt);

  menuBar()->addMenu(fileMenu);
  menuBar()->addSeparator();
  menuBar()->addMenu(helpMenu);

  // --------  left side: component  -------------
  createComponents();

  QGroupBox* typeGroup    = new QGroupBox(tr("Component"));
  QVBoxLayout* typeLayout = new QVBoxLayout(typeGroup);
  typeBox                 = new QComboBox();
  for (const Component& c : components) {
    typeBox->addItem(c.name);
  }
  typeLayout->addWidget(typeBox);
  picture = new QLabel();
  picture->setStyleSheet("background-color: white;");
  picture->setAlignment(Qt::AlignCenter);
  typeLayout->addWidget(picture, 1);

  // --------  right side: parameters and results  -------------
  QGroupBox* inputGroup    = new QGroupBox(tr("Parameters"));
  QGridLayout* inputLayout = new QGridLayout(inputGroup);
  inputLayout->setSpacing(3);
  QDoubleValidator* validator = new QDoubleValidator(this);
  validator->setLocale(QLocale::C);
  validator->setBottom(0.0);
  for (int i = 0; i < MaxRows; i++) {
    rows[i].label = new QLabel();
    rows[i].edit  = new QLineEdit();
    rows[i].edit->setValidator(validator);
    rows[i].unit = new QComboBox();
    inputLayout->addWidget(rows[i].label, i, 0);
    inputLayout->addWidget(rows[i].edit, i, 1);
    inputLayout->addWidget(rows[i].unit, i, 2);
    connect(rows[i].edit, SIGNAL(textChanged(const QString&)),
            SLOT(slotCalculate()));
    connect(rows[i].unit, SIGNAL(currentIndexChanged(int)),
            SLOT(slotCalculate()));
  }

  QGroupBox* resultGroup    = new QGroupBox(tr("Results"));
  QHBoxLayout* resultLayout = new QHBoxLayout(resultGroup);
  resultNames               = new QLabel();
  resultValues              = new QLabel();
  resultNames->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  resultValues->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  resultValues->setTextInteractionFlags(Qt::TextSelectableByMouse);
  resultLayout->addWidget(resultNames);
  resultLayout->addWidget(resultValues, 1);

  copyButton = new QPushButton(tr("Put into Clipboard"));
  connect(copyButton, SIGNAL(clicked()), SLOT(slotToClipboard()));

  QVBoxLayout* right = new QVBoxLayout();
  right->addWidget(inputGroup);
  right->addWidget(resultGroup, 1);
  right->addWidget(copyButton);

  QHBoxLayout* all = new QHBoxLayout(centralWidget);
  all->addWidget(typeGroup);
  all->addLayout(right, 1);

  connect(typeBox, SIGNAL(currentIndexChanged(int)),
          SLOT(slotTypeChanged(int)));
  slotTypeChanged(0);
}

QucsCompDesign::~QucsCompDesign() {}

// ************************************************************
// Defines all components with their parameters and their calculation.
void QucsCompDesign::createComponents() {
  using namespace component;
  const Parameter rho = {tr("Resistivity"), Resistivity, "1.72e-8", 0};
  const Parameter er  = {tr("Relative Permittivity"), Permittivity, "9.8", 0};
  auto line           = [](const QString& name, const QString& value) {
    return name + "\t" + value;
  };
  auto coil = [=](Results& r, double wireLength) {
    r.lines << line(tr("Inductance"), toString(r.inductance, "H"))
            << line(tr("DC Resistance"), toString(r.resistance, "Ohm"))
            << line(tr("Wire Length"), toString(wireLength, "m"));
    if (!(r.inductance > 0.0)) {
      r.error = tr("Sizes are not possible.");
    }
  };

  components.push_back(
      {tr("Cylindrical Coil"),
       "coil_cylinder",
       {{tr("Number of Turns N"), Number, "20", 0},
        {tr("Coil Diameter D"), Length, "5", 1},
        {tr("Coil Length L"), Length, "8", 1},
        {tr("Wire Diameter d"), Length, "0.2", 1},
        rho,
        {tr("Frequency"), Frequency, "1", 2}},
       [=](const std::vector<double>& p) {
         Results r;
         const double length = solenoidWireLength(p[0], p[1], p[2]);
         const double gap    = p[2] / p[0] - p[3];
         r.inductance        = solenoidInductance(p[0], p[1], p[2], p[3]);
         r.resistance        = wireResistance(length, p[3], p[4]);
         coil(r, length);
         if (gap < 0.0 || p[3] >= p[1]) {
           r.error = tr("Turns don't fit into the coil length.");
         }
         const double rs = wireResistance(length, p[3], p[4], p[5]);
         const double c  = solenoidCapacitance(p[1], p[2]);
         r.lines << line(tr("Gap between Wires"), toString(gap, "m"))
                 << line(tr("Resistance with Skin Effect"), toString(rs, "Ohm"))
                 << line(tr("Quality Factor (upper Limit)"),
                         QString::number(2.0 * PI * p[5] * r.inductance / rs,
                                         'g', 4))
                 << line(tr("Parasitic Capacitance"), toString(c, "F"))
                 << line(tr("Self-Resonance"),
                         toString(0.5 / PI / sqrt(r.inductance * c), "Hz"));
         return r;
       }});

  components.push_back(
      {tr("Conical Coil"),
       "coil_cone",
       {{tr("Number of Turns N"), Integer, "20", 0},
        {tr("Small Diameter D1"), Length, "2", 1},
        {tr("Big Diameter D2"), Length, "10", 1},
        {tr("Coil Length L"), Length, "8", 1},
        {tr("Wire Diameter d"), Length, "0.2", 1},
        rho},
       [=](const std::vector<double>& p) {
         Results r;
         const double length = conicalWireLength(p[0], p[1], p[2], p[3]);
         const double gap    = hypot(p[3], 0.5 * (p[2] - p[1])) / p[0] - p[4];
         r.inductance =
             conicalInductance(static_cast<int>(p[0]), p[1], p[2], p[3], p[4]);
         r.resistance = wireResistance(length, p[4], p[5]);
         coil(r, length);
         r.lines << line(tr("Gap between Wires"), toString(gap, "m"));
         if (gap < 0.0 || p[4] >= p[1]) {
           r.error = tr("Turns don't fit into the coil length.");
         }
         return r;
       }});

  components.push_back({tr("Wide Multi-Layer Coil"),
                        "coil_bundle",
                        {{tr("Number of Turns N"), Number, "50", 0},
                         {tr("Coil Diameter D"), Length, "50", 1},
                         {tr("Wire Diameter d"), Length, "0.2", 1},
                         rho},
                        [=](const std::vector<double>& p) {
                          Results r;
                          const double length = PI * p[0] * p[1];
                          r.inductance = bundleInductance(p[0], p[1], p[2]);
                          r.resistance = wireResistance(length, p[2], p[3]);
                          coil(r, length);
                          if (4.0 * p[2] * sqrt(p[0] / PI) > p[1]) {
                            r.error = tr("Bundle is too thick.");
                          }
                          return r;
                        }});

  for (bool square : {false, true}) {
    components.push_back(
        {square ? tr("Square Spiral Coil") : tr("Round Spiral Coil"),
         square ? "coil_square" : "coil_spiral",
         {{tr("Number of Turns N"), Number, "5", 0},
          {tr("Outer Diameter D"), Length, "25", 1},
          {tr("Inner Diameter A"), Length, "5", 1},
          {tr("Track Width W"), Length, "0.5", 1},
          {tr("Metal Thickness t"), Length, "20", 0},
          rho},
         [=](const std::vector<double>& p) {
           Results r;
           const double length =
               (square ? 4.0 : PI) * p[0] * 0.5 * (p[1] + p[2]);
           r.inductance = spiralInductance(p[0], p[1], p[2], square);
           r.resistance = p[5] * length / (p[3] * p[4]);
           coil(r, length);
           if (p[1] <= p[2]) {
             r.error = tr("Outer diameter must be bigger than inner one.");
           } else if (p[0] > 1.0) {
             const double gap =
                 (0.5 * (p[1] - p[2]) - p[0] * p[3]) / (p[0] - 1.0);
             r.lines << line(tr("Gap between Tracks"), toString(gap, "m"));
             if (gap < 0.0) {
               r.error = tr("Turns don't fit between the diameters.");
             }
           }
           return r;
         }});
  }

  components.push_back(
      {tr("Plate Capacitor"),
       "cap_plate",
       {{tr("Width W"), Length, "10", 1},
        {tr("Length L"), Length, "20", 1},
        {tr("Height h"), Length, "1", 1},
        {tr("Metal Thickness t"), Length, "5", 0},
        er},
       [=](const std::vector<double>& p) {
         Results r;
         r.capacitance = plateCapacitance(p[0], p[1], p[2], p[3], p[4], true);
         r.lines << line(tr("Capacitance"), toString(r.capacitance, "F"))
                 << line(tr("without Fringing Field"),
                         toString(plateCapacitance(p[0], p[1], p[2], p[3], p[4],
                                                   false),
                                  "F"));
         return r;
       }});

  components.push_back(
      {tr("Parallel Strips Capacitor"),
       "cap_strips",
       {{tr("Width W"), Length, "10", 1},
        {tr("Length L"), Length, "20", 1},
        {tr("Gap G"), Length, "1", 1},
        er},
       [=](const std::vector<double>& p) {
         Results r;
         r.capacitance = stripsCapacitance(p[0], p[1], p[2], p[3]);
         r.lines << line(tr("Capacitance"), toString(r.capacitance, "F"));
         return r;
       }});

  components.push_back(
      {tr("Interdigital Capacitor"),
       "cap_interdigital",
       {{tr("Number of Fingers"), Integer, "4", 0},
        {tr("Finger Width W"), Length, "0.4", 1},
        {tr("Finger Length L"), Length, "1", 1},
        {tr("Gap between Fingers S"), Length, "0.4", 1},
        {tr("Substrate Height h"), Length, "1", 1},
        er},
       [=](const std::vector<double>& p) {
         Results r;
         r.capacitance = interdigitalCapacitance(static_cast<int>(p[0]), p[1],
                                                 p[2], p[3], p[4], p[5]);
         r.lines << line(tr("Capacitance"), toString(r.capacitance, "F"));
         if (p[0] < 2.0) {
           r.error = tr("At least two fingers are needed.");
         }
         return r;
       }});

  components.push_back(
      {tr("Rectangular Cavity"),
       "cavity_box",
       {{tr("Inner Width x"), Length, "20", 1},
        {tr("Inner Height y"), Length, "10", 1},
        {tr("Inner Length z"), Length, "40", 1},
        {tr("Relative Permittivity"), Permittivity, "1", 0},
        rho},
       [=](const std::vector<double>& p) {
         Results r;
         for (const Resonance& m :
              rectangularCavity(p[0], p[1], p[2], p[3], 10)) {
           r.lines << line(m.mode, toString(m.frequency, "Hz"));
         }
         r.lines << line(
             tr("Quality Factor of lowest Mode"),
             QString::number(rectangularCavityQ(p[0], p[1], p[2], p[3], p[4]),
                             'g', 4));
         return r;
       }});

  components.push_back(
      {tr("Cylindrical Cavity"),
       "cavity_cylinder",
       {{tr("Inner Diameter D"), Length, "20", 1},
        {tr("Inner Length L"), Length, "20", 1},
        {tr("Relative Permittivity"), Permittivity, "1", 0}},
       [=](const std::vector<double>& p) {
         Results r;
         for (const Resonance& m : cylindricalCavity(p[0], p[1], p[2], 10)) {
           r.lines << line(m.mode, toString(m.frequency, "Hz"));
         }
         return r;
       }});
}

// ************************************************************
// Shows the parameters of the chosen component.
void QucsCompDesign::slotTypeChanged(int index) {
  if (index < 0) {
    return;
  }
  updating           = true;
  const Component& c = components[index];
  picture->setPixmap(QPixmap(":/bitmaps/" + c.picture + ".png"));

  for (int i = 0; i < MaxRows; i++) {
    const bool used = i < static_cast<int>(c.parameters.size());
    rows[i].unit->clear();
    if (used) {
      const Parameter& p             = c.parameters[i];
      const std::vector<Unit>* units = &NoUnits;
      if (p.kind == Length) {
        units = &LengthUnits;
      } else if (p.kind == Frequency) {
        units = &FrequencyUnits;
      } else if (p.kind == Resistivity) {
        units = &ResistivityUnits;
      }
      for (const Unit& u : *units) {
        rows[i].unit->addItem(u.name, u.factor);
      }
      rows[i].unit->setCurrentIndex(p.unit);
      rows[i].label->setText(p.name + ":");
      rows[i].edit->setText(p.value);
    }
    rows[i].label->setVisible(used);
    rows[i].edit->setVisible(used);
    rows[i].unit->setVisible(used && rows[i].unit->count() > 0);
  }
  updating = false;
  slotCalculate();
}

// ************************************************************
void QucsCompDesign::slotCalculate() {
  if (updating) {
    return;
  }
  const Component& c = components[typeBox->currentIndex()];
  std::vector<double> values;
  results = Results();
  for (size_t i = 0; i < c.parameters.size(); i++) {
    bool ok      = false;
    double value = rows[i].edit->text().toDouble(&ok);
    if (rows[i].unit->count() > 0) {
      value *= rows[i].unit->currentData().toDouble();
    }
    const Kind kind = c.parameters[i].kind;
    if (!ok || !(value > 0.0) || !std::isfinite(value)) {
      results.error = tr("All values must be positive.");
    } else if (kind == Permittivity && value < 1.0) {
      results.error = tr("Permittivity must not be less than one.");
    } else if (kind == Number && value < 1.0) {
      results.error = tr("Number of turns must not be less than one.");
    } else if (kind == Integer &&
               (value != std::floor(value) || value > 1000)) {
      results.error = tr("An integer number up to 1000 is needed.");
    }
    values.push_back(value);
  }
  if (results.error.isEmpty()) {
    results = c.calculate(values);
  }

  const bool valid = results.error.isEmpty();
  QStringList names, texts;
  if (valid) {
    for (const QString& line : results.lines) {
      names << line.section('\t', 0, 0) + ":";
      texts << line.section('\t', 1);
    }
  } else {
    names << "<font color=\"#FF0000\">" + results.error + "</font>";
  }
  resultNames->setText(names.join('\n'));
  resultValues->setText(texts.join('\n'));
  copyButton->setEnabled(
      valid && (results.inductance > 0.0 || results.capacitance > 0.0));
}

// ************************************************************
// Puts the component as schematic into the clipboard.
void QucsCompDesign::slotToClipboard() {
  QString s = "<Qucs Schematic " PACKAGE_VERSION ">\n<Components>\n";
  if (results.inductance > 0.0) {
    s += QStringLiteral(
             "<L L1 1 100 100 -26 10 0 0 \"%1H\" 1 \"\" 0>\n"
             "<R R1 1 160 100 -26 15 0 0 \"%2 Ohm\" 1 \"26.85\" 0 \"0.0\" 0 "
             "\"0.0\" 0 \"26.85\" 0 \"US\" 0>\n")
             .arg(results.inductance)
             .arg(results.resistance);
  } else {
    s += QStringLiteral("<C C1 1 100 100 -26 17 0 0 \"%1F\" 1 \"\" 0 "
                        "\"neutral\" 0>\n")
             .arg(results.capacitance);
  }
  s += "</Components>\n<Wires>\n</Wires>\n<Diagrams>\n</Diagrams>\n"
       "<Paintings>\n</Paintings>\n";
  QApplication::clipboard()->setText(s);
}

// ************************************************************
void QucsCompDesign::slotHelpIntro() {
  QMessageBox::information(
      this, tr("Help"),
      tr("This program calculates coils, capacitors and cavity resonators "
         "from their mechanical sizes. The results are updated with each "
         "change. A coil or a capacitor can be copied into the clipboard and "
         "inserted into a schematic.\n\n"
         "Coil diameters are measured between the middle of the wires. The "
         "quality factor doesn't include the proximity effect, so the real one "
         "is lower."));
}

// ************************************************************
void QucsCompDesign::slotHelpAbout() {
  QMessageBox::about(
      this, tr("About..."),
      "Qucs Component Designer " PACKAGE_VERSION "\n" +
          tr("Calculation of coils, capacitors and cavity resonators") +
          "\n\nThis is free software; see the source for copying conditions."
          "\nThere is NO warranty; not even for MERCHANTABILITY or "
          "\nFITNESS FOR A PARTICULAR PURPOSE.");
}

// ************************************************************
void QucsCompDesign::slotHelpAboutQt() {
  QMessageBox::aboutQt(this, tr("About Qt"));
}

// ************************************************************
void QucsCompDesign::slotQuit() {
  qApp->quit();
}
