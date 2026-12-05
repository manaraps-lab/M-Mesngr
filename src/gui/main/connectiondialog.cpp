// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "connectiondialog.h"

#include "core/connectiondoctor.h"
#include "core/discoveryranges.h"
#include "core/definitions.h"
#include "core/settings.h"

#include <QAbstractSocket>
#include <QEventLoop>
#include <QFile>
#include <QHostAddress>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkInterface>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QTcpSocket>
#include <QTimer>
#include <QVBoxLayout>

using namespace ConnectionDoctor;

namespace {

int tcpPort() {
  lmcSettings st;
  int port = st.value(IDS_TCPPORT, IDS_TCPPORT_VAL).toString().trimmed().toInt();
  return port > 0 ? port : IDS_TCPPORT_LEGACY_VAL;
}

QList<QPair<QHostAddress, int>> localNets() {
  QList<QPair<QHostAddress, int>> nets;
  for(const QNetworkInterface& ni : QNetworkInterface::allInterfaces()) {
    if(!(ni.flags() & QNetworkInterface::IsUp) || (ni.flags() & QNetworkInterface::IsLoopBack))
      continue;
    for(const QNetworkAddressEntry& e : ni.addressEntries())
      if(e.ip().protocol() == QAbstractSocket::IPv4Protocol && e.prefixLength() > 0)
        nets << qMakePair(e.ip(), e.prefixLength());
  }
  return nets;
}

//  One TCP try (3.5 s): connected / refused / silent.
void tryConnect(const QHostAddress& peer, bool* connected, bool* refused) {
  QTcpSocket sock;
  QEventLoop loop;
  QTimer limit;
  limit.setSingleShot(true);
  QObject::connect(&limit, &QTimer::timeout, &loop, &QEventLoop::quit);
  QObject::connect(&sock, &QTcpSocket::connected, &loop, &QEventLoop::quit);
  QObject::connect(&sock, &QAbstractSocket::errorOccurred, &loop, &QEventLoop::quit);
  limit.start(3500);
  sock.connectToHost(peer, quint16(tcpPort()));
  loop.exec();
  *connected = sock.state() == QAbstractSocket::ConnectedState;
  *refused = !*connected && sock.error() == QAbstractSocket::ConnectionRefusedError;
  sock.abort();
}

//  Windows only: does the firewall have an inbound rule that mentions MANARA? (the installer adds one)
bool firewallRulePresent(bool* checked) {
  *checked = false;
#ifdef Q_OS_WIN
  QProcess p;
  p.start(QStringLiteral("netsh"), {QStringLiteral("advfirewall"), QStringLiteral("firewall"), QStringLiteral("show"),
                                    QStringLiteral("rule"), QStringLiteral("name=all"), QStringLiteral("dir=in")});
  if(!p.waitForFinished(8000))
    return true;
  *checked = true;
  return QString::fromLocal8Bit(p.readAllStandardOutput()).contains(QLatin1String("MANARA"), Qt::CaseInsensitive);
#else
  return true;
#endif
}

bool listedAlready(const QHostAddress& peer) {
  lmcSettings st;
  QStringList specs = st.value(IDS_DISCOVERY_RANGES).toString().split(',', Qt::SkipEmptyParts);
  specs << DiscoveryRanges::readFile(DiscoveryRanges::userFilePath());
  return DiscoveryRanges::expand(specs).contains(peer);
}

}  // namespace

