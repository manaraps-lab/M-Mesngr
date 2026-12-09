// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include <QtTest>
#include <QSignalSpy>
#include "gui/main/navrail.h"

class TstNavRail : public QObject {
  Q_OBJECT
private slots:
  void clicksEmitSignals() {
    NavRail rail;
    rail.show();
    QSignalSpy files(&rail, &NavRail::filesClicked), groups(&rail, &NavRail::groupsClicked),
        bc(&rail, &NavRail::broadcastClicked), st(&rail, &NavRail::settingsClicked),
        th(&rail, &NavRail::themeClicked), ch(&rail, &NavRail::chatsClicked),
        dg(&rail, &NavRail::diagnosticsClicked);
    const auto buttons = rail.findChildren<RailButton*>();
    QCOMPARE(buttons.size(), 7);
    for(RailButton* b : buttons)
      b->click();
    QCOMPARE(files.count(), 1);
    QCOMPARE(groups.count(), 1);
    QCOMPARE(bc.count(), 1);
    QCOMPARE(st.count(), 1);
    QCOMPARE(th.count(), 1);
    QCOMPARE(ch.count(), 1);
    QCOMPARE(dg.count(), 1);
    QCOMPARE(rail.width(), 64);
  }
  void activeIndicatorAndPulse() {
    NavRail rail;
    rail.show();
    QCOMPARE(rail.active(), RailButton::Chats);
    rail.setActive(RailButton::Files);
    QVERIFY(!rail.chatsButton()->isChecked());
    rail.setChatsBadge(3);
    QCOMPARE(rail.chatsButton()->badge(), 3);
    rail.setLanOnline(true);
    QVERIFY(rail.lanPulse()->online());
    rail.setLanOnline(false);
    QVERIFY(!rail.lanPulse()->online());
  }
  void rendersAllGlyphs() {
    NavRail rail;
    rail.resize(64, 520);
    rail.show();
    const QImage light = rail.grab().toImage();
    rail.setDark(true);
    const QImage dark = rail.grab().toImage();
    QVERIFY(!light.isNull() && light != dark); // moon <-> sun
    const QString dir = qEnvironmentVariable("MANARA_RENDER_DIR");
    if(!dir.isEmpty()) {
      light.save(dir + "/rail_light.png");
      dark.save(dir + "/rail_dark.png");
    }
  }
  void badge() {
    RailButton b(RailButton::Files);
    b.setBadge(5);
    QCOMPARE(b.badge(), 5);
    b.setBadge(-3);
    QCOMPARE(b.badge(), 0);
  }
};
QTEST_MAIN(TstNavRail)
#include "tst_navrail.moc"
