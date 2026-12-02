// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
// Contact rows with link chip / quality bars paint without crashing and the
// chip area really changes pixels. Optionally dumps PNGs (MANARA_RENDER_DIR).
#include <QtTest>
#include "gui/contacts/usertreewidget.h"

class TstContactRow : public QObject {
  Q_OBJECT
  static QImage render(int netType, int quality, bool rtl) {
    lmcUserTreeWidget tree(nullptr);
    tree.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
    tree.setView(ULV_Detailed);
    auto* g = new lmcUserTreeWidgetGroupItem();
    g->setData(0, TypeRole, "Group");
    g->setText(0, "Group");
    tree.addTopLevelItem(g);
    auto* u = new lmcUserTreeWidgetUserItem();
    u->setData(0, TypeRole, "User");
    u->setData(0, IdRole, "u1");
    u->setText(0, rtl ? QString::fromUtf8("سارة محمد") : "Sara Mohammed");
    u->setData(0, StatusRole, "available");
    u->setData(0, NetTypeRole, netType);
    u->setData(0, QualityRole, quality);
    u->setSizeHint(0, QSize(0, 56));
    g->addChild(u);
    g->setExpanded(true);
    tree.resize(320, 140);
    tree.show();
    QTest::qWait(50);
    return tree.grab().toImage();
  }
private slots:
  void paints() {
    const QString dir = qEnvironmentVariable("MANARA_RENDER_DIR");
    for(bool rtl : {false, true}) {
      const QImage none = render(0, 0, rtl);
      const QImage wifi = render(2, 3, rtl);
      const QImage wired = render(1, 4, rtl);
      QVERIFY(!none.isNull() && !wifi.isNull() && !wired.isNull());
      QVERIFY(none != wifi);
      QVERIFY(wifi != wired);
      if(!dir.isEmpty()) {
        none.save(dir + QString("/row_none_%1.png").arg(rtl));
        wifi.save(dir + QString("/row_wifi_%1.png").arg(rtl));
        wired.save(dir + QString("/row_wired_%1.png").arg(rtl));
      }
    }
  }
};
QTEST_MAIN(TstContactRow)
#include "tst_contactrow.moc"
