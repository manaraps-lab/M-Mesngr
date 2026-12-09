// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QToolButton>

//  Flat icon button with a painted stroke glyph that follows the light/dark mode at paint time.
//  Used in the chat header and the composer. A default action (if set) supplies click, enabled
//  state and tool tip; the glyph is chosen by kind.
class GlyphButton : public QToolButton {
  Q_OBJECT
public:
  enum Kind { Search, Share, Info, Attach, Shot, Emoji, More };
  explicit GlyphButton(Kind kind, QWidget* parent = nullptr);
  Kind kind() const { return kindValue; }
  QSize sizeHint() const override { return QSize(34, 34); }

protected:
  void paintEvent(QPaintEvent* event) override;

private:
  Kind kindValue;
};
