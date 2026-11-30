// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 MANARA Messenger contributors.
// End-to-end loopback tests of FileSender/FileReceiver and MsgStream framing.
#include <QTcpServer>
#include <QtTest>
#include <QTemporaryDir>

#include "core/filedigest.h"
#include "core/filecipher.h"
#include "network/netstreamer.h"
#include "tools/loopback.h"

struct Outcome {
  FileOp op = FO_Max;
  bool done = false;
};

class TstTransfer : public QObject {
  Q_OBJECT
private:
  QTemporaryDir dir;
  QString makeFile(const QString& name, qint64 size);
  // Runs one transfer; returns {sender outcome, receiver outcome}.
  QPair<Outcome, Outcome> run(const QString& src, const QString& dst, bool senderDigest, bool receiverDigest,
                              qint64 flipAt = -1, qint64 cutAt = -1, const QByteArray& senderKey = QByteArray(),
                              const QByteArray& receiverKey = QByteArray(), qint64 resumeAt = -1);
private slots:
  void initTestCase() { QVERIFY(dir.isValid()); }
  void withDigestArrivesIntact_data();
  void withDigestArrivesIntact();
  void legacyPeerStillWorks();
  void encryptedArrivesIntact_data();
  void encryptedArrivesIntact();
  void encryptedContentIsNotOnTheWire();
  void encryptedCorruptionIsDetected_data();
  void encryptedCorruptionIsDetected();
  void encryptedTruncationIsAnError();
  void wrongKeyIsAnError();
  void connectBackDeliversTheFile();
  void throughput();
  void pauseHoldsAndResumeCompletes();
  void senderPauseHoldsAndResumeCompletes();
  void resumeContinuesAPartialFile();
  void resumeRejectsAWrongPartial();
  void interruptedTransferCanBeResumed();
  void resumedAndEncrypted();
  void corruptionIsDetected();
  void truncationIsAnError();
  void msgStreamSplitHeader();
  void msgStreamRejectsHugeFrame();
};

QString TstTransfer::makeFile(const QString& name, qint64 size) {
  QString path = dir.filePath(name);
  QFile f(path);
  f.open(QIODevice::WriteOnly);
  QByteArray block(65536, 0);
  quint32 x = 12345u + quint32(size);
  qint64 left = size;
  while(left > 0) {
    for(int i = 0; i < block.size(); ++i) { x = x * 1664525u + 1013904223u; block[i] = char(x >> 24); }
    qint64 n = qMin<qint64>(left, block.size());
    f.write(block.constData(), n);
    left -= n;
  }
  return path;
}

QPair<Outcome, Outcome> TstTransfer::run(const QString& src, const QString& dst, bool senderDigest,
                                         bool receiverDigest, qint64 flipAt, qint64 cutAt, const QByteArray& senderKey,
                                         const QByteArray& receiverKey, qint64 resumeAt) {
  const QString id(32, 'a');
  const qint64 size = QFileInfo(src).size();
  LoopbackServer server;
  QScopedPointer<TamperProxy> proxy;
  quint16 port = server.port();
  if(flipAt >= 0 || cutAt >= 0) {
    proxy.reset(new TamperProxy(server.port(), flipAt, cutAt));
    port = proxy->port();
  }

  FileReceiver receiver(id, "alice", dst, "x", size, "127.0.0.1", port, FT_Normal);
  receiver.setDigestEnabled(receiverDigest);
  if(!receiverKey.isEmpty())
    receiver.setEncryptionKey(receiverKey);
  if(resumeAt >= 0)
    receiver.setResume(true, resumeAt);
  server.setReceiver(&receiver);
  FileSender sender(id, "bob", "alice", src, "x", size, "127.0.0.1", port, FT_Normal);
  sender.setDigestEnabled(senderDigest);
  if(resumeAt > 0)
    sender.setStartOffset(resumeAt);
  if(!senderKey.isEmpty())
    sender.setEncryptionKey(senderKey);

  Outcome rx, tx;
  connect(&receiver, &FileReceiver::progressUpdated, [&](FileMode, FileOp op, FileType, QString*, QString*, QString*) {
    if(op == FO_Complete || op == FO_Error) { rx.op = op; rx.done = true; }
  });
  connect(&sender, &FileSender::progressUpdated, [&](FileMode, FileOp op, FileType, QString*, QString*, QString*) {
    if(op == FO_Complete || op == FO_Error) { tx.op = op; tx.done = true; }
  });
  sender.init();
  QTest::qWait(10);
  QElapsedTimer t; t.start();
  while((!rx.done || !tx.done) && t.elapsed() < 30000) QTest::qWait(5);
  // give a failing side time to report if the other already finished
  QTest::qWait(200);
  return qMakePair(tx, rx);
}