lmcConnectionDialog::lmcConnectionDialog(QWidget* parent) : QDialog(parent) {
  setWindowTitle(tr("Find a device"));
  setMinimumWidth(460);
  QVBoxLayout* l = new QVBoxLayout(this);
  QLabel* hint = new QLabel(tr("Type the other device's address (for example 192.168.18.25). On that device you can read it "
                               "in Settings > Network or with ipconfig."));
  hint->setWordWrap(true);
  l->addWidget(hint);
  addressEdit = new QLineEdit;
  addressEdit->setPlaceholderText(QStringLiteral("192.168.18.25"));
  addressEdit->setLayoutDirection(Qt::LeftToRight);
  l->addWidget(addressEdit);
  resultView = new QPlainTextEdit;
  resultView->setReadOnly(true);
  resultView->setMinimumHeight(150);
  l->addWidget(resultView, 1);
  QHBoxLayout* row = new QHBoxLayout;
  checkButton = new QPushButton(tr("Check"));
  addButton = new QPushButton(tr("Add and search"));
  addButton->setToolTip(tr("Remember this address and look for the device there"));
  row->addWidget(checkButton);
  row->addWidget(addButton);
  row->addStretch();
  QPushButton* close = new QPushButton(tr("Close"));
  row->addWidget(close);
  l->addLayout(row);
  connect(checkButton, &QPushButton::clicked, this, &lmcConnectionDialog::check);
  connect(addButton, &QPushButton::clicked, this, &lmcConnectionDialog::addAndSearch);
  connect(close, &QPushButton::clicked, this, &QDialog::accept);
  connect(addressEdit, &QLineEdit::returnPressed, this, &lmcConnectionDialog::check);
}

QString lmcConnectionDialog::address() const {
  return addressEdit->text().trimmed();
}

void lmcConnectionDialog::check() {
  Facts f;
  f.peer = QHostAddress(address());
  f.localNets = localNets();
  f.alreadyListed = isPrivateV4(f.peer) && listedAlready(f.peer);
  const bool valid = isPrivateV4(f.peer) && !f.localNets.isEmpty();
  if(valid) {
    bool self = false;
    for(const auto& n : f.localNets)
      self |= (n.first == f.peer);
    if(!self) {
      resultView->setPlainText(tr("Checking..."));
      checkButton->setEnabled(false);
      qApp->processEvents();
      f.tcpTried = true;
      tryConnect(f.peer, &f.tcpConnected, &f.tcpRefused);
      f.firewallRulePresent = firewallRulePresent(&f.firewallChecked);
      checkButton->setEnabled(true);
    }
  }
  QStringList lines;
  for(Finding x : analyze(f)) {
    switch(x) {
    case BadAddress: lines << tr("This is not a local network address. Use an address like 192.168.x.x or 10.x.x.x."); break;
    case SameAddress: lines << tr("This is the address of this device."); break;
    case NoNetwork: lines << tr("This device has no active network connection."); break;
    case SameSubnet: lines << tr("The device is on the same network as this one."); break;
    case OtherSubnet:
      lines << tr("The device is on a different network (for example cable vs Wi-Fi). The program does not find it by itself "
                  "there: press \"Add and search\".");
      break;
    case AlreadyListed: lines << tr("This address is already in the search list."); break;
    case Reachable: lines << tr("The device answered: the connection from here to it works."); break;
    case Refused:
      lines << tr("The device is reachable but refused the connection: MANARA Messenger is probably not running there, "
                  "or it uses another port.");
      break;
    case TimedOut:
      lines << tr("No answer. Likely reasons: the device is off, the address is wrong, or its firewall blocks the program "
                  "(run the installer there, or allow MANARA Messenger in Windows Firewall).");
      break;
    case FirewallRuleMissing:
      lines << tr("Windows Firewall on this device has no MANARA rule: other devices may not reach you. Reinstall and keep "
                  "the firewall option ticked.");
      break;
    }
  }
  resultView->setPlainText(lines.join(QStringLiteral("\n\n")));
}

void lmcConnectionDialog::addAndSearch() {
  const QHostAddress peer(address());
  if(!isPrivateV4(peer)) {
    resultView->setPlainText(tr("This is not a local network address. Use an address like 192.168.x.x or 10.x.x.x."));
    return;
  }
  const QString path = DiscoveryRanges::userFilePath();
  QDir().mkpath(QFileInfo(path).absolutePath());
  if(!listedAlready(peer)) {
    QFile f(path);
    if(f.open(QIODevice::Append | QIODevice::Text))
      f.write((peer.toString() + QStringLiteral("\n")).toUtf8());
  }
  emit addressAdded(peer.toString());
  resultView->setPlainText(tr("Added. The program is now looking for the device at %1. It appears in the list within a "
                              "few seconds if it is running.").arg(peer.toString()));
}
