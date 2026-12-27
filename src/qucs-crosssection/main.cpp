/*
 * main.cpp - start of the cross section calculator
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

#include <stdlib.h>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QMessageBox>
#include <QSettings>
#include <QString>
#include <QTextStream>
#include <QTranslator>

#include "qucscrosssection.h"

struct tQucsSettings QucsSettings;

// #########################################################################
// Loads the settings file and stores the settings.
bool loadSettings() {
  QSettings settings("qucs", "qucs_s");
  settings.beginGroup("QucsCrossSection");
  if (settings.contains("x")) {
    QucsSettings.x = settings.value("x").toInt();
  }
  if (settings.contains("y")) {
    QucsSettings.y = settings.value("y").toInt();
  }
  settings.endGroup();
  if (settings.contains("font")) {
    QucsSettings.font.fromString(settings.value("font").toString());
  }
  if (settings.contains("Language")) {
    QucsSettings.Language = settings.value("Language").toString();
  }

  return true;
}

// #########################################################################
// Saves the settings in the settings file.
bool saveApplSettings(QucsCrossSection* qucs) {
  QSettings settings("qucs", "qucs_s");
  settings.beginGroup("QucsCrossSection");
  settings.setValue("x", qucs->x());
  settings.setValue("y", qucs->y());
  settings.endGroup();
  return true;
}

int main(int argc, char** argv) {
  QApplication a(argc, argv);

  // apply default settings
  QucsSettings.x = 200;
  QucsSettings.y = 100;

  // is application relocated?
  char* var = getenv("QUCSDIR");
  QDir QucsDir;
  if (var != NULL) {
    QucsDir            = QDir(var);
    QString QucsDirStr = QucsDir.canonicalPath();
    QucsSettings.LangDir =
        QDir::toNativeSeparators(QucsDirStr + "/share/" QUCS_NAME "/lang/");
  } else {
    QString QucsApplicationPath = QCoreApplication::applicationDirPath();
#ifdef __APPLE__
    QucsDir = QDir(QucsApplicationPath.section("/bin", 0, 0));
#else
    QucsDir = QDir(QucsApplicationPath);
    QucsDir.cdUp();
#endif
    QucsSettings.LangDir = QucsDir.canonicalPath() + "/share/qucs/lang/";
  }

  loadSettings();

  QTranslator tor(0);
  QString lang = QucsSettings.Language;
  if (lang.isEmpty()) {
    lang = QString(QLocale::system().name());
  }
  static_cast<void>(
      tor.load(QStringLiteral("qucs_") + lang, QucsSettings.LangDir));
  a.installTranslator(&tor);

  QucsCrossSection* qucs = new QucsCrossSection();
  qucs->raise();
  qucs->move(QucsSettings.x, QucsSettings.y); // position before "show" !!!
  qucs->show();
  int result = a.exec();
  saveApplSettings(qucs);
  return result;
}
