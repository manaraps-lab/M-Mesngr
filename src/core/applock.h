// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
//  Optional password asked when the program starts. Only a salted PBKDF2 hash is stored, never the password.
//  This keeps people away from the program window; it does not encrypt messages or files on disk.
#ifndef APPLOCK_H
#define APPLOCK_H

#include <QByteArray>
#include <QPasswordDigestor>
#include <QRandomGenerator>
#include <QString>
#include <QStringList>

#define IDS_APPLOCK "Security/AppLock"

namespace AppLock {

constexpr int kIterations = 150000;

//  "pbkdf2-sha256$<iterations>$<salt hex>$<hash hex>"
inline QString makeRecord(const QString& password, int iterations = kIterations) {
  QByteArray salt(16, 0);
  for(int i = 0; i < salt.size(); i++)
    salt[i] = char(QRandomGenerator::system()->generate() & 0xFF);
  const QByteArray h = QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(), salt, iterations, 32);
  return QStringLiteral("pbkdf2-sha256$%1$%2$%3").arg(iterations).arg(QString::fromLatin1(salt.toHex()), QString::fromLatin1(h.toHex()));
}

inline bool verify(const QString& password, const QString& record) {
  const QStringList p = record.split(QLatin1Char('$'));
  if(p.size() != 4 || p[0] != QLatin1String("pbkdf2-sha256"))
    return false;
  bool ok = false;
  const int iterations = p[1].toInt(&ok);
  if(!ok || iterations < 1000 || iterations > 5000000)
    return false;
  const QByteArray salt = QByteArray::fromHex(p[2].toLatin1());
  const QByteArray want = QByteArray::fromHex(p[3].toLatin1());
  if(salt.isEmpty() || want.size() != 32)
    return false;
  const QByteArray got = QPasswordDigestor::deriveKeyPbkdf2(QCryptographicHash::Sha256, password.toUtf8(), salt, iterations, 32);
  int diff = 0;   // constant time
  for(int i = 0; i < 32; i++)
    diff |= (quint8(got[i]) ^ quint8(want[i]));
  return diff == 0;
}

}  // namespace AppLock

#endif
