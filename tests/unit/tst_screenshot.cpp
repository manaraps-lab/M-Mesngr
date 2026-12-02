// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include <QtTest>
#include <QImage>
#include "gui/widgets/screenshot.h"

class TstScreenShot : public QObject {
  Q_OBJECT
private slots:
  void name() {
    QCOMPARE(ScreenShot::fileNameFor("20260101-101010"), QString("MANARA-screenshot-20260101-101010.png"));
  }
  void capturesPrimaryScreen() {
    const QString path = ScreenShot::captureToTemp(nullptr);
    QVERIFY(!path.isEmpty());
    QImage img(path);
    QVERIFY(!img.isNull());
    QVERIFY(img.width() > 0 && img.height() > 0);
    QFile::remove(path);
  }
};
QTEST_MAIN(TstScreenShot)
#include "tst_screenshot.moc"
