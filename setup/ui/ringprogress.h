// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QPropertyAnimation>
#include <QWidget>

//  The logo inside a ring that fills in orange while installing and turns into a green check when done.
class RingProgress : public QWidget {
  Q_OBJECT
  Q_PROPERTY(qreal shown READ shown WRITE setShown)
public:
  explicit RingProgress(QWidget* parent = nullptr);
  void setValue(int percent);          // 0..100, animated
  void setDone(bool ok);               // success: green ring + check
  void setFailed();                    // red ring + cross
  void reset();
  int value() const { return target; }
  qreal shown() const { return shownValue; }
  void setShown(qreal v);
  QSize sizeHint() const override { return QSize(210, 210); }

protected:
  void paintEvent(QPaintEvent*) override;

private:
  enum State { Running, Success, Failure };
  int target = 0;
  qreal shownValue = 0;
  State state = Running;
  QPropertyAnimation anim;
  QPixmap logo;
};
