// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#pragma once

#include <QByteArray>
#include <QString>
#include <QtGlobal>

//  Pure helpers of the voice note feature: a note is a mono 16-bit PCM WAV file that travels as an
//  ordinary file transfer. No Windows or audio API in here, so it is unit-tested on every platform.
namespace VoiceNote {

constexpr int kSampleRate = 16000;
constexpr int kChannels = 1;
constexpr int kBitsPerSample = 16;
constexpr int kMaxSeconds = 300;   // a note stops by itself after five minutes

inline QString fileNameFor(const QString& stamp) { return QStringLiteral("MANARA-voice-") + stamp + QStringLiteral(".wav"); }

inline qint64 maxBytes() { return qint64(kSampleRate) * kChannels * (kBitsPerSample / 8) * kMaxSeconds; }

inline int secondsFor(qint64 pcmBytes) {
  const qint64 perSecond = qint64(kSampleRate) * kChannels * (kBitsPerSample / 8);
  return int(pcmBytes / perSecond);
}

inline QString durationText(int seconds) {
  return QStringLiteral("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QLatin1Char('0'));
}

inline void put16(QByteArray& b, quint16 v) {
  b.append(char(v & 0xFF));
  b.append(char((v >> 8) & 0xFF));
}
inline void put32(QByteArray& b, quint32 v) {
  for(int i = 0; i < 4; i++)
    b.append(char((v >> (8 * i)) & 0xFF));
}

//  The 44-byte RIFF/WAVE header for `dataBytes` bytes of PCM that follow it.
inline QByteArray wavHeader(quint32 dataBytes) {
  QByteArray h;
  h.append("RIFF");
  put32(h, 36 + dataBytes);
  h.append("WAVEfmt ");
  put32(h, 16);
  put16(h, 1);   // PCM
  put16(h, kChannels);
  put32(h, kSampleRate);
  put32(h, quint32(kSampleRate) * kChannels * (kBitsPerSample / 8));
  put16(h, kChannels * (kBitsPerSample / 8));
  put16(h, kBitsPerSample);
  h.append("data");
  put32(h, dataBytes);
  return h;
}

inline QByteArray wavFile(const QByteArray& pcm) { return wavHeader(quint32(pcm.size())) + pcm; }

}  // namespace VoiceNote
