// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#pragma once

#include <QApplication>
#include <QFont>
#include <QFontDatabase>
#include <QStringList>

//  One place that decides the application font: Segoe UI on Windows (modern, full Arabic coverage, always
//  present on Windows 10/11) and a user text-size percentage. The maths is pure and unit-tested.
namespace AppFont {

constexpr int kMinPercent = 85;
constexpr int kMaxPercent = 160;
constexpr int kDefaultPercent = 100;

inline int clampPercent(int pct) { return qBound(kMinPercent, pct, kMaxPercent); }

inline qreal scaledPointSize(qreal base, int pct) { return base * clampPercent(pct) / 100.0; }

inline QStringList choices() { return {QStringLiteral("90"), QStringLiteral("100"), QStringLiteral("115"), QStringLiteral("130"), QStringLiteral("150")}; }

inline void apply(int pct) {
  static const QFont base = QApplication::font();
  QFont f = base;
#ifdef Q_OS_WIN
  if(QFontDatabase::families().contains(QStringLiteral("Segoe UI")))
    f.setFamily(QStringLiteral("Segoe UI"));
#endif
  if(base.pointSizeF() > 0)
    f.setPointSizeF(scaledPointSize(base.pointSizeF(), pct));
  QApplication::setFont(f);
}

}  // namespace AppFont