void TstTransfer::withDigestArrivesIntact_data() {
  QTest::addColumn<qint64>("size");
  QTest::newRow("empty") << qint64(0);
  QTest::newRow("1 byte") << qint64(1);
  QTest::newRow("one chunk exact") << qint64(512 * 1024);
  QTest::newRow("chunk+1") << qint64(512 * 1024 + 1);
  QTest::newRow("odd 5.3MB") << qint64(5 * 1024 * 1024 + 333);
}

void TstTransfer::withDigestArrivesIntact() {
  QFETCH(qint64, size);
  QString src = makeFile("src.bin", size), dst = dir.filePath("dst.bin");
  QFile::remove(dst);
  auto r = run(src, dst, true, true);
  QVERIFY(r.second.done);
  QCOMPARE(int(r.second.op), int(FO_Complete));
  QVERIFY(r.first.done);
  QCOMPARE(int(r.first.op), int(FO_Complete));
  QCOMPARE(QFileInfo(dst).size(), size);
  QCOMPARE(FileDigest::ofFile(dst), FileDigest::ofFile(src));
}

void TstTransfer::pauseHoldsAndResumeCompletes() {
  const qint64 size = 96LL * 1024 * 1024;
  QString src = makeFile("pause.bin", size), dst = dir.filePath("pause.out");
  QFile::remove(dst);
  const QString id(32, 'b');
  LoopbackServer server;
  FileReceiver receiver(id, "alice", dst, "x", size, "127.0.0.1", server.port(), FT_Normal);
  receiver.setDigestEnabled(true);
  receiver.setPaused(true);
  server.setReceiver(&receiver);
  FileSender sender(id, "bob", "alice", src, "x", size, "127.0.0.1", server.port(), FT_Normal);
  sender.setDigestEnabled(true);
  bool rxDone = false, rxError = false;
  connect(&receiver, &FileReceiver::progressUpdated, [&](FileMode, FileOp op, FileType, QString*, QString*, QString*) {
    if(op == FO_Complete) rxDone = true;
    if(op == FO_Error) rxError = true;
  });
  sender.init();
  QTest::qWait(2500);
  QVERIFY2(!rxDone && !rxError, qPrintable(QString("done=%1 error=%2").arg(rxDone).arg(rxError)));
  receiver.setPaused(false);
  QElapsedTimer t; t.start();
  while(!rxDone && !rxError && t.elapsed() < 30000) QTest::qWait(5);
  QVERIFY(rxDone);
  QCOMPARE(FileDigest::ofFile(dst), FileDigest::ofFile(src));
}

void TstTransfer::senderPauseHoldsAndResumeCompletes() {
  const qint64 size = 96LL * 1024 * 1024;
  QString src = makeFile("spause.bin", size), dst = dir.filePath("spause.out");
  QFile::remove(dst);
  const QString id(32, 'b');
  LoopbackServer server;
  FileReceiver receiver(id, "alice", dst, "x", size, "127.0.0.1", server.port(), FT_Normal);
  receiver.setDigestEnabled(true);
  server.setReceiver(&receiver);
  FileSender sender(id, "bob", "alice", src, "x", size, "127.0.0.1", server.port(), FT_Normal);
  sender.setDigestEnabled(true);
  sender.setPaused(true);
  bool rxDone = false, rxError = false;
  connect(&receiver, &FileReceiver::progressUpdated, [&](FileMode, FileOp op, FileType, QString*, QString*, QString*) {
    if(op == FO_Complete) rxDone = true;
    if(op == FO_Error) rxError = true;
  });
  sender.init();
  QTest::qWait(2500);
  QVERIFY2(!rxDone && !rxError, qPrintable(QString("done=%1 error=%2").arg(rxDone).arg(rxError)));
  sender.setPaused(false);
  QElapsedTimer t; t.start();
  while(!rxDone && !rxError && t.elapsed() < 30000) QTest::qWait(5);
  QVERIFY(rxDone);
  QCOMPARE(FileDigest::ofFile(dst), FileDigest::ofFile(src));
}

