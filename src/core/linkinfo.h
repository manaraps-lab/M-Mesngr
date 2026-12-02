// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
// Link information shown per contact: network type of the peer's adapter and
// a quality level derived from a measured round-trip time. Pure helpers.
#pragma once

#include <QString>

namespace LinkInfo {

enum NetType { NetUnknown = 0, NetWired = 1, NetWifi = 2 };

// Type of the local adapter that owns `address` (0 if not found / unknown kind).
int localNetType(const QString& address);

// 0 = unknown (rtt < 0), 4 = excellent ... 1 = poor.
int qualityLevel(int rttMs);

// Smoothed update (EWMA, weight 1/4 on the new sample); first sample taken as is.
int smoothRtt(int previousMs, int sampleMs);

// Validated parse of the wire value; anything outside 0..2 becomes unknown.
int parseNetType(const QString& value);

} // namespace LinkInfo
