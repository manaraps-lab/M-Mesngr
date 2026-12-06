// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#pragma once

#include <QString>
#include <QRegularExpression>

//  "@name" mentions in group chats. A name counts when it follows an "@" at a word start and is not simply the
//  beginning of a longer name (so "@Ali" does not match the user "Alice"). Case-insensitive; Arabic works too
//  because the comparison is on Unicode letters/digits, not on ASCII.
namespace Mention {

inline bool mentions(const QString& text, const QString& name) {
  const QString n = name.trimmed();
  if(n.isEmpty() || !text.contains(QLatin1Char('@')))
    return false;
  const QRegularExpression re(QStringLiteral("(?<![\\p{L}\\p{N}_])@") + QRegularExpression::escape(n) +
                                QStringLiteral("(?![\\p{L}\\p{N}_])"),
                              QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
  return re.match(text).hasMatch();
}

}  // namespace Mention
