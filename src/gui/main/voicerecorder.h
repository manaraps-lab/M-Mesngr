// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger.
#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>

//  Records from the default microphone (Windows: winmm waveIn, no extra Qt module). Elsewhere it
//  reports "unsupported" so the menu entry can say so instead of failing silently.
class VoiceRecorder : public QObject {
  Q_OBJECT
public:
  explicit VoiceRecorder(QObject* parent = nullptr);
  ~VoiceRecorder() override;
  static bool isSupported();
  bool start(QString* error = nullptr);
  //  Stops, writes a WAV file in the temp folder and returns its path (empty when nothing was recorded).
  QString stopAndSave();
  void cancel();
  bool isRecording() const { return recording; }
  int seconds() const;

signals:
  void tick(int seconds);
  void limitReached();

private slots:
  void poll();

private:
  void closeDevice();
  bool recording = false;
  QByteArray pcm;
  QTimer timer;
  struct Impl;
  Impl* d = nullptr;
};
