// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QObject>
#include <QString>
#include <QByteArray>
#include <memory>
#include "core/definitions.h"

class QTcpSocket;
class QTimer;
class QFile;
class FileDigest;
class FileCipher;

/****************************************************************************
** Class: FileSender
** Description: Handles sending files.
****************************************************************************/
class FileSender : public QObject {
  Q_OBJECT

public:
  FileSender(void);
  FileSender(QString szId, QString szLocalId, QString szPeerId, QString szFilePath, QString szFileName, qint64 nFileSize,
             QString szAddress, int nPort, FileType nType);
  ~FileSender(void);

  void init(void);
  void stop(void);
  void setPaused(bool pause);
  bool isPaused(void) const { return paused; }
  //  Connect-back: the receiver could not be dialled (one-way network) and dialled us instead. Takes that
  //  socket over and starts sending at once. False if the transfer already runs on another connection.
  bool adopt(QTcpSocket* reverseSocket);
  //  Append a SHA-256 of the file after its bytes. Only enabled when the peer
  //  agreed to it (XN_FILEHASH), so older peers keep working unchanged.
  void setDigestEnabled(bool enabled);
  //  Encrypt the content with AES-256-GCM using this per-file key (see
  //  FileCipher). Only used when the peer agreed to it; requires the digest.
  void setEncryptionKey(const QByteArray& key);
  //  Resume: skip the first `offset` bytes (the receiver already has them).
  //  Ignored unless the digest is enabled, so the whole file is still verified.
  void setStartOffset(qint64 offset) { startOffset = offset; }

  QString id;
  QString peerId;
  FileType type;

signals:
  void progressUpdated(FileMode mode, FileOp fileOp, FileType type, QString* lpszId, QString* lpszUserId, QString* lpszData);

private slots:
  void connected(void);
  void disconnected(void);
  void readyRead(void);
  void bytesWritten(qint64 bytes);
  void timer_timeout(void);

private:
  void sendFile(void);
  void pump(void);
  void fail(void);
  bool writeContent(const char* data, qint64 length);

  QString localId;
  QString filePath;
  QString fileName;
  qint64 fileSize;
  QString address;
  int port;
  qint64 sentBytes;  //  bytes of file content handed to the socket
  qint64 startOffset = 0;
  QTcpSocket* socket;
  QFile* file;
  QByteArray buffer;
  bool active = false;
  bool paused = false;
  bool finishing = false;
  bool digestEnabled = false;
  std::unique_ptr<FileDigest> digest;
  std::unique_ptr<FileCipher> cipher;
  QTimer* timer;
};

/****************************************************************************
** Class: FileReceiver
** Description: Handles receiving files.
****************************************************************************/
class FileReceiver : public QObject {
  Q_OBJECT

public:
  FileReceiver(void);
  FileReceiver(QString szId, QString szPeerId, QString szFilePath, QString szFileName, qint64 nFileSize,
               QString szAddress, int nPort, FileType nType);
  ~FileReceiver(void);

  //  sendStart=false for a connect-back socket (the sender starts on its own).
  void init(QTcpSocket* socket, bool sendStart = true);
  //  The sender did not reach us: dial it and ask it to push the file over that connection.
  void dialBack(const QString& localId);
  bool hasSocket() const { return socket != NULL; }
  void stop(void);
  void setPaused(bool pause);
  bool isPaused(void) const { return paused; }
  //  Expect a SHA-256 trailer after the file bytes and verify it. A corrupted
  //  file is deleted and reported as an error, never as complete.
  void setDigestEnabled(bool enabled);
  //  Expect AES-256-GCM records (see FileCipher) instead of raw content.
  void setEncryptionKey(const QByteArray& key);
  //  Address the peer was discovered at (used by the optional peer-address check).
  QString peerAddressText() const { return address; }
  //  Resumable receive: data goes to "<name>.manara-part" and is renamed on success.
  //  A dropped connection keeps the partial file so a re-sent file continues from it.
  void setResume(bool enabled, qint64 offset) { resume = enabled; resumeOffset = offset; }
  static QString partialPath(const QString& finalPath) { return finalPath + QStringLiteral(".manara-part"); }
  //  Size of a usable partial file for finalPath (0 = none / stale / complete).
  static qint64 resumableOffset(const QString& finalPath, qint64 fileSize);

  QString id;
  QString peerId;
  FileType type;

signals:
  void progressUpdated(FileMode mode, FileOp fileOp, FileType type, QString* lpszId, QString* lpszUserId, QString* lpszData);

private slots:
  void disconnected(void);
  void readyRead(void);
  void timer_timeout(void);

private:
  bool dialing = false;
  bool resume = false;
  qint64 resumeOffset = 0;
  QString writePath;
  bool finalize();
  void receiveFile(void);
  void fail(void);
  //  Feeds decrypted/raw content bytes to the file and the digest check.
  //  Returns false when the transfer ended (completed or failed).
  bool consume(const char* data, qint64 length);

  QString filePath;
  QString fileName;
  qint64 fileSize;
  QString address;
  int port;
  qint64 sentBytes;  //  bytes of file content received so far
  QTcpSocket* socket;
  QFile* file;
  QByteArray buffer;
  bool active = false;
  bool digestEnabled = false;
  std::unique_ptr<FileDigest> digest;
  QByteArray trailer;  //  digest bytes received after the content
  std::unique_ptr<FileCipher> cipher;
  QByteArray encIn;  //  encrypted bytes received but not yet a whole record
  QTimer* timer;
  bool paused = false;
  int numTimeOuts;
  qint64 lastPosition;
};

/****************************************************************************
** Class: MsgStream
** Description: Handles transmission and reception of TCP streaming messages.
****************************************************************************/
class MsgStream : public QObject {
  Q_OBJECT

public:
  MsgStream(void);
  MsgStream(QString szLocalId, QString szPeerId, QString szPeerAddress, int nPort);
  ~MsgStream(void);

  void init(void);
  void init(QTcpSocket* socket);
  void stop(void);
  void sendMessage(QByteArray& data);
  bool isUp(void) const;
  QString peerAddr(void) const { return peerAddress; }
  int peerPort(void) const { return port; }

  //  Largest frame accepted from a peer; a larger length field closes the
  //  connection instead of letting a remote host make us buffer without bound.
  static constexpr quint32 kMaxFrameLength = 16 * 1024 * 1024;

signals:
  void connectionLost(QString* lpszUserId);
  void messageReceived(QString* lpszUserId, QString* lpszAddress, QByteArray& data);

private slots:
  void connected(void);
  void disconnected(void);
  void readyRead(void);
  void bytesWritten(qint64 bytes);

private:
  QTcpSocket* socket;
  int port;
  QString localId;
  QString peerId;
  QString peerAddress;
  QByteArray outData;
  QByteArray inData;  //  bytes received but not yet forming a whole frame
  quint32 outDataLen;
  quint32 inDataLen;  //  length of the frame being read (valid when reading)
  bool reading;       //  frame header already parsed
};
