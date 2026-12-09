// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QString>

class QDialog;

//  Unified modal look (design spec): frameless card, 12 px corners, soft shadow, a title row with a
//  close button, and a blurred + dimmed backdrop over the main window while the dialog is shown.
//  The dialog's existing layout is moved into the card unchanged, so no behaviour changes.
namespace ModalFrame {
void apply(QDialog* dialog, const QString& title);
}