void TstTransfer::legacyPeerStillWorks() {
  for(qint64 size : {qint64(0), qint64(777), qint64(3 * 1024 * 1024 + 5)}) {
    QString src = makeFile("src2.bin", size), dst = dir.filePath("dst2.bin");
    QFile::remove(dst);
    auto r = run(src, dst, false, false);
    QVERIFY2(r.second.done && r.second.op == FO_Complete, qPrintable(QString::number(size)));
    QCOMPARE(FileDigest::ofFile(dst), FileDigest::ofFile(src));
  }
}

void TstTransfer::connectBackDeliversTheFile() {
  //  One-way network: the sender cannot reach the receiver, the receiver can reach the sender.
  const QByteArray key = FileCipher::randomKey();
  QString src = makeFile("cb.bin", 5 * 1024 * 1024 + 11), dst = dir.filePath("cb.out");
  QFile::remove(dst);
  const qint64 size = QFileInfo(src).size();
  const QString id(32, 'c');
  QTcpServer server;
  QVERIFY(server.listen(QHostAddress::LocalHost, 0));
  FileReceiver receiver(id, "alice", dst, "x", size, "127.0.0.1", server.serverPort(), FT_Normal);
  receiver.setDigestEnabled(true);
  receiver.setEncryptionKey(key);
  FileSender sender(id, "bob", "alice", src, "x", size, "127.0.0.1", 1 /* nothing listens here */, FT_Normal);
  sender.setDigestEnabled(true);
  sender.setEncryptionKey(key);
  bool adopted = false, handshakeOk = false, rxDone = false;
  FileOp rxOp = FO_Error;
  connect(&server, &QTcpServer::newConnection, [&]() {
    QTcpSocket* s = server.nextPendingConnection();
    connect(s, &QIODevice::readyRead, [&, s]() {
      s->disconnect();
      const QByteArray b = s->read(64);
      handshakeOk = b.startsWith("FILR") && b.mid(4, 32) == id.toLatin1() && b.mid(36) == "alice";
      adopted = sender.adopt(s);
    });
  });
  connect(&receiver, &FileReceiver::progressUpdated, [&](FileMode, FileOp op, FileType, QString*, QString*, QString*) {
    if(op == FO_Complete || op == FO_Error) { rxOp = op; rxDone = true; }
  });
  sender.init();
  QTest::qWait(50);
  receiver.dialBack("alice");
  QTRY_VERIFY_WITH_TIMEOUT(rxDone, 20000);
  QVERIFY(handshakeOk);
  QVERIFY(adopted);
  QCOMPARE(int(rxOp), int(FO_Complete));
  QCOMPARE(FileDigest::ofFile(dst), FileDigest::ofFile(src));
}

void TstTransfer::throughput() {
  //  Loopback throughput (CPU/disk bound, not a network figure). Set MANARA_BENCH_MB to run it.
  const qint64 mb = qEnvironmentVariableIntValue("MANARA_BENCH_MB");
  if(mb <= 0)
    QSKIP("set MANARA_BENCH_MB=256 to run the throughput measurement");
  const qint64 size = mb * 1024 * 1024;
  QString src = makeFile("bench.bin", size), dst = dir.filePath("bench.out");
  struct Mode { const char* name; bool digest; QByteArray key; };
  const QList<Mode> modes = {{"plain", false, QByteArray()}, {"sha256", true, QByteArray()},
                             {"sha256+aes-gcm", true, FileCipher::randomKey()}};
  for(const Mode& m : modes) {
    QFile::remove(dst);
    QElapsedTimer t; t.start();
    auto r = run(src, dst, m.digest, m.digest, -1, -1, m.key, m.key);
    const double sec = t.elapsed() / 1000.0;
    QVERIFY(r.second.done && r.second.op == FO_Complete);
    qInfo("BENCH %-16s %lld MB in %.2f s = %.0f MB/s", m.name, static_cast<long long>(mb), sec, mb / sec);
  }
}

