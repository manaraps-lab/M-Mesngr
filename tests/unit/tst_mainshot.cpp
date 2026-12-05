// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
// Builds the real main window (rail + contact list + empty chat pane), adds contacts with
// link info, paints it in light and dark. Dumps PNGs when MANARA_RENDER_DIR is set.
#include <QtTest>
#include "app/application.h"
#include "core/shared.h"
#include "core/settings.h"
#include "gui/main/mainwindow.h"

class TstMainShot : public QObject {
  Q_OBJECT
private slots:
  void paintsBothThemes() {
    const QString dir = qEnvironmentVariable("MANARA_RENDER_DIR");
    for(const char* mode : {"light", "dark"}) {
      {
        lmcSettings s;
        s.setValue(IDS_APPEARANCE_MODE, QString(mode), IDS_APPEARANCE_MODE_VAL);
        s.setValue(IDS_SINGLEWINDOW, true, IDS_SINGLEWINDOW_VAL);
        s.sync();
      }
      Application::applyBuiltInStyle();
      QApplication::setLayoutDirection(Qt::RightToLeft);
      User me;
      me.id = "me"; me.name = QString::fromUtf8("أنا"); me.status = "available"; me.avatar = 0; me.caps = 0;
      QList<Group> groups;
      groups << Group(GRP_DEFAULT_ID, "General");
      lmcMainWindow w;
      w.init(&me, &groups, true);
      User a("u1", "1.0", "192.168.18.8", QString::fromUtf8("سارة محمد"), "available", GRP_DEFAULT_ID, 1, "", QString(), "7");
      User b("u2", "1.0", "192.168.1.20", QString::fromUtf8("أحمد علي"), "busy", GRP_DEFAULT_ID, 2, QString::fromUtf8("في اجتماع"), QString(), "7");
      w.addUser(&a);
      w.addUser(&b);
      w.setLink("u1", 2, 3, 28);
      w.setLink("u2", 1, 4, 3);
      w.resize(1040, 680);
      w.show();
      QTest::qWait(100);
      const QImage img = w.grab().toImage();
      QVERIFY(!img.isNull() && img.width() >= 880);
      if(!dir.isEmpty())
        img.save(dir + QString("/main_%1.png").arg(mode));
    }
  }
  void messageAlertClickOpensThatChat() {
    User me;
    me.id = "me"; me.name = "Me"; me.status = "available"; me.avatar = 0; me.caps = 0;
    QList<Group> groups;
    groups << Group(GRP_DEFAULT_ID, "General");
    lmcMainWindow w;
    w.init(&me, &groups, true);
    QString opened;
    connect(&w, &lmcMainWindow::chatStarting, this, [&](QString* id) { opened = *id; });
    w.showMessageAlert("u7", "Sara");
    QMetaObject::invokeMethod(&w, "trayMessage_clicked");
    QCOMPARE(opened, QStringLiteral("u7"));
  }
};
QTEST_MAIN(TstMainShot)
#include "tst_mainshot.moc"
