// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QByteArray>
#include <QString>

//  Compact wire form of a flat XmlMessage (head/body of leaf text elements).
//
//  Layout: 0xB1, version, u16 head count, entries, u16 body count, entries.
//  Entry: u8 key length, key (UTF-8), u32 value length (big endian), value (UTF-8).
//
//  encode() returns an empty array for anything that is not exactly that shape
//  (nested elements, attributes, oversize fields): the caller then sends the plain
//  XML text, which every version understands. decode() accepts only well-formed
//  input within the limits below and returns an empty string otherwise; it never
//  reads past the buffer and never allocates more than the buffer holds.
namespace MessageCodec {

constexpr unsigned char kMagic = 0xB1;
constexpr unsigned char kVersion = 1;
constexpr int kMaxFields = 512;
constexpr int kMaxKeyBytes = 64;
constexpr quint32 kMaxValueBytes = 8u * 1024u * 1024u;

//  True when the payload begins with the compact marker (XML text begins with '<').
bool isCompact(const QByteArray& payload);
QByteArray encode(const QString& xmlText);
QString decode(const QByteArray& payload);

}  // namespace MessageCodec
