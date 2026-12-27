/*
 * scpiconnection.cpp - communication with measurement instruments
 *
 * Copyright (C) 2026 Qucs-S contributors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "scpiconnection.h"

#include <QTcpSocket>

#ifdef HAVE_SERIALPORT
#include <QSerialPort>
#include <QSerialPortInfo>
#endif

ScpiConnection::ScpiConnection(QObject* parent)
    : QObject(parent), device(nullptr), opened(false), waiting(false),
      terminator("\n") {
  timer.setSingleShot(true);
  timer.setInterval(5000);
  delay.setSingleShot(true);
  connect(&timer, SIGNAL(timeout()), SLOT(slotTimeout()));
  connect(&delay, SIGNAL(timeout()), SLOT(slotNext()));
}

ScpiConnection::~ScpiConnection() {
  // Nobody wants to know about it anymore.
  blockSignals(true);
  close();
}

// ************************************************************
bool ScpiConnection::hasSerial() {
#ifdef HAVE_SERIALPORT
  return true;
#else
  return false;
#endif
}

QStringList ScpiConnection::serialPorts() {
  QStringList list;
#ifdef HAVE_SERIALPORT
  for (const QSerialPortInfo& info : QSerialPortInfo::availablePorts()) {
    list << info.portName();
  }
#endif
  return list;
}

// ************************************************************
void ScpiConnection::openNetwork(const QString& host, quint16 port) {
  close();
  QTcpSocket* socket = new QTcpSocket(this);
  device             = socket;
  connect(socket, SIGNAL(connected()), SLOT(slotOpened()));
  connect(socket, SIGNAL(disconnected()), SLOT(slotClosed()));
  connect(socket, SIGNAL(readyRead()), SLOT(slotRead()));
  connect(socket, &QTcpSocket::errorOccurred, this,
          [=](QAbstractSocket::SocketError error) {
            if (error != QAbstractSocket::RemoteHostClosedError) {
              fail(socket->errorString());
              close();
            }
          });
  timer.start();
  socket->connectToHost(host, port);
}

void ScpiConnection::openSerial(const QString& name, int baudRate) {
  close();
#ifdef HAVE_SERIALPORT
  QSerialPort* port = new QSerialPort(name, this);
  device            = port;
  port->setBaudRate(baudRate);
  connect(port, SIGNAL(readyRead()), SLOT(slotRead()));
  if (!port->open(QIODevice::ReadWrite)) {
    fail(port->errorString());
    close();
    return;
  }
  // After opening, otherwise this is called for the same error again.
  connect(port, &QSerialPort::errorOccurred, this,
          [=](QSerialPort::SerialPortError error) {
            if (error == QSerialPort::ResourceError) {
              fail(port->errorString());
              close();
            }
          });
  slotOpened();
#else
  Q_UNUSED(name);
  Q_UNUSED(baudRate);
  fail(tr("This program was built without support of serial ports."));
#endif
}

void ScpiConnection::close() {
  const bool wasOpen = opened;
  stop();
  opened = false;
  if (device != nullptr) {
    device->disconnect(this);
    device->close();
    device->deleteLater();
    device = nullptr;
  }
  if (wasOpen) {
    emit disconnected();
  }
}

void ScpiConnection::slotOpened() {
  timer.stop();
  buffer.clear();
  opened = true;
  emit connected();
}

void ScpiConnection::slotClosed() {
  if (waiting) {
    fail(tr("The instrument closed the connection."));
  }
  close();
}

// ************************************************************
void ScpiConnection::send(const QStringList& commands) {
  for (const QString& command : commands) {
    if (!command.trimmed().isEmpty()) {
      queue << command.trimmed();
    }
  }
  if (!waiting) {
    slotNext();
  }
}

// Discards all commands that weren't sent yet.
void ScpiConnection::stop() {
  queue.clear();
  waiting = false;
  timer.stop();
  delay.stop();
}

void ScpiConnection::slotNext() {
  waiting = false;
  if (!opened) {
    queue.clear();
    return;
  }
  if (queue.isEmpty()) {
    emit finished();
    return;
  }

  const QString command = queue.takeFirst();
  if (command.startsWith("wait ", Qt::CaseInsensitive)) {
    waiting = true;
    delay.start(qMax(0, command.mid(5).toInt()));
    return;
  }

  if (command.contains('?')) {
    // An answer that came too late belongs to an old query.
    buffer.clear();
    query = command;
    timer.start();
  } else {
    // Continue later in order to keep the program responding.
    delay.start(0);
  }
  waiting = true;
  device->write(command.toUtf8() + terminator);
  emit sent(command);
}

void ScpiConnection::slotRead() {
  buffer += device->readAll();
  if (!timer.isActive()) {
    return;
  }
  QByteArray answer;
  if (takeAnswer(buffer, answer)) {
    timer.stop();
    emit received(query, answer);
    // The receiver may have closed the connection.
    if (waiting) {
      slotNext();
    }
  } else {
    timer.start(); // big answers take their time
  }
}

void ScpiConnection::slotTimeout() {
  if (!opened) {
    fail(tr("The instrument cannot be reached."));
    close();
    return;
  }
  fail(tr("No answer to \"%1\".").arg(query));
}

void ScpiConnection::fail(const QString& message) {
  stop();
  emit failed(message);
}

// ************************************************************
bool ScpiConnection::takeAnswer(QByteArray& buffer, QByteArray& answer) {
  // binary data according to IEEE 488.2: '#', number of digits, size, data
  if (buffer.startsWith('#') && buffer.size() > 1 && buffer[1] >= '1' &&
      buffer[1] <= '9') {
    const int digits = buffer[1] - '0';
    bool ok          = false;
    const qint64 size =
        buffer.size() < 2 + digits ? 0 : buffer.mid(2, digits).toLongLong(&ok);
    if (buffer.size() < 2 + digits) {
      return false;
    }
    if (ok) {
      // The line feed at the end belongs to the answer.
      if (buffer.size() < 2 + digits + size + 1) {
        return false;
      }
      answer = buffer.mid(2 + digits, size);
      buffer.remove(0, 2 + digits + size);
      if (buffer.startsWith('\r')) {
        buffer.remove(0, 1);
      }
      if (buffer.startsWith('\n')) {
        buffer.remove(0, 1);
      }
      return true;
    }
  } else if (buffer == "#") {
    return false;
  }

  const qsizetype end = buffer.indexOf('\n');
  if (end < 0) {
    return false;
  }
  answer = buffer.left(end);
  buffer.remove(0, end + 1);
  if (answer.endsWith('\r')) {
    answer.chop(1);
  }
  return true;
}
