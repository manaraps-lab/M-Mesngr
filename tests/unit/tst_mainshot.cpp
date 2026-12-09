// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
// Builds the real main window (rail + contact list + empty chat pane), adds contacts with
// link info, paints it in light and dark. Dumps PNGs when MANARA_RENDER_DIR is set.
#include <QtTest>
#include "app/application.h"
#include "core/shared.h"
#include "core/settings.h"
#include "gui/main/mainwindow.h"
#include "gui/chat/chatwindow.h"
#include "gui/main/diagnosticsdialog.h"
#include "gui/main/settingsdialog.h"
#include "messaging/xmlmessage.h"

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
  void paintsActiveChat() {
    const QString dir = qEnvironmentVariable("MANARA_RENDER_DIR");
    for(const char* mode : {"light", "dark"}) {
      {
        lmcSettings s;
        s.setValue(IDS_APPEARANCE_MODE, QString(mode), IDS_APPEARANCE_MODE_VAL);
        s.sync();
      }
      Application::applyBuiltInStyle();
      QApplication::setLayoutDirection(Qt::RightToLeft);
      User me;
      me.id = "me"; me.name = "Ahmed"; me.status = "available"; me.avatar = 0; me.caps = UC_File;
      QList<Group> groups;
      groups << Group(GRP_DEFAULT_ID, "General");
      lmcMainWindow w;
      w.init(&me, &groups, true);
      User a("u1", "1.0", "192.168.18.8", "Sara", "available", GRP_DEFAULT_ID, 1, "Designer", QString(), "7");
      a.caps = UC_File;
      w.addUser(&a);
      lmcChatWindow* chat = new lmcChatWindow();
      chat->init(&me, &a, true);
      chat->setEmbedded(true);
      for(int i = 0; i < 4; i++) {
        XmlMessage m;
        m.addData(XN_MESSAGE, i % 2 ? "Hello, this is an outgoing message" : "Hi Ahmed, how are you today?");
        m.addData(XN_MID, QString("%1").arg(i, 16, 10, QChar('0')));
        QString sender = i % 2 ? me.id : a.id;
        chat->receiveMessage(MT_Message, &sender, &m);
      }
      w.showEmbeddedChat(chat);
      w.resize(1040, 680);
      w.show();
      QTest::qWait(150);
      const QImage img = w.grab().toImage();
      QVERIFY(!img.isNull());
      if(!dir.isEmpty())
        img.save(dir + QString("/chat_%1.png").arg(mode));
    }
  }
  void paintsModals() {
    const QString dir = qEnvironmentVariable("MANARA_RENDER_DIR");
    {
      lmcSettings s;
      s.setValue(IDS_APPEARANCE_MODE, QString("light"), IDS_APPEARANCE_MODE_VAL);
      s.sync();
    }
    Application::applyBuiltInStyle();
    User me;
    me.id = "me"; me.name = "Ahmed"; me.status = "available"; me.avatar = 0; me.caps = 0;
    QList<Group> groups;
    groups << Group(GRP_DEFAULT_ID, "General");
    lmcMainWindow w;
    w.init(&me, &groups, true);
    w.resize(1040, 680);
    w.show();
    lmcDiagnosticsDialog d(&w);
    d.show();
    QTest::qWait(150);
    QVERIFY(d.reportText().size() > 50);
    QVERIFY(d.property("modalCard").toBool());
    if(!dir.isEmpty())
      w.grab().toImage().save(dir + "/modal_diag.png");
    if(!dir.isEmpty())
      d.grab().save(dir + "/modal_diag_only.png");
    d.hide();
    lmcSettingsDialog* sd = new lmcSettingsDialog(&w);
    sd->init();
    sd->show();
    QTest::qWait(150);
    if(!dir.isEmpty())
      sd->grab().save(dir + "/modal_settings.png");
    delete sd;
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
