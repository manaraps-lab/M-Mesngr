// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#include <QtTest>
#include "core/appfont.h"

class TstAppFont : public QObject {
  Q_OBJECT
private slots:
  void percentIsClamped() {
    QCOMPARE(AppFont::clampPercent(10), 85);
    QCOMPARE(AppFont::clampPercent(1000), 160);
    QCOMPARE(AppFont::clampPercent(115), 115);
  }
  void sizeScales() {
    QCOMPARE(AppFont::scaledPointSize(10.0, 100), 10.0);
    QCOMPARE(AppFont::scaledPointSize(10.0, 150), 15.0);
    QCOMPARE(AppFont::scaledPointSize(10.0, 5), 8.5);
  }
  void pickFamilyFollowsPreference() {
    QCOMPARE(AppFont::pickFamily({"Segoe UI", "Cairo"}), QStringLiteral("Cairo"));
    QCOMPARE(AppFont::pickFamily({"Segoe UI", "Cairo", "IBM Plex Sans Arabic"}), QStringLiteral("IBM Plex Sans Arabic"));
    QCOMPARE(AppFont::pickFamily({"Segoe UI"}), QStringLiteral("Segoe UI"));
    QVERIFY(AppFont::pickFamily({"DejaVu Sans"}).isEmpty());
    QCOMPARE(AppFont::loadBundledFonts(QStringLiteral("/nonexistent-folder")), 0);
  }
  void choicesAreInRange() {
    for(const QString& c : AppFont::choices())
      QCOMPARE(AppFont::clampPercent(c.toInt()), c.toInt());
  }
};
QTEST_MAIN(TstAppFont)
#include "tst_appfont.moc"
