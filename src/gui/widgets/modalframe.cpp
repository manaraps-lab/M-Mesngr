// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "modalframe.h"

#include <QDialog>
#include <QEvent>
#include <QGraphicsBlurEffect>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QBoxLayout>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QWindow>
#include "gui/main/titlebar.h"

namespace {
QPixmap blurred(const QPixmap& src, qreal radius) {
  if(src.isNull())
    return src;
  QGraphicsScene scene;
  QGraphicsPixmapItem item(src);
  QGraphicsBlurEffect* fx = new QGraphicsBlurEffect;
  fx->setBlurRadius(radius);
  fx->setBlurHints(QGraphicsBlurEffect::PerformanceHint);
  item.setGraphicsEffect(fx);
  scene.addItem(&item);
  QPixmap out(src.size());
  out.setDevicePixelRatio(src.devicePixelRatio());
  out.fill(Qt::transparent);
  QPainter p(&out);
  scene.render(&p, QRectF(QPointF(0, 0), QSizeF(src.size()) / src.devicePixelRatio()),
               QRectF(QPointF(0, 0), QSizeF(src.size()) / src.devicePixelRatio()));
  return out;
}

//  Blurred, dimmed copy of the window under the dialog.
class Backdrop : public QWidget {
public:
  Backdrop(QWidget* host, const QPixmap& shot) : QWidget(host), pm(shot) {
    setObjectName("modalBackdrop");
    setAttribute(Qt::WA_TransparentForMouseEvents, false);
    setGeometry(host->rect());
  }

protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    if(!pm.isNull())
      p.drawPixmap(rect(), pm);
    p.fillRect(rect(), QColor(0x0F, 0x17, 0x2A, 120));
  }

private:
  QPixmap pm;
};

class DragHeader : public QWidget {
public:
  explicit DragHeader(QWidget* parent) : QWidget(parent) { setObjectName("modalHeader"); }

protected:
  void mousePressEvent(QMouseEvent* e) override {
    if(e->button() == Qt::LeftButton && window()->windowHandle()) {
      window()->windowHandle()->startSystemMove();
      e->accept();
      return;
    }
    QWidget::mousePressEvent(e);
  }
};

class Helper : public QObject {
public:
  explicit Helper(QDialog* d) : QObject(d), dlg(d) { d->installEventFilter(this); }
  bool eventFilter(QObject* o, QEvent* e) override {
    if(o != dlg)
      return false;
    if(e->type() == QEvent::Show)
      showBackdrop();
    else if(e->type() == QEvent::Hide || e->type() == QEvent::Close)
      hideBackdrop();
    return false;
  }

private:
  void showBackdrop() {
    if(backdrop || !dlg->parentWidget())
      return;
    QWidget* host = dlg->parentWidget()->window();
    if(!host || !host->isVisible())
      return;
    const qreal dpr = host->devicePixelRatioF();
    QPixmap shot = host->grab();
    shot.setDevicePixelRatio(dpr);
    backdrop = new Backdrop(host, blurred(shot, 12));
    backdrop->show();
    backdrop->raise();
    dlg->raise();
  }
  void hideBackdrop() {
    if(backdrop) {
      backdrop->hide();
      backdrop->deleteLater();
    }
  }
  QDialog* dlg;
  QPointer<QWidget> backdrop;
};
}  // namespace

void ModalFrame::apply(QDialog* dialog, const QString& title) {
  if(!dialog || dialog->property("modalCard").toBool())
    return;
  dialog->setProperty("modalCard", true);
  dialog->setWindowFlags((dialog->windowFlags() | Qt::FramelessWindowHint | Qt::Dialog) & ~Qt::WindowContextHelpButtonHint);
  dialog->setAttribute(Qt::WA_TranslucentBackground, true);

  QWidget* content = new QWidget(dialog);
  content->setObjectName("modalContent");
  QVBoxLayout* cl = new QVBoxLayout(content);
  if(QLayout* old = dialog->layout()) {
    cl->setContentsMargins(old->contentsMargins());
    cl->setSpacing(old->spacing());
    QBoxLayout* box = qobject_cast<QBoxLayout*>(old);
    while(old->count() > 0) {
      const int stretch = box ? box->stretch(0) : 0;
      QLayoutItem* it = old->takeAt(0);
      if(QWidget* w = it->widget()) {
        const Qt::Alignment al = it->alignment();
        delete it;
        w->setParent(content);
        cl->addWidget(w, stretch, al);
        w->show();
      } else if(QLayout* sub = it->layout()) {
        sub->setParent(nullptr);
        cl->addLayout(sub, stretch);
      } else {
        cl->addItem(it);
      }
    }
    delete old;
  } else {
    cl->setContentsMargins(16, 12, 16, 16);
  }

  QFrame* card = new QFrame(dialog);
  card->setObjectName("modalCard");
  QVBoxLayout* cv = new QVBoxLayout(card);
  cv->setContentsMargins(0, 0, 0, 0);
  cv->setSpacing(0);

  DragHeader* header = new DragHeader(card);
  QHBoxLayout* hl = new QHBoxLayout(header);
  hl->setContentsMargins(18, 10, 10, 10);
  QLabel* t = new QLabel(title, header);
  t->setObjectName("modalTitle");
  CaptionButton* close = new CaptionButton(CaptionButton::Close, header);
  close->setToolTip(QObject::tr("Close"));
  QObject::connect(close, &QAbstractButton::clicked, dialog, &QDialog::reject);
  hl->addWidget(t, 1);
  hl->addWidget(close);
  cv->addWidget(header);
  cv->addWidget(content, 1);

  QVBoxLayout* outer = new QVBoxLayout(dialog);
  outer->setContentsMargins(24, 20, 24, 28);
  outer->addWidget(card);

  QGraphicsDropShadowEffect* shadow = new QGraphicsDropShadowEffect(card);
  shadow->setBlurRadius(36);
  shadow->setOffset(0, 8);
  shadow->setColor(QColor(0x0F, 0x17, 0x2A, 90));
  card->setGraphicsEffect(shadow);

  new Helper(dialog);
}
