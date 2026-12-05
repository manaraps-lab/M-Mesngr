// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#include <QtTest>
#include "core/voicenote.h"

class TstVoiceNote : public QObject {
  Q_OBJECT
private slots:
  void headerIsAValidPcmWav() {
    const QByteArray h = VoiceNote::wavHeader(32000);
    QCOMPARE(h.size(), 44);
    QCOMPARE(h.left(4), QByteArray("RIFF"));
    QCOMPARE(h.mid(8, 8), QByteArray("WAVEfmt "));
    QCOMPARE(h.mid(36, 4), QByteArray("data"));
    auto u32 = [&](int o) { return quint32(quint8(h[o])) | quint32(quint8(h[o + 1])) << 8 | quint32(quint8(h[o + 2])) << 16 | quint32(quint8(h[o + 3])) << 24; };
    auto u16 = [&](int o) { return quint16(quint8(h[o]) | quint8(h[o + 1]) << 8); };
    QCOMPARE(u32(4), quint32(36 + 32000));
    QCOMPARE(u16(20), quint16(1));            // PCM
    QCOMPARE(u16(22), quint16(1));            // mono
    QCOMPARE(u32(24), quint32(16000));        // sample rate
    QCOMPARE(u32(28), quint32(32000));        // bytes per second
    QCOMPARE(u16(32), quint16(2));            // block align
    QCOMPARE(u16(34), quint16(16));           // bits
    QCOMPARE(u32(40), quint32(32000));        // data size
  }
  void fileIsHeaderPlusData() {
    const QByteArray pcm(1234, 'x');
    const QByteArray f = VoiceNote::wavFile(pcm);
    QCOMPARE(f.size(), 44 + 1234);
    QCOMPARE(f.mid(44), pcm);
  }
  void durationsAndLimits() {
    QCOMPARE(VoiceNote::secondsFor(32000 * 3 + 5), 3);
    QCOMPARE(VoiceNote::durationText(65), QStringLiteral("1:05"));
    QCOMPARE(VoiceNote::durationText(0), QStringLiteral("0:00"));
    QCOMPARE(VoiceNote::maxBytes(), qint64(32000) * 300);
    QCOMPARE(VoiceNote::fileNameFor("20260101-101010"), QStringLiteral("MANARA-voice-20260101-101010.wav"));
  }
};
QTEST_MAIN(TstVoiceNote)
#include "tst_voicenote.moc"