void TstTransfer::resumeContinuesAPartialFile() {
  const qint64 size = 3 * 1024 * 1024 + 17, cut = 1234567;
  QString src = makeFile("rsrc.bin", size), dst = dir.filePath("rdst.bin");
  QFile::remove(dst);
  QFile in(src), part(FileReceiver::partialPath(dst));
  QVERIFY(in.open(QIODevice::ReadOnly) && part.open(QIODevice::WriteOnly));
  part.write(in.read(cut));
  part.close();
  auto r = run(src, dst, true, true, -1, -1, QByteArray(), QByteArray(), cut);
  QCOMPARE(int(r.second.op), int(FO_Complete));
  QCOMPARE(int(r.first.op), int(FO_Complete));
  QCOMPARE(FileDigest::ofFile(dst), FileDigest::ofFile(src));
  QVERIFY(!QFile::exists(FileReceiver::partialPath(dst)));
}

void TstTransfer::resumeRejectsAWrongPartial() {
  const qint64 size = 2 * 1024 * 1024, cut = 500000;
  QString src = makeFile("wsrc.bin", size), dst = dir.filePath("wdst.bin");
  QFile::remove(dst);
  QFile part(FileReceiver::partialPath(dst));
  QVERIFY(part.open(QIODevice::WriteOnly));
  part.write(QByteArray(cut, 'Z'));  // right length, wrong content
  part.close();
  auto r = run(src, dst, true, true, -1, -1, QByteArray(), QByteArray(), cut);
  QCOMPARE(int(r.second.op), int(FO_Error));
  QVERIFY(!QFile::exists(dst));
  QVERIFY(!QFile::exists(FileReceiver::partialPath(dst)));
}

void TstTransfer::interruptedTransferCanBeResumed() {
  const qint64 size = 6 * 1024 * 1024 + 5;
  QString src = makeFile("isrc.bin", size), dst = dir.filePath("idst.bin");
  QFile::remove(dst);
  QFile::remove(FileReceiver::partialPath(dst));
  auto r = run(src, dst, true, true, -1, 2000000, QByteArray(), QByteArray(), 0);
  QCOMPARE(int(r.second.op), int(FO_Error));
  QVERIFY(!QFile::exists(dst));
  const qint64 have = QFileInfo(FileReceiver::partialPath(dst)).size();
  QVERIFY(have > 0 && have < size);
  QCOMPARE(FileReceiver::resumableOffset(dst, size), have);
  auto r2 = run(src, dst, true, true, -1, -1, QByteArray(), QByteArray(), have);
  QCOMPARE(int(r2.second.op), int(FO_Complete));
  QCOMPARE(FileDigest::ofFile(dst), FileDigest::ofFile(src));
  QVERIFY(!QFile::exists(FileReceiver::partialPath(dst)));
}

void TstTransfer::resumedAndEncrypted() {
  const qint64 size = 5 * 1024 * 1024 + 99;
  QString src = makeFile("esrc.bin", size), dst = dir.filePath("edst.bin");
  QFile::remove(dst);
  QFile::remove(FileReceiver::partialPath(dst));
  const QByteArray key = FileCipher::randomKey();
  auto r = run(src, dst, true, true, -1, 1500000, key, key, 0);
  QCOMPARE(int(r.second.op), int(FO_Error));
  const qint64 have = QFileInfo(FileReceiver::partialPath(dst)).size();
  QVERIFY(have > 0);
  const QByteArray key2 = FileCipher::randomKey();  // a new offer means a new key
  auto r2 = run(src, dst, true, true, -1, -1, key2, key2, have);
  QCOMPARE(int(r2.second.op), int(FO_Complete));
  QCOMPARE(FileDigest::ofFile(dst), FileDigest::ofFile(src));
}

