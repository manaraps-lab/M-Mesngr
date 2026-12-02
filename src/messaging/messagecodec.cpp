// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "messagecodec.h"

#include <QDomDocument>
#include <QDomElement>
#include <QList>
#include <QPair>

#include "messaging/xmlmessage.h"

namespace MessageCodec {

namespace {

using Field = QPair<QByteArray, QByteArray>;

bool collect(const QDomElement& section, QList<Field>& out) {
  if(!section.attributes().isEmpty())
    return false;
  for(QDomNode n = section.firstChild(); !n.isNull(); n = n.nextSibling()) {
    if(!n.isElement())
      return false;  // stray text/comments between fields: not our shape
    QDomElement e = n.toElement();
    if(!e.attributes().isEmpty())
      return false;
    for(QDomNode c = e.firstChild(); !c.isNull(); c = c.nextSibling())
      if(!c.isText())
        return false;  // nested element
    const QByteArray key = e.tagName().toUtf8();
    const QByteArray value = e.text().toUtf8();
    if(key.isEmpty() || key.size() > kMaxKeyBytes || quint32(value.size()) > kMaxValueBytes)
      return false;
    out.append(Field(key, value));
    if(out.size() > kMaxFields)
      return false;
  }
  return true;
}

void putU16(QByteArray& b, quint16 v) {
  b.append(char(v >> 8));
  b.append(char(v & 0xFF));
}

void putU32(QByteArray& b, quint32 v) {
  b.append(char(v >> 24));
  b.append(char((v >> 16) & 0xFF));
  b.append(char((v >> 8) & 0xFF));
  b.append(char(v & 0xFF));
}

void putSection(QByteArray& b, const QList<Field>& fields) {
  putU16(b, quint16(fields.size()));
  for(const Field& f : fields) {
    b.append(char(f.first.size()));
    b.append(f.first);
    putU32(b, quint32(f.second.size()));
    b.append(f.second);
  }
}

struct Reader {
  const unsigned char* p;
  qsizetype left;
  bool u8(unsigned& v) {
    if(left < 1) return false;
    v = *p++; --left; return true;
  }
  bool u16(unsigned& v) {
    if(left < 2) return false;
    v = (unsigned(p[0]) << 8) | p[1]; p += 2; left -= 2; return true;
  }
  bool u32(quint32& v) {
    if(left < 4) return false;
    v = (quint32(p[0]) << 24) | (quint32(p[1]) << 16) | (quint32(p[2]) << 8) | p[3];
    p += 4; left -= 4; return true;
  }
  bool bytes(quint32 n, QByteArray& out) {
    if(quint64(n) > quint64(left)) return false;
    out = QByteArray(reinterpret_cast<const char*>(p), qsizetype(n));
    p += n; left -= qsizetype(n); return true;
  }
};

bool readSection(Reader& r, QList<Field>& out) {
  unsigned count = 0;
  if(!r.u16(count) || count > unsigned(kMaxFields))
    return false;
  for(unsigned i = 0; i < count; ++i) {
    unsigned keyLen = 0;
    quint32 valLen = 0;
    QByteArray key, value;
    if(!r.u8(keyLen) || keyLen == 0 || keyLen > unsigned(kMaxKeyBytes) || !r.bytes(keyLen, key))
      return false;
    if(!r.u32(valLen) || valLen > kMaxValueBytes || !r.bytes(valLen, value))
      return false;
    out.append(Field(key, value));
  }
  return true;
}

bool validName(const QByteArray& name) {
  //  Element names come from the wire: only characters an XML name can hold.
  for(char ch : name) {
    const bool ok = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') ||
                    ch == '_' || ch == '-' || ch == '.';
    if(!ok)
      return false;
  }
  const char first = name.at(0);
  return (first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') || first == '_';
}

}  // namespace

bool isCompact(const QByteArray& payload) {
  return !payload.isEmpty() && static_cast<unsigned char>(payload.at(0)) == kMagic;
}

QByteArray encode(const QString& xmlText) {
  QDomDocument doc;
  if(!doc.setContent(xmlText))
    return QByteArray();
  QDomElement root = doc.documentElement();
  if(root.isNull() || root.tagName() != QLatin1String(XN_ROOT) || !root.attributes().isEmpty())
    return QByteArray();
  QDomElement head, body;
  int children = 0;
  for(QDomNode n = root.firstChild(); !n.isNull(); n = n.nextSibling()) {
    if(!n.isElement())
      return QByteArray();
    QDomElement e = n.toElement();
    ++children;
    if(e.tagName() == QLatin1String(XN_HEAD) && head.isNull())
      head = e;
    else if(e.tagName() == QLatin1String(XN_BODY) && body.isNull())
      body = e;
    else
      return QByteArray();
  }
  if(children != 2 || head.isNull() || body.isNull())
    return QByteArray();
  QList<Field> h, b;
  if(!collect(head, h) || !collect(body, b))
    return QByteArray();
  for(const Field& f : h + b)
    if(!validName(f.first))
      return QByteArray();

  QByteArray out;
  out.append(char(kMagic));
  out.append(char(kVersion));
  putSection(out, h);
  putSection(out, b);
  return out;
}

QString decode(const QByteArray& payload) {
  if(payload.size() < 6 || !isCompact(payload) || static_cast<unsigned char>(payload.at(1)) != kVersion)
    return QString();
  Reader r{reinterpret_cast<const unsigned char*>(payload.constData()) + 2, payload.size() - 2};
  QList<Field> h, b;
  if(!readSection(r, h) || !readSection(r, b) || r.left != 0)
    return QString();
  for(const Field& f : h + b)
    if(!validName(f.first))
      return QString();

  XmlMessage msg;
  for(const Field& f : h)
    msg.addHeader(QString::fromUtf8(f.first), QString::fromUtf8(f.second));
  for(const Field& f : b)
    msg.addData(QString::fromUtf8(f.first), QString::fromUtf8(f.second));
  return msg.toString();
}

}  // namespace MessageCodec
