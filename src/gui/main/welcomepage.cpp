// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "welcomepage.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QVBoxLayout>
#include "core/uidefinitions.h"
#include "app/application.h"

namespace {
//  Round tinted badge with a stroke glyph, drawn so it follows the light/dark tokens.
class IconBadge : public QWidget {
public:
  IconBadge(ShortcutCard::Icon icon, QWidget* parent) : QWidget(parent), kind(icon) {
    setFixedSize(46, 46);
    setAttribute(Qt::WA_TransparentForMouseEvents, true);
  }

protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const bool dark = Application::wantsDarkStyle();
    p.setPen(Qt::NoPen);
    p.setBrush(dark ? QColor(0x1E, 0x3A, 0x8A, 140) : QColor(0xDB, 0xEA, 0xFE));
    p.drawEllipse(rect());
    p.setPen(QPen(dark ? QColor(0x93, 0xC5, 0xFD) : QColor(0x25, 0x63, 0xEB), 1.9, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.translate(width() / 2.0 - 12, height() / 2.0 - 12);
    QPainterPath g;
    switch(kind) {
    case ShortcutCard::Screenshot:
      //  Selection frame with a camera lens.
      g.moveTo(3, 8);   g.lineTo(3, 4);  g.lineTo(7, 4);
      g.moveTo(17, 4);  g.lineTo(21, 4); g.lineTo(21, 8);
      g.moveTo(21, 16); g.lineTo(21, 20); g.lineTo(17, 20);
      g.moveTo(7, 20);  g.lineTo(3, 20); g.lineTo(3, 16);
      g.addEllipse(QPointF(12, 12), 3.2, 3.2);
      break;
    case ShortcutCard::QuickFile:
      g.moveTo(6, 3);  g.lineTo(14, 3); g.lineTo(19, 8); g.lineTo(19, 20);
      g.quadTo(19, 21, 18, 21); g.lineTo(7, 21); g.quadTo(6, 21, 6, 20); g.closeSubpath();
      g.moveTo(14, 3); g.lineTo(14, 8); g.lineTo(19, 8);
      g.moveTo(12.5, 17); g.lineTo(12.5, 11); g.moveTo(10, 13.5); g.lineTo(12.5, 11); g.lineTo(15, 13.5);
      break;
    case ShortcutCard::GroupChat:
      g.addEllipse(QPointF(9, 8), 3.3, 3.3);
      g.moveTo(3, 20); g.cubicTo(3, 16.6, 5.7, 14.5, 9, 14.5); g.cubicTo(12.3, 14.5, 15, 16.6, 15, 20);
      g.addEllipse(QPointF(17, 9), 2.6, 2.6);
      g.moveTo(17, 14.5); g.cubicTo(19.4, 14.6, 21, 16.4, 21, 19);
      break;
    }
    p.drawPath(g);
  }

private:
  ShortcutCard::Icon kind;
};
}  // namespace

ShortcutCard::ShortcutCard(Icon icon, const QString& title, const QString& text, QWidget* parent)
    : QPushButton(parent) {
  setObjectName("shortcutCard");
  setCursor(Qt::PointingHandCursor);
  setFocusPolicy(Qt::StrongFocus);
  setMinimumSize(170, 150);
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  setAccessibleName(title);
  QVBoxLayout* col = new QVBoxLayout(this);
  col->setContentsMargins(16, 16, 16, 14);
  col->setSpacing(6);
  IconBadge* badge = new IconBadge(icon, this);
  titleLabel = new QLabel(title, this);
  titleLabel->setObjectName("shortcutTitle");
  titleLabel->setWordWrap(true);
  textLabel = new QLabel(text, this);
  textLabel->setObjectName("shortcutText");
  textLabel->setWordWrap(true);
  keyRow = new QWidget(this);
  keyRow->setLayoutDirection(Qt::LeftToRight);
  QHBoxLayout* kr = new QHBoxLayout(keyRow);
  kr->setContentsMargins(0, 0, 0, 0);
  kr->setSpacing(4);
  keyRow->hide();
  for(QWidget* w : {static_cast<QWidget*>(titleLabel), static_cast<QWidget*>(textLabel), keyRow})
    w->setAttribute(Qt::WA_TransparentForMouseEvents, true);
  col->addWidget(badge, 0, Qt::AlignLeading);
  col->addSpacing(4);
  col->addWidget(titleLabel);
  col->addWidget(textLabel);
  col->addStretch(1);
  col->addWidget(keyRow, 0, Qt::AlignLeading);
}

void ShortcutCard::setTexts(const QString& title, const QString& text) {
  titleLabel->setText(title);
  textLabel->setText(text);
  setAccessibleName(title);
}

void ShortcutCard::setKeys(const QStringList& keys) {
  QHBoxLayout* kr = static_cast<QHBoxLayout*>(keyRow->layout());
  while(QLayoutItem* it = kr->takeAt(0)) {
    delete it->widget();
    delete it;
  }
  for(int i = 0; i < keys.size(); i++) {
    if(i > 0) {
      QLabel* plus = new QLabel(QStringLiteral("+"), keyRow);
      plus->setObjectName("keycapPlus");
      kr->addWidget(plus);
    }
    QLabel* cap = new QLabel(keys[i], keyRow);
    cap->setObjectName("keycap");
    kr->addWidget(cap);
  }
  kr->addStretch(1);
  keyRow->setVisible(!keys.isEmpty());
}

WelcomePage::WelcomePage(QWidget* parent) : QWidget(parent) {
  setObjectName("chatPlaceholder");
  setAttribute(Qt::WA_StyledBackground, true);
  QVBoxLayout* page = new QVBoxLayout(this);
  page->setContentsMargins(28, 24, 28, 24);
  page->setSpacing(18);
  page->addStretch(1);

  QFrame* card = new QFrame(this);
  card->setObjectName("welcomeCard");
  card->setMaximumWidth(720);
  QVBoxLayout* cc = new QVBoxLayout(card);
  cc->setContentsMargins(28, 24, 28, 22);
  cc->setSpacing(8);
  QLabel* logo = new QLabel(card);
  logo->setAlignment(Qt::AlignCenter);
  QPixmap lp(IDR_LOGO, "PNG");
  if(!lp.isNull())
    logo->setPixmap(lp.scaledToHeight(72, Qt::SmoothTransformation));
  heading = new QLabel(card);
  heading->setObjectName("welcomeHeading");
  heading->setAlignment(Qt::AlignCenter);
  heading->setWordWrap(true);
  hint = new QLabel(card);
  hint->setObjectName("chatPlaceholderText");
  hint->setAlignment(Qt::AlignCenter);
  hint->setWordWrap(true);
  cc->addWidget(logo);
  cc->addWidget(heading);
  cc->addWidget(hint);

  QWidget* row = new QWidget(this);
  row->setMaximumWidth(720);
  QHBoxLayout* rl = new QHBoxLayout(row);
  rl->setContentsMargins(0, 0, 0, 0);
  rl->setSpacing(14);
  cardShot = new ShortcutCard(ShortcutCard::Screenshot, QString(), QString(), row);
  cardFile = new ShortcutCard(ShortcutCard::QuickFile, QString(), QString(), row);
  cardGroup = new ShortcutCard(ShortcutCard::GroupChat, QString(), QString(), row);
  cardShot->setKeys(QStringList() << QStringLiteral("Ctrl") << QStringLiteral("Alt") << QStringLiteral("S"));
  rl->addWidget(cardShot);
  rl->addWidget(cardFile);
  rl->addWidget(cardGroup);

  overview = new QLabel(this);
  overview->setObjectName("chatPlaceholderOverview");
  overview->setAlignment(Qt::AlignCenter);
  overview->setWordWrap(true);

  page->addWidget(card, 0, Qt::AlignHCenter);
  page->addWidget(row, 0, Qt::AlignHCenter);
  page->addWidget(overview);
  page->addStretch(1);

  connect(cardShot, &QAbstractButton::clicked, this, &WelcomePage::screenshotRequested);
  connect(cardFile, &QAbstractButton::clicked, this, &WelcomePage::quickFileRequested);
  connect(cardGroup, &QAbstractButton::clicked, this, &WelcomePage::groupChatRequested);
  retranslate();
}

void WelcomePage::setUserName(const QString& name) {
  userName = name;
  retranslate();
}

void WelcomePage::retranslate() {
  heading->setText(userName.isEmpty() ? tr("Welcome to MANARA Messenger") : tr("Welcome to MANARA Messenger, %1").arg(userName));
  cardShot->setTexts(tr("Take a screenshot"), tr("Select an area of the screen; it is copied and can be sent at once."));
  cardFile->setTexts(tr("Send a quick file"), tr("Pick a person in the list, then choose the file to send."));
  cardGroup->setTexts(tr("Start a group chat"), tr("Create a room and invite people from your network."));
}
