// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#pragma once

#include <QApplication>
#include <QFont>
#include <QCoreApplication>
#include <QDir>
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

//  Design-spec fonts, in order: IBM Plex Sans Arabic, Cairo, then Segoe UI. The TTF/OTF files are not
//  shipped inside the program; any *.ttf / *.otf placed in a "fonts" folder next to the program is loaded
//  at start, so the preferred family is used as soon as the files are there.
inline QStringList preferredFamilies() {
  return {QStringLiteral("IBM Plex Sans Arabic"), QStringLiteral("Cairo"), QStringLiteral("Segoe UI")};
}

inline int loadBundledFonts(const QString& dirPath) {
  int loaded = 0;
  const QDir dir(dirPath);
  for(const QString& name : dir.entryList({QStringLiteral("*.ttf"), QStringLiteral("*.otf")}, QDir::Files))
    if(QFontDatabase::addApplicationFont(dir.filePath(name)) >= 0)
      loaded++;
  return loaded;
}

//  First of the preferred families that is installed; empty when none is (keep the system font).
inline QString pickFamily(const QStringList& installed) {
  for(const QString& f : preferredFamilies())
    if(installed.contains(f))
      return f;
  return QString();
}

inline void apply(int pct) {
  static const QFont base = QApplication::font();
  static bool fontsLoaded = false;
  if(!fontsLoaded) {
    fontsLoaded = true;
    loadBundledFonts(QCoreApplication::applicationDirPath() + QStringLiteral("/fonts"));
  }
  QFont f = base;
  const QString family = pickFamily(QFontDatabase::families());
  if(!family.isEmpty())
    f.setFamily(family);
  if(base.pointSizeF() > 0)
    f.setPointSizeF(scaledPointSize(base.pointSizeF(), pct));
  QApplication::setFont(f);
}

}  // namespace AppFont
