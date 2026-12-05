// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include <QtTest>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include "core/discoveryranges.h"
#include "gui/main/connectiondialog.h"

class TstConnectionDialog : public QObject {
  Q_OBJECT
private slots:
  void initTestCase() { QStandardPaths::setTestModeEnabled(true); QFile::remove(DiscoveryRanges::userFilePath()); }
  void addStoresAndSignals() {
    lmcConnectionDialog d;
    QSignalSpy spy(&d, &lmcConnectionDialog::addressAdded);
    QLineEdit* e = d.findChild<QLineEdit*>();
    QVERIFY(e);
    QPushButton* add = nullptr;
    for(QPushButton* b : d.findChildren<QPushButton*>())
      if(b->toolTip().size())
        add = b;
    QVERIFY(add);
    e->setText("8.8.8.8");           // not a local address: refused, nothing stored
    add->click();
    QCOMPARE(spy.count(), 0);
    e->setText("192.168.20.25");
    add->click();
    QCOMPARE(spy.count(), 1);
    QCOMPARE(spy.at(0).at(0).toString(), QStringLiteral("192.168.20.25"));
    QVERIFY(DiscoveryRanges::readFile(DiscoveryRanges::userFilePath()).contains("192.168.20.25"));
    add->click();                    // second time: not written twice
    QCOMPARE(DiscoveryRanges::readFile(DiscoveryRanges::userFilePath()).count("192.168.20.25"), 1);
    // and discovery now expands it as a direct target
    QVERIFY(DiscoveryRanges::expand(DiscoveryRanges::readFile(DiscoveryRanges::userFilePath()))
                .contains(QHostAddress("192.168.20.25")));
  }
};
QTEST_MAIN(TstConnectionDialog)
#include "tst_connectiondialog.moc"