void TstTransfer::corruptionIsDetected() {
  QString src = makeFile("src3.bin", 2 * 1024 * 1024), dst = dir.filePath("dst3.bin");
  QFile::remove(dst);
  auto r = run(src, dst, true, true, /*flipAt*/ 1000000);
  QVERIFY(r.second.done);
  QCOMPARE(int(r.second.op), int(FO_Error));   // never reported complete
  QVERIFY2(!QFile::exists(dst), "corrupt file must be deleted");
}

void TstTransfer::truncationIsAnError() {
  QString src = makeFile("src4.bin", 2 * 1024 * 1024), dst = dir.filePath("dst4.bin");
  QFile::remove(dst);
  auto r = run(src, dst, true, true, -1, /*cutAt*/ 1000000);
  QVERIFY(r.second.done);
  QCOMPARE(int(r.second.op), int(FO_Error));
  QVERIFY2(!QFile::exists(dst), "partial file must be deleted");
}

void TstTransfer::encryptedArrivesIntact_data() {
  QTest::addColumn<qint64>("size");
  QTest::newRow("empty") << qint64(0);
  QTest::newRow("1 byte") << qint64(1);
  QTest::newRow("one chunk exact") << qint64(512 * 1024);
  QTest::newRow("chunk+1") << qint64(512 * 1024 + 1);
  QTest::newRow("odd 5.3MB") << qint64(5 * 1024 * 1024 + 333);
}

void TstTransfer::encryptedArrivesIntact() {
  QFETCH(qint64, size);
  const QByteArray key = FileCipher::randomKey();
  QString src = makeFile("src5.bin", size), dst = dir.filePath("dst5.bin");
  QFile::remove(dst);
  auto r = run(src, dst, true, true, -1, -1, key, key);
  QVERIFY(r.second.done);
  QCOMPARE(int(r.second.op), int(FO_Complete));
  QVERIFY(r.first.done);
  QCOMPARE(int(r.first.op), int(FO_Complete));
  QCOMPARE(QFileInfo(dst).size(), size);
  QCOMPARE(FileDigest::ofFile(dst), FileDigest::ofFile(src));
}

//  A recognisable plaintext must not appear in what crosses the socket.
void TstTransfer::encryptedContentIsNotOnTheWire() {
  const QString src = dir.filePath("plain.bin"), dst = dir.filePath("plain_dst.bin");
  {
    QFile f(src);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(QByteArray("SECRET-MARKER-0123456789 ").repeated(40000));  // ~1 MB
  }
  QFile::remove(dst);
  const QByteArray key = FileCipher::randomKey();
  const QString id(32, 'a');
  const qint64 size = QFileInfo(src).size();
  LoopbackServer server;
  QByteArray seen;
  TapProxy tap(server.port(), &seen);
  FileReceiver receiver(id, "alice", dst, "x", size, "127.0.0.1", tap.port(), FT_Normal);
  receiver.setDigestEnabled(true);
  receiver.setEncryptionKey(key);
  server.setReceiver(&receiver);
  FileSender sender(id, "bob", "alice", src, "x", size, "127.0.0.1", tap.port(), FT_Normal);
  sender.setDigestEnabled(true);
  sender.setEncryptionKey(key);
  bool done = false;
  connect(&receiver, &FileReceiver::progressUpdated, [&](FileMode, FileOp op, FileType, QString*, QString*, QString*) {
    if(op == FO_Complete || op == FO_Error) done = true;
  });
  sender.init();
  QTRY_VERIFY_WITH_TIMEOUT(done, 20000);
  QCOMPARE(FileDigest::ofFile(dst), FileDigest::ofFile(src));
  QVERIFY2(seen.size() > size, "stream should carry the content plus record overhead");
  QVERIFY2(!seen.contains("SECRET-MARKER"), "plaintext leaked onto the wire");
}

void TstTransfer::encryptedCorruptionIsDetected_data() {
  QTest::addColumn<qint64>("flipAt");
  QTest::newRow("in a ciphertext byte") << qint64(1000000);
  QTest::newRow("in the first record header") << qint64(2);
  QTest::newRow("in a tag") << qint64(4 + 512 * 1024 + 3);
}

