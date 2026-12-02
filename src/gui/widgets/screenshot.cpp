// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "screenshot.h"

#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QGuiApplication>
#include <QPixmap>
#include <QScreen>
#include <QStandardPaths>
#include <QTimer>
#include <QWidget>
#include <QWindow>

namespace ScreenShot {

QString fileNameFor(const QString& stamp) {
  return QStringLiteral("MANARA-screenshot-") + stamp + QStringLiteral(".png");
}

QString captureToTemp(QWidget* hideWhileCapturing) {
  QWidget* top = hideWhileCapturing ? hideWhileCapturing->window() : nullptr;
  QScreen* screen = nullptr;
  if(top && top->windowHandle())
    screen = top->windowHandle()->screen();
  if(!screen)
    screen = QGuiApplication::primaryScreen();
  if(!screen)
    return QString();

  const bool wasVisible = top && top->isVisible();
  if(wasVisible) {
    top->hide();
    //  Let the compositor repaint without our window before grabbing.
    QEventLoop loop;
    QTimer::singleShot(350, &loop, &QEventLoop::quit);
    loop.exec();
  }
  const QPixmap shot = screen->grabWindow(0);
  if(wasVisible) {
    top->show();
    top->raise();
    top->activateWindow();
  }
  if(shot.isNull())
    return QString();
  const QDir dir(QStandardPaths::writableLocation(QStandardPaths::TempLocation));
  const QString path = dir.filePath(fileNameFor(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"))));
  return shot.save(path, "PNG") ? path : QString();
}

}  // namespace ScreenShot
