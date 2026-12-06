// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QString>

class QWidget;

//  Captures the screen the given window is on and saves it as a PNG in the temp folder.
//  The window (and its top-level) is hidden for a moment so it is not in the picture.
namespace ScreenShot {

//  File name pattern "MANARA-screenshot-yyyyMMdd-HHmmss.png". Empty string on failure.
QString captureToTemp(QWidget* hideWhileCapturing);
//  Same, but the user drags a rectangle on the picture first. Empty string when cancelled.
QString captureRegionToTemp(QWidget* hideWhileCapturing);
QString fileNameFor(const QString& stamp);

}  // namespace ScreenShot