void TstTransfer::encryptedCorruptionIsDetected() {
  QFETCH(qint64, flipAt);
  const QByteArray key = FileCipher::randomKey();
  QString src = makeFile("src6.bin", 2 * 1024 * 1024), dst = dir.filePath("dst6.bin");
  QFile::remove(dst);
  auto r = run(src, dst, true, true, flipAt, -1, key, key);
  QVERIFY(r.second.done);
  QCOMPARE(int(r.second.op), int(FO_Error));
  QVERIFY2(!QFile::exists(dst), "tampered file must be deleted");
}

void TstTransfer::encryptedTruncationIsAnError() {
  const QByteArray key = FileCipher::randomKey();
  QString src = makeFile("src7.bin", 2 * 1024 * 1024), dst = dir.filePath("dst7.bin");
  QFile::remove(dst);
  auto r = run(src, dst, true, true, -1, 1000000, key, key);
  QVERIFY(r.second.done);
  QCOMPARE(int(r.second.op), int(FO_Error));
  QVERIFY2(!QFile::exists(dst), "partial file must be deleted");
}

void TstTransfer::wrongKeyIsAnError() {
  QString src = makeFile("src8.bin", 600 * 1024), dst = dir.filePath("dst8.bin");
  QFile::remove(dst);
  auto r = run(src, dst, true, true, -1, -1, FileCipher::randomKey(), FileCipher::randomKey());
  QVERIFY(r.second.done);
  QCOMPARE(int(r.second.op), int(FO_Error));
  QVERIFY2(!QFile::exists(dst), "undecryptable file must not be left behind");
}

static QByteArray frame(const QByteArray& payload) {
  QByteArray out;
  QDataStream s(&out, QIODevice::WriteOnly);
  s.setVersion(QDataStream::Qt_5_15);
  s << quint32(payload.size());
  out.append(payload);
  return out;
}

void TstTransfer::msgStreamSplitHeader() {
  QTcpServer server;
  QVERIFY(server.listen(QHostAddress::LocalHost, 0));
  QTcpSocket client;
  client.connectToHost(QHostAddress::LocalHost, server.serverPort());
  QVERIFY(client.waitForConnected(3000));
  QVERIFY(server.waitForNewConnection(3000));
  QTcpSocket* accepted = server.nextPendingConnection();
  MsgStream stream("me", "peer", "127.0.0.1", 0);
  stream.init(accepted);
  QStringList got;
  connect(&stream, &MsgStream::messageReceived, [&](QString*, QString*, QByteArray& d) { got << QString::fromUtf8(d); });

  QByteArray all = frame("hello") + frame("") + frame(QByteArray(100000, 'x'));
  for(int i = 0; i < all.size(); i += 3) {   // 3-byte pieces split every header
    client.write(all.mid(i, 3));
    client.flush();
    if(i % 600 == 0) QTest::qWait(1);
  }
  QTRY_COMPARE_WITH_TIMEOUT(got.size(), 3, 5000);
  QCOMPARE(got[0], QString("hello"));
  QCOMPARE(got[1], QString(""));
  QCOMPARE(got[2].size(), 100000);
}

void TstTransfer::msgStreamRejectsHugeFrame() {
  QTcpServer server;
  QVERIFY(server.listen(QHostAddress::LocalHost, 0));
  QTcpSocket client;
  client.connectToHost(QHostAddress::LocalHost, server.serverPort());
  QVERIFY(client.waitForConnected(3000));
  QVERIFY(server.waitForNewConnection(3000));
  QTcpSocket* accepted = server.nextPendingConnection();
  MsgStream stream("me", "peer", "127.0.0.1", 0);
  stream.init(accepted);
  int msgs = 0, lost = 0;
  connect(&stream, &MsgStream::messageReceived, [&](QString*, QString*, QByteArray&) { ++msgs; });
  connect(&stream, &MsgStream::connectionLost, [&](QString*) { ++lost; });
  QByteArray bad;
  QDataStream s(&bad, QIODevice::WriteOnly);
  s << quint32(0xFFFFFFF0u);
  client.write(bad);
  client.flush();
  QTRY_COMPARE_WITH_TIMEOUT(lost, 1, 5000);
  QCOMPARE(msgs, 0);
}

QTEST_GUILESS_MAIN(TstTransfer)
#include "tst_transfer.moc"
