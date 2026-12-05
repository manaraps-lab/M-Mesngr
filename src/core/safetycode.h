// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
//  Short code both people can read aloud to be sure nobody sits between them: it is derived from the two
//  public keys, ordered so that both devices compute the same text.
#ifndef SAFETYCODE_H
#define SAFETYCODE_H

#include <QByteArray>
#include <QCryptographicHash>
#include <QString>
#include <QStringList>

namespace SafetyCode {

//  Five groups of four digits, e.g. "0412 9981 3350 7746 0128". Empty when either key is missing.
inline QString compute(const QByteArray& keyA, const QByteArray& keyB) {
  if(keyA.isEmpty() || keyB.isEmpty())
    return QString();
  const QByteArray ha = QCryptographicHash::hash(keyA, QCryptographicHash::Sha256);
  const QByteArray hb = QCryptographicHash::hash(keyB, QCryptographicHash::Sha256);
  const bool aFirst = ha <= hb;
  const QByteArray digest = QCryptographicHash::hash((aFirst ? ha + hb : hb + ha), QCryptographicHash::Sha256);
  QStringList groups;
  for(int i = 0; i < 5; i++) {
    const quint32 v = (quint32(quint8(digest[i * 4])) << 24) | (quint32(quint8(digest[i * 4 + 1])) << 16) |
                      (quint32(quint8(digest[i * 4 + 2])) << 8) | quint32(quint8(digest[i * 4 + 3]));
    groups << QStringLiteral("%1").arg(v % 10000, 4, 10, QLatin1Char('0'));
  }
  return groups.join(QLatin1Char(' '));
}

}  // namespace SafetyCode

#endif
