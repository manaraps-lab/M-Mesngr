// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "chatactions.h"

#include <QMap>
#include <QRegularExpression>
#include <QUuid>

namespace ChatActions {

namespace {
bool safeId(const QString& id) {
  if(id.isEmpty() || id.size() > 80)
    return false;
  for(QChar c : id)
    if(c == QLatin1Char(';') || c == QLatin1Char(':') || c == QLatin1Char(',') || c.isSpace())
      return false;
  return true;
}

QMap<QString, QStringList> parse(const QString& stored) {
  QMap<QString, QStringList> map;
  for(const QString& part : stored.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
    const int colon = part.indexOf(QLatin1Char(':'));
    if(colon <= 0)
      continue;
    const QString key = part.left(colon);
    if(!validReactionKey(key))
      continue;
    for(const QString& uid : part.mid(colon + 1).split(QLatin1Char(','), Qt::SkipEmptyParts))
      if(safeId(uid) && !map[key].contains(uid))
        map[key].append(uid);
  }
  return map;
}
}  // namespace

QString newMid() {
  return QUuid::createUuid().toString(QUuid::Id128).left(16);
}

bool validMid(const QString& mid) {
  if(mid.size() != 16)
    return false;
  for(QChar c : mid)
    if(!((c >= QLatin1Char('0') && c <= QLatin1Char('9')) || (c >= QLatin1Char('a') && c <= QLatin1Char('f'))))
      return false;
  return true;
}

QStringList reactionKeys() {
  return {QStringLiteral("ok"), QStringLiteral("like"), QStringLiteral("heart"), QStringLiteral("question")};
}

QStringList pollKeys() {
  return {QStringLiteral("v0"), QStringLiteral("v1"), QStringLiteral("v2"), QStringLiteral("v3")};
}

bool isPollKey(const QString& key) {
  return pollKeys().contains(key);
}

bool validReactionKey(const QString& key) {
  return reactionKeys().contains(key) || isPollKey(key);
}

bool parsePoll(const QString& input, QString* question, QStringList* options) {
  QStringList lines;
  for(const QString& l : input.split(QLatin1Char('\n')))
    if(!l.trimmed().isEmpty())
      lines << snippet(l, 200);
  if(lines.size() < 3 || lines.size() > 1 + kMaxPollOptions)
    return false;
  if(question)
    *question = lines.first();
  if(options) {
    *options = lines.mid(1);
  }
  return true;
}

QString pollBody(const QString& question, const QStringList& options) {
  QString out = question;
  for(int i = 0; i < options.size(); i++)
    out += QStringLiteral("\n%1) %2").arg(i + 1).arg(options.at(i));
  return out;
}

QString glyph(const QString& key) {
  if(key == QLatin1String("ok"))
    return QString::fromUtf8("\xE2\x9C\x93");        // check mark
  if(key == QLatin1String("like"))
    return QStringLiteral("+1");
  if(key == QLatin1String("heart"))
    return QString::fromUtf8("\xE2\x99\xA5");        // black heart suit
  if(key == QLatin1String("question"))
    return QString::fromUtf8("\xD8\x9F");            // Arabic question mark
  if(isPollKey(key))
    return QStringLiteral("#") + QString::number(key.mid(1).toInt() + 1);
  return QString();
}

QString toggleReaction(const QString& stored, const QString& key, const QString& userId) {
  if(!validReactionKey(key) || !safeId(userId))
    return stored;
  QMap<QString, QStringList> map = parse(stored);
  const bool had = map.value(key).contains(userId);
  for(auto it = map.begin(); it != map.end(); ++it)
    it.value().removeAll(userId);
  if(!had)
    map[key].append(userId);
  QStringList parts;
  for(const QString& k : reactionKeys() + pollKeys()) {
    const QStringList users = map.value(k);
    if(!users.isEmpty())
      parts << k + QLatin1Char(':') + users.join(QLatin1Char(','));
  }
  return parts.join(QLatin1Char(';'));
}

QList<QPair<QString, int>> reactionCounts(const QString& stored) {
  QList<QPair<QString, int>> out;
  const QMap<QString, QStringList> map = parse(stored);
  for(const QString& k : reactionKeys() + pollKeys())
    if(!map.value(k).isEmpty())
      out.append(qMakePair(k, int(map.value(k).size())));
  return out;
}

bool userReacted(const QString& stored, const QString& key, const QString& userId) {
  return parse(stored).value(key).contains(userId);
}

QString snippet(const QString& text, int maxChars) {
  QString t = text;
  t.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
  t = t.trimmed();
  if(t.size() > maxChars)
    t = t.left(maxChars - 1) + QChar(0x2026);
  return t;
}

}  // namespace ChatActions
