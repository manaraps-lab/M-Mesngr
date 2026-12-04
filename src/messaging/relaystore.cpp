// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "relaystore.h"

#include <QBuffer>
#include <QCryptographicHash>
#include <QDataStream>

#include "core/crypto.h"

namespace RelayEnvelope {

QString keyHash(const QByteArray& pem) {
  return QString::fromLatin1(QCryptographicHash::hash(pem, QCryptographicHash::Sha256).toHex());
}

static QByteArray signedBytes(const QString& to, const QString& from, const QString& name, qint64 ts, qint64 mid,
                              const QByteArray& payload) {
  QByteArray b("MANARA-RELAY1\n");
  b += to.toUtf8() + '\n' + from.toUtf8() + '\n' + name.toUtf8() + '\n' + QByteArray::number(ts) + '\n' + QByteArray::number(mid) + '\n';
  b += payload;
  return b;
}

QByteArray build(lmcCrypto& sender, const QByteArray& recipientKeyPem, const QString& from, const QString& fromName,
                 const QString& to, qint64 timestampMs, qint64 mid, const QByteArray& payload) {
  if(from.isEmpty() || to.isEmpty() || payload.isEmpty() || payload.size() > kMaxPayload ||
     sender.publicKey.isEmpty() || recipientKeyPem.isEmpty())
    return QByteArray();
  const QByteArray sig = sender.sign(signedBytes(to, from, fromName.left(64), timestampMs, mid, payload));
  if(sig.isEmpty())
    return QByteArray();
  QByteArray plain;
  QDataStream out(&plain, QIODevice::WriteOnly);
  out.setVersion(QDataStream::Qt_6_0);
  out << QByteArray("R1") << from << fromName.left(64) << to << timestampMs << mid << sender.publicKey << payload << sig;
  return lmcCrypto::sealTo(recipientKeyPem, plain);
}

bool open(lmcCrypto& recipient, const QByteArray& sealed, const QString& myId, qint64 nowMs,
          const QString& trustedKeyHash, RelayInner* out, QString* reason) {
  auto fail = [&](const char* why) {
    if(reason)
      *reason = QString::fromLatin1(why);
    return false;
  };
  const QByteArray plain = recipient.openSealed(sealed);
  if(plain.isEmpty())
    return fail("cannot open");
  QDataStream in(plain);
  in.setVersion(QDataStream::Qt_6_0);
  QByteArray magic, key, payload, sig;
  QString from, name, to;
  qint64 ts = 0, mid = 0;
  in >> magic >> from >> name >> to >> ts >> mid >> key >> payload >> sig;
  if(in.status() != QDataStream::Ok || magic != "R1" || !in.atEnd())
    return fail("malformed");
  if(to != myId)
    return fail("not for me");
  if(from.isEmpty() || from == myId)
    return fail("bad sender");
  if(payload.isEmpty() || payload.size() > kMaxPayload)
    return fail("bad payload");
  if(nowMs - ts > kMaxAgeMs || ts - nowMs > kMaxFutureMs)
    return fail("expired");
  if(trustedKeyHash.isEmpty() || keyHash(key) != trustedKeyHash)
    return fail("sender key not trusted");
  if(!lmcCrypto::verify(key, signedBytes(to, from, name, ts, mid, payload), sig))
    return fail("bad signature");
  if(out) {
    out->from = from;
    out->name = name;
    out->to = to;
    out->timestamp = ts;
    out->mid = mid;
    out->fromKey = key;
    out->payload = payload;
  }
  return true;
}

}  // namespace RelayEnvelope

QByteArray RelayStore::hashOf(const QByteArray& blob) {
  return QCryptographicHash::hash(blob, QCryptographicHash::Sha256);
}

void RelayStore::purge(qint64 nowMs) {
  for(auto it = items.begin(); it != items.end();) {
    QList<Item>& l = it.value();
    for(int i = l.size() - 1; i >= 0; --i)
      if(nowMs - l[i].at > kTtlMs || nowMs < l[i].at - 60000)
        l.removeAt(i);
    if(l.isEmpty())
      it = items.erase(it);
    else
      ++it;
  }
}

bool RelayStore::add(const QString& to, const QByteArray& blob, qint64 nowMs) {
  if(to.isEmpty() || blob.isEmpty() || blob.size() > kMaxBlob)
    return false;
  purge(nowMs);
  const QByteArray h = hashOf(blob);
  QList<Item>& l = items[to];
  for(const Item& it : l)
    if(it.hash == h)
      return false;
  if(l.size() >= kMaxPerRecipient || count() >= kMaxTotal) {
    if(l.isEmpty())
      items.remove(to);
    return false;
  }
  l.append({blob, h, nowMs});
  return true;
}

QList<QByteArray> RelayStore::pending(const QString& to, qint64 nowMs) {
  purge(nowMs);
  QList<QByteArray> out;
  for(const Item& it : items.value(to))
    out << it.blob;
  return out;
}

void RelayStore::remove(const QString& to, const QByteArray& blobHash) {
  auto it = items.find(to);
  if(it == items.end())
    return;
  QList<Item>& l = it.value();
  for(int i = 0; i < l.size(); ++i)
    if(l[i].hash == blobHash) {
      l.removeAt(i);
      break;
    }
  if(l.isEmpty())
    items.erase(it);
}

int RelayStore::count() const {
  int n = 0;
  for(auto it = items.constBegin(); it != items.constEnd(); ++it)
    n += it.value().size();
  return n;
}

int RelayStore::count(const QString& to) const {
  return items.value(to).size();
}
