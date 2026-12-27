/*
 * scpiconnection.h - communication with measurement instruments
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef SCPICONNECTION_H
#define SCPICONNECTION_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

class QIODevice;

/*
 * Sends SCPI commands one after the other. A command with a question mark is
 * a query, the next command is sent after its answer. "wait 500" doesn't send
 * anything, but delays the next command (in milliseconds).
 */
class ScpiConnection : public QObject {
  Q_OBJECT
public:
  explicit ScpiConnection(QObject* parent = nullptr);
  ~ScpiConnection();

  void openNetwork(const QString& host, quint16 port);
  void openSerial(const QString& name, int baudRate);
  void close();
  bool isOpen() const { return opened; }

  void setTimeout(int milliseconds) { timer.setInterval(milliseconds); }
  void setTerminator(const QByteArray& text) { terminator = text; }

  void send(const QStringList& commands);
  void stop();
  bool isBusy() const { return !queue.isEmpty() || waiting; }

  static bool hasSerial();
  static QStringList serialPorts();

  /* Removes one complete answer from the buffer, returns false if there is
   * none. It ends with a line feed or is a block of binary data. */
  static bool takeAnswer(QByteArray& buffer, QByteArray& answer);

signals:
  void connected();
  void disconnected();
  void sent(const QString& command);
  void received(const QString& command, const QByteArray& answer);
  void failed(const QString& message);
  void finished();

private slots:
  void slotOpened();
  void slotClosed();
  void slotRead();
  void slotNext();
  void slotTimeout();

private:
  QIODevice* device;
  bool opened;
  bool waiting; // for an answer or for the end of a delay
  QString query;
  QStringList queue;
  QByteArray buffer;
  QByteArray terminator;
  QTimer timer; // time limit of answers
  QTimer delay;

  void fail(const QString& message);
};

#endif // SCPICONNECTION_H
