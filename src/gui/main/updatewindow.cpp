// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include "updatewindow.h"
#include <QGuiApplication>
#include <QApplication>
#include <QScreen>
#include <QKeyEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>
#include "ui_updatewindow.h"
#include "core/shared.h"
#include "messaging/xmlmessage.h"

lmcUpdateWindow::lmcUpdateWindow(QRect* pRect, QWidget* parent)
    : QWidget(parent), ui(new Ui::UpdateWindow) {
  ui->setupUi(this);
  //	set fixed size
  layout()->setSizeConstraint(QLayout::SetFixedSize);

  move(pRect->center() - rect().center());
  QRect screenRect = QGuiApplication::primaryScreen()->geometry();
  if(!screenRect.contains(geometry(), true)) {
    QRect windowRect = geometry();
    if(windowRect.right() > screenRect.right())
      windowRect.translate(screenRect.right() - windowRect.right(), 0);
    if(windowRect.left() < screenRect.left())
      windowRect.translate(qAbs(windowRect.left() - screenRect.left()), 0);
    if(windowRect.bottom() > screenRect.bottom())
      windowRect.translate(0, screenRect.bottom() - windowRect.bottom());
    if(windowRect.top() < screenRect.top())
      windowRect.translate(0, qAbs(windowRect.top() - screenRect.top()));
    setGeometry(windowRect);
  }

  connect(ui->btnRecheck, &QAbstractButton::clicked, this, &lmcUpdateWindow::btnRecheck_clicked);

  ui->btnClose->installEventFilter(this);
  ui->btnRecheck->installEventFilter(this);

  webVersion = QString();
}

lmcUpdateWindow::~lmcUpdateWindow() {
  delete ui;
}

void lmcUpdateWindow::init(void) {
  setWindowIcon(QIcon(IDR_APPICON));
  ui->lblOutput->setBackgroundRole(QPalette::Base);
  ui->lblOutput->setAutoFillBackground(true);

  setUIText();
  checkForUpdates();
}

void lmcUpdateWindow::stop(void) {
}

void lmcUpdateWindow::receiveMessage(MessageType type, QString* lpszUserId, XmlMessage* pMessage) {
  Q_UNUSED(lpszUserId);

  switch(type) {
  case MT_Version:
#if defined(Q_OS_WIN)
    webVersion = pMessage->data(XN_WINVERSION);
#elif defined(Q_OS_LINUX)
    webVersion = pMessage->data(XN_LINVERSION);
#elif defined(Q_OS_MAC)
    webVersion = pMessage->data(XN_MACVERSION);
#endif
    if(Helper::compareVersions(webVersion, QString(IDA_VERSION)) > 0)
      status = US_New; // newer version available online
    else
      status = US_Latest;
    setUIText();
    break;
  case MT_WebFailed:
    status = US_Error;
    setUIText();
    break;
  default:
    break;
  }

  ui->btnRecheck->setEnabled(true);
}

void lmcUpdateWindow::settingsChanged(void) {
}

bool lmcUpdateWindow::eventFilter(QObject* pObject, QEvent* pEvent) {
  Q_UNUSED(pObject);
  if(pEvent->type() == QEvent::KeyPress) {
    QKeyEvent* pKeyEvent = static_cast<QKeyEvent*>(pEvent);
    if(pKeyEvent->key() == Qt::Key_Escape) {
      close();
      return true;
    }
  }

  return false;
}

void lmcUpdateWindow::changeEvent(QEvent* pEvent) {
  switch(pEvent->type()) {
  case QEvent::LanguageChange:
    setUIText();
    break;
  default:
    break;
  }

  QWidget::changeEvent(pEvent);
}

void lmcUpdateWindow::btnRecheck_clicked(void) {
  checkForUpdates();
}

void lmcUpdateWindow::setUIText(void) {
  ui->retranslateUi(this);

  QString title = tr("%1 updates");
  setWindowTitle(title.arg(lmcStrings::appName()));

  ui->lblOutput->setTextFormat(Qt::RichText);
  ui->lblOutput->setOpenExternalLinks(true);
  ui->lblOutput->setText(getStatusMessage());
}

void lmcUpdateWindow::checkForUpdates() {
  //  Asks the public releases of the project repository for the newest tag. Nothing about this
  //  device is sent; if no release is published yet the answer is simply "unavailable".
  status = US_Check;
  setUIText();
  ui->btnRecheck->setEnabled(false);

  static QNetworkAccessManager* nam = new QNetworkAccessManager(qApp);
  QNetworkRequest req(QUrl(QStringLiteral("https://api.github.com/repos/manaraps-lab/M-Mesngr/releases/latest")));
  req.setRawHeader("Accept", "application/vnd.github+json");
  req.setRawHeader("User-Agent", "MANARA-Messenger");
  req.setTransferTimeout(10000);
  QNetworkReply* reply = nam->get(req);
  connect(reply, &QNetworkReply::finished, this, [this, reply]() {
    reply->deleteLater();
    const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if(code == 404) {
      status = US_Unavailable;
    } else if(reply->error() != QNetworkReply::NoError) {
      status = US_Error;
    } else {
      QString tag = QJsonDocument::fromJson(reply->readAll()).object().value(QStringLiteral("tag_name")).toString();
      if(tag.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
        tag.remove(0, 1);
      if(tag.isEmpty()) {
        status = US_Unavailable;
      } else {
        webVersion = tag;
        status = Helper::compareVersions(webVersion, QString(IDA_VERSION)) > 0 ? US_New : US_Latest;
      }
    }
    setUIText();
    ui->btnRecheck->setEnabled(true);
  });
}

QString lmcUpdateWindow::getStatusMessage(void) {
  QString message;

  switch(status) {
  case US_Unavailable:
    message = tr("No published version was found online yet.");
    break;
  case US_Check:
    message = tr("Launching an update request...");
    break;
  case US_Error:
    message = tr("An error occured while checking for updates.");
    break;
  case US_New:
    message = tr("The new version %1 is available. <a href=\"%2\">Download it</a>.")
                .arg(webVersion.toHtmlEscaped(), QStringLiteral("https://github.com/manaraps-lab/M-Mesngr/releases/latest"));
    break;
  case US_Latest:
    message = tr("You have the latest version of %1.").arg(lmcStrings::appName());
    break;
  }

  return message;
}
