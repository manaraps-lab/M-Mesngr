// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "titlebar.h"

#include <QEnterEvent>
#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QToolButton>
#include <QWindow>
#include <QApplication>
#include <QCursor>
#include <QGuiApplication>
#include "core/uidefinitions.h"
#include "app/application.h"

CaptionButton::CaptionButton(Kind kind, QWidget* parent) : QAbstractButton(parent), kindValue(kind) {
  setFixedSize(36, 28);
  setCursor(Qt::ArrowCursor);
  setFocusPolicy(Qt::NoFocus);
  setAttribute(Qt::WA_Hover, true);
}

void CaptionButton::setKind(Kind kind) {
  kindValue = kind;
  update();
}

void CaptionButton::enterEvent(QEnterEvent* e) {
  hovered = true;
  update();
  QAbstractButton::enterEvent(e);
}

void CaptionButton::leaveEvent(QEvent* e) {
  hovered = false;
  update();
  QAbstractButton::leaveEvent(e);
}

void CaptionButton::paintEvent(QPaintEvent*) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing, true);
  const bool dark = Application::wantsDarkStyle();
  const bool isClose = kindValue == Close;
  if(hovered || isDown()) {
    QColor bg;
    if(isClose)
      bg = isDown() ? QColor(0xDC, 0x26, 0x26) : (dark ? QColor(0xB9, 0x1C, 0x1C) : QColor(0xFE, 0xE2, 0xE2));
    else
      bg = dark ? QColor(255, 255, 255, isDown() ? 40 : 26) : QColor(0x0F, 0x17, 0x2A, isDown() ? 34 : 20);
    p.setPen(Qt::NoPen);
    p.setBrush(bg);
    p.drawRoundedRect(QRectF(rect()).adjusted(2, 2, -2, -2), 8, 8);
  }
  QColor ink = dark ? QColor(0xCB, 0xD5, 0xE1) : QColor(0x47, 0x55, 0x69);
  if(isClose && (hovered || isDown()))
    ink = (isDown() || dark) ? QColor(Qt::white) : QColor(0xB9, 0x1C, 0x1C);
  p.setPen(QPen(ink, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  p.setBrush(Qt::NoBrush);
  const QPointF c = QRectF(rect()).center();
  switch(kindValue) {
  case Minimize:
    p.drawLine(QPointF(c.x() - 5, c.y() + 2.5), QPointF(c.x() + 5, c.y() + 2.5));
    break;
  case Maximize:
    p.drawRoundedRect(QRectF(c.x() - 5, c.y() - 5, 10, 10), 2, 2);
    break;
  case Restore:
    p.drawRoundedRect(QRectF(c.x() - 5, c.y() - 2.5, 8, 8), 2, 2);
    p.drawLine(QPointF(c.x() - 2, c.y() - 5), QPointF(c.x() + 3, c.y() - 5));
    p.drawLine(QPointF(c.x() + 3, c.y() - 5), QPointF(c.x() + 5, c.y() - 3));
    p.drawLine(QPointF(c.x() + 5, c.y() - 3), QPointF(c.x() + 5, c.y() + 3));
    break;
  case Close:
    p.drawLine(QPointF(c.x() - 4.5, c.y() - 4.5), QPointF(c.x() + 4.5, c.y() + 4.5));
    p.drawLine(QPointF(c.x() + 4.5, c.y() - 4.5), QPointF(c.x() - 4.5, c.y() + 4.5));
    break;
  }
}

TitleBar::TitleBar(QWidget* parent) : QWidget(parent) {
  setObjectName("titleBar");
  setAttribute(Qt::WA_StyledBackground, true);
  setFixedHeight(40);
  QHBoxLayout* row = new QHBoxLayout(this);
  row->setContentsMargins(12, 0, 8, 0);
  row->setSpacing(8);

  mark = new QLabel(this);
  mark->setObjectName("titleMark");
  mark->setFixedSize(24, 24);
  mark->setScaledContents(true);
  mark->setPixmap(QIcon(IDR_APPICON).pixmap(QSize(48, 48)));
  name = new QLabel(tr("MANARA Messenger"), this);
  name->setObjectName("titleName");

  menuBtn = new QToolButton(this);
  menuBtn->setObjectName("btnMainMenu");
  menuBtn->setText(QString::fromUtf8("\xE2\x8B\xAE"));
  menuBtn->setToolTip(tr("Menu"));
  menuBtn->setPopupMode(QToolButton::InstantPopup);
  menuBtn->setAutoRaise(true);
  menuBtn->setCursor(Qt::ArrowCursor);

  minBtn = new CaptionButton(CaptionButton::Minimize, this);
  maxBtn = new CaptionButton(CaptionButton::Maximize, this);
  closeBtn = new CaptionButton(CaptionButton::Close, this);
  minBtn->setToolTip(tr("Minimize"));
  maxBtn->setToolTip(tr("Maximize"));
  closeBtn->setToolTip(tr("Close"));
  minBtn->setAccessibleName(minBtn->toolTip());
  maxBtn->setAccessibleName(maxBtn->toolTip());
  closeBtn->setAccessibleName(closeBtn->toolTip());

  row->addWidget(mark);
  row->addWidget(name);
  row->addStretch(1);
  row->addWidget(menuBtn);
  row->addSpacing(4);
  row->addWidget(minBtn);
  row->addWidget(maxBtn);
  row->addWidget(closeBtn);

  connect(minBtn, &QAbstractButton::clicked, this, &TitleBar::minimizeRequested);
  connect(maxBtn, &QAbstractButton::clicked, this, &TitleBar::maximizeToggled);
  connect(closeBtn, &QAbstractButton::clicked, this, &TitleBar::closeRequested);
}

void TitleBar::setMenu(QMenu* menu) {
  menuBtn->setMenu(menu);
}

void TitleBar::setTitle(const QString& text) {
  name->setText(text);
}

void TitleBar::setMaximized(bool maximized) {
  maxBtn->setKind(maximized ? CaptionButton::Restore : CaptionButton::Maximize);
  maxBtn->setToolTip(maximized ? tr("Restore") : tr("Maximize"));
  maxBtn->setAccessibleName(maxBtn->toolTip());
}

void TitleBar::mousePressEvent(QMouseEvent* e) {
  if(e->button() == Qt::LeftButton && window() && window()->windowHandle()) {
    window()->windowHandle()->startSystemMove();
    e->accept();
    return;
  }
  QWidget::mousePressEvent(e);
}

void TitleBar::mouseDoubleClickEvent(QMouseEvent* e) {
  if(e->button() == Qt::LeftButton) {
    emit maximizeToggled();
    e->accept();
    return;
  }
  QWidget::mouseDoubleClickEvent(e);
}

void TitleBar::changeEvent(QEvent* e) {
  if(e->type() == QEvent::LanguageChange) {
    name->setText(tr("MANARA Messenger"));
    menuBtn->setToolTip(tr("Menu"));
    minBtn->setToolTip(tr("Minimize"));
    closeBtn->setToolTip(tr("Close"));
    setMaximized(window() && window()->isMaximized());
  }
  QWidget::changeEvent(e);
}

FramelessResizer::FramelessResizer(QWidget* t, int m) : QObject(t), target(t), margin(m) {
  qApp->installEventFilter(this);
}

FramelessResizer::~FramelessResizer() {
  setCursorFor(Qt::Edges());
  if(qApp)
    qApp->removeEventFilter(this);
}

Qt::Edges FramelessResizer::edgesAt(const QPoint& p, const QSize& s, int m) {
  Qt::Edges e;
  if(p.x() < 0 || p.y() < 0 || p.x() >= s.width() || p.y() >= s.height())
    return e;
  if(p.x() < m)
    e |= Qt::LeftEdge;
  if(p.x() >= s.width() - m)
    e |= Qt::RightEdge;
  if(p.y() < m)
    e |= Qt::TopEdge;
  if(p.y() >= s.height() - m)
    e |= Qt::BottomEdge;
  return e;
}

void FramelessResizer::setCursorFor(Qt::Edges edges) {
  if(!qApp)
    return;
  if(!edges) {
    if(cursorSet) {
      QGuiApplication::restoreOverrideCursor();
      cursorSet = false;
    }
    return;
  }
  Qt::CursorShape shape = Qt::SizeHorCursor;
  const bool h = edges & (Qt::LeftEdge | Qt::RightEdge);
  const bool v = edges & (Qt::TopEdge | Qt::BottomEdge);
  if(h && v)
    shape = ((edges & Qt::LeftEdge) && (edges & Qt::TopEdge)) || ((edges & Qt::RightEdge) && (edges & Qt::BottomEdge)) ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor;
  else if(v)
    shape = Qt::SizeVerCursor;
  if(cursorSet)
    QGuiApplication::changeOverrideCursor(QCursor(shape));
  else {
    QGuiApplication::setOverrideCursor(QCursor(shape));
    cursorSet = true;
  }
}

bool FramelessResizer::eventFilter(QObject* watched, QEvent* event) {
  const QEvent::Type type = event->type();
  if(type != QEvent::MouseMove && type != QEvent::MouseButtonPress && type != QEvent::Leave && type != QEvent::WindowDeactivate)
    return false;
  if(!target || !watched->isWidgetType())
    return false;
  QWidget* w = static_cast<QWidget*>(watched);
  if(type == QEvent::Leave || type == QEvent::WindowDeactivate) {
    if(w == target)
      setCursorFor(Qt::Edges());
    return false;
  }
  if(w->window() != target)
    return false;
  if(target->isMaximized() || target->isFullScreen() || !target->windowHandle()) {
    setCursorFor(Qt::Edges());
    return false;
  }
  QMouseEvent* me = static_cast<QMouseEvent*>(event);
  const Qt::Edges edges = edgesAt(target->mapFromGlobal(me->globalPosition().toPoint()), target->size(), margin);
  if(type == QEvent::MouseMove) {
    if(!(me->buttons() & Qt::LeftButton))
      setCursorFor(edges);
    return false;
  }
  if(me->button() == Qt::LeftButton && edges) {
    setCursorFor(Qt::Edges());
    target->windowHandle()->startSystemResize(edges);
    return true;
  }
  return false;
}
