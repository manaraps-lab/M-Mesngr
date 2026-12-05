// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#include "voicerecorder.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

#include "core/voicenote.h"

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>

namespace {
constexpr int kBuffers = 4;
constexpr DWORD kBufferBytes = VoiceNote::kSampleRate * 2 / 5;   // 0.4 s of 16-bit mono
}

struct VoiceRecorder::Impl {
  HWAVEIN dev = nullptr;
  WAVEHDR hdr[kBuffers];
  QByteArray store[kBuffers];
};
#else
struct VoiceRecorder::Impl {};
#endif

VoiceRecorder::VoiceRecorder(QObject* parent) : QObject(parent), d(new Impl) {
  timer.setInterval(100);
  connect(&timer, &QTimer::timeout, this, &VoiceRecorder::poll);
}

VoiceRecorder::~VoiceRecorder() {
  cancel();
  delete d;
}

bool VoiceRecorder::isSupported() {
#ifdef Q_OS_WIN
  return waveInGetNumDevs() > 0;
#else
  return false;
#endif
}

int VoiceRecorder::seconds() const { return VoiceNote::secondsFor(pcm.size()); }

bool VoiceRecorder::start(QString* error) {
#ifdef Q_OS_WIN
  if(recording)
    return true;
  WAVEFORMATEX fmt;
  ZeroMemory(&fmt, sizeof(fmt));
  fmt.wFormatTag = WAVE_FORMAT_PCM;
  fmt.nChannels = VoiceNote::kChannels;
  fmt.nSamplesPerSec = VoiceNote::kSampleRate;
  fmt.wBitsPerSample = VoiceNote::kBitsPerSample;
  fmt.nBlockAlign = fmt.nChannels * fmt.wBitsPerSample / 8;
  fmt.nAvgBytesPerSec = fmt.nSamplesPerSec * fmt.nBlockAlign;
  if(waveInOpen(&d->dev, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
    d->dev = nullptr;
    if(error)
      *error = QStringLiteral("no microphone");
    return false;
  }
  pcm.clear();
  for(int i = 0; i < kBuffers; i++) {
    d->store[i].resize(int(kBufferBytes));
    ZeroMemory(&d->hdr[i], sizeof(WAVEHDR));
    d->hdr[i].lpData = d->store[i].data();
    d->hdr[i].dwBufferLength = kBufferBytes;
    waveInPrepareHeader(d->dev, &d->hdr[i], sizeof(WAVEHDR));
    waveInAddBuffer(d->dev, &d->hdr[i], sizeof(WAVEHDR));
  }
  if(waveInStart(d->dev) != MMSYSERR_NOERROR) {
    closeDevice();
    if(error)
      *error = QStringLiteral("could not start recording");
    return false;
  }
  recording = true;
  timer.start();
  return true;
#else
  if(error)
    *error = QStringLiteral("unsupported on this system");
  return false;
#endif
}

void VoiceRecorder::poll() {
#ifdef Q_OS_WIN
  if(!recording || !d->dev)
    return;
  const int before = seconds();
  for(int i = 0; i < kBuffers; i++) {
    WAVEHDR& h = d->hdr[i];
    if(h.dwFlags & WHDR_DONE) {
      pcm.append(h.lpData, int(h.dwBytesRecorded));
      h.dwBytesRecorded = 0;
      h.dwFlags &= ~DWORD(WHDR_DONE);
      waveInAddBuffer(d->dev, &h, sizeof(WAVEHDR));
    }
  }
  if(seconds() != before)
    emit tick(seconds());
  if(pcm.size() >= VoiceNote::maxBytes()) {
    timer.stop();
    emit limitReached();
  }
#endif
}

void VoiceRecorder::closeDevice() {
#ifdef Q_OS_WIN
  if(d->dev) {
    waveInReset(d->dev);   // returns every queued buffer as done
    for(int i = 0; i < kBuffers; i++) {
      WAVEHDR& h = d->hdr[i];
      if((h.dwFlags & WHDR_DONE) && recording)
        pcm.append(h.lpData, int(h.dwBytesRecorded));
      waveInUnprepareHeader(d->dev, &h, sizeof(WAVEHDR));
    }
    waveInClose(d->dev);
    d->dev = nullptr;
  }
#endif
}

QString VoiceRecorder::stopAndSave() {
  timer.stop();
  if(recording)
    closeDevice();
  recording = false;
  if(pcm.size() > VoiceNote::maxBytes())
    pcm.truncate(int(VoiceNote::maxBytes()));
  if(pcm.size() < VoiceNote::kSampleRate)   // under ~0.5 s: not a message
    return QString();
  const QDir dir(QStandardPaths::writableLocation(QStandardPaths::TempLocation));
  const QString path = dir.filePath(VoiceNote::fileNameFor(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"))));
  QFile f(path);
  if(!f.open(QIODevice::WriteOnly))
    return QString();
  const bool ok = f.write(VoiceNote::wavFile(pcm)) > 0;
  f.close();
  pcm.clear();
  return ok ? path : QString();
}

void VoiceRecorder::cancel() {
  timer.stop();
  if(recording)
    closeDevice();
  recording = false;
  pcm.clear();
}
