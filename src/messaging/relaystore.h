// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
// Store-and-forward for messages whose recipient is offline: the sender seals the message to
// the recipient's key and signs it, any online peer may carry the sealed blob, the recipient
// opens it, checks the sender's signature against the key it already trusts, and drops
// duplicates. The carrier cannot read, alter or forge it.
#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>

class lmcCrypto;

struct RelayInner {
  QString from;
  QString name;           // sender display name at send time (display only)
  QString to;
  qint64 timestamp = 0;   // ms since epoch, set by the sender
  qint64 mid = 0;         // sender's message id (dedupe key together with `from`)
  QByteArray fromKey;     // sender public key PEM
  QByteArray payload;     // the original message XML (UTF-8)
};

namespace RelayEnvelope {

constexpr qint64 kMaxAgeMs = 3LL * 24 * 3600 * 1000;
constexpr qint64 kMaxFutureMs = 5LL * 60 * 1000;
constexpr int kMaxPayload = 48 * 1024;

//  Sealed blob for `to`, or empty on failure.
QByteArray build(lmcCrypto& sender, const QByteArray& recipientKeyPem, const QString& from, const QString& fromName,
                 const QString& to, qint64 timestampMs, qint64 mid, const QByteArray& payload);

//  Opens a blob addressed to `myId`. `trustedKeyHash` is the hex SHA-256 of the sender's PEM as
//  remembered from an earlier direct session; an unknown (empty) or different value is rejected.
bool open(lmcCrypto& recipient, const QByteArray& sealed, const QString& myId, qint64 nowMs,
          const QString& trustedKeyHash, RelayInner* out, QString* reason = nullptr);

QString keyHash(const QByteArray& pem);

}  // namespace RelayEnvelope

//  Holder side: bounded in-memory mailbox of sealed blobs per recipient.
class RelayStore {
public:
  static constexpr int kMaxTotal = 200;
  static constexpr int kMaxPerRecipient = 50;
  static constexpr int kMaxBlob = 96 * 1024;
  static constexpr qint64 kTtlMs = 3LL * 24 * 3600 * 1000;

  bool add(const QString& to, const QByteArray& blob, qint64 nowMs);  // false: refused (limits / duplicate)
  QList<QByteArray> pending(const QString& to, qint64 nowMs);          // purges expired first
  void remove(const QString& to, const QByteArray& blobHash);
  static QByteArray hashOf(const QByteArray& blob);
  int count() const;
  int count(const QString& to) const;

private:
  struct Item {
    QByteArray blob;
    QByteArray hash;
    qint64 at;
  };
  void purge(qint64 nowMs);
  QHash<QString, QList<Item>> items;
};
