// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#include <QtTest>
#include "gui/widgets/regionselector.h"

class TstRegionSelector : public QObject {
  Q_OBJECT
private slots:
  void anyCornerOrderGivesTheSameRectangle() {
    const QRect b(0, 0, 1000, 800);
    const QRect r1 = RegionSelector::normalizedRect(QPoint(100, 100), QPoint(300, 250), b);
    const QRect r2 = RegionSelector::normalizedRect(QPoint(300, 250), QPoint(100, 100), b);
    const QRect r3 = RegionSelector::normalizedRect(QPoint(300, 100), QPoint(100, 250), b);
    QCOMPARE(r1, r2);
    QCOMPARE(r1, r3);
    QCOMPARE(r1.topLeft(), QPoint(100, 100));
  }
  void rectangleStaysInsideTheScreen() {
    const QRect b(0, 0, 1000, 800);
    const QRect r = RegionSelector::normalizedRect(QPoint(-50, -50), QPoint(2000, 2000), b);
    QVERIFY(b.contains(r));
  }
  void nullPictureIsCancelled() {
    QVERIFY(RegionSelector::select(QPixmap(), QRect(0, 0, 10, 10)).isNull());
  }
};
QTEST_MAIN(TstRegionSelector)
#include "tst_regionselector.moc"
