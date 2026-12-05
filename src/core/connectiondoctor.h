// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
//  "Why can't I see this device?": turns a few measured facts into plain findings. No I/O here, so the
//  rules are unit-tested; the dialog gathers the facts (interfaces, one TCP try, firewall rule lookup).
#ifndef CONNECTIONDOCTOR_H
#define CONNECTIONDOCTOR_H

#include <QHostAddress>
#include <QList>
#include <QPair>
#include <QString>

namespace ConnectionDoctor {

enum Finding {
  BadAddress,         // the text is not a private IPv4 address
  SameAddress,        // that is this very device
  NoNetwork,          // this device has no usable IPv4 network
  SameSubnet,         // informational: both on one subnet
  OtherSubnet,        // the device is on another subnet: needs a direct discovery target
  Reachable,          // TCP connection worked
  Refused,            // the device answered "closed": reachable, but the program is not listening / not running
  TimedOut,           // no answer: firewall on the other device, wrong address, or no route
  FirewallRuleMissing,// Windows firewall on THIS device has no MANARA rule
  AlreadyListed       // already in the discovery targets
};

struct Facts {
  QHostAddress peer;
  QList<QPair<QHostAddress, int>> localNets;  // (address, prefix length) of each usable local IPv4 interface
  bool tcpTried = false;
  bool tcpConnected = false;
  bool tcpRefused = false;
  bool firewallChecked = false;   // Windows only
  bool firewallRulePresent = true;
  bool alreadyListed = false;
};

inline bool isPrivateV4(const QHostAddress& a) {
  if(a.protocol() != QAbstractSocket::IPv4Protocol)
    return false;
  const quint32 v = a.toIPv4Address();
  return (v >> 24) == 10 || (v >> 20) == 0xAC1 || (v >> 16) == 0xC0A8 || (v >> 16) == 0xA9FE;
}

inline bool sameSubnet(const QHostAddress& a, const QHostAddress& b, int prefix) {
  if(prefix < 1 || prefix > 32)
    return false;
  const quint32 mask = prefix == 32 ? ~quint32(0) : (~quint32(0) << (32 - prefix));
  return (a.toIPv4Address() & mask) == (b.toIPv4Address() & mask);
}

inline QList<Finding> analyze(const Facts& f) {
  QList<Finding> out;
  if(!isPrivateV4(f.peer)) {
    out << BadAddress;
    return out;
  }
  if(f.localNets.isEmpty()) {
    out << NoNetwork;
    return out;
  }
  for(const auto& n : f.localNets)
    if(n.first == f.peer) {
      out << SameAddress;
      return out;
    }
  bool same = false;
  for(const auto& n : f.localNets)
    if(sameSubnet(n.first, f.peer, n.second))
      same = true;
  out << (same ? SameSubnet : OtherSubnet);
  if(f.alreadyListed)
    out << AlreadyListed;
  if(f.tcpTried) {
    if(f.tcpConnected)
      out << Reachable;
    else if(f.tcpRefused)
      out << Refused;
    else
      out << TimedOut;
  }
  if(f.firewallChecked && !f.firewallRulePresent)
    out << FirewallRuleMissing;
  return out;
}

}  // namespace ConnectionDoctor

#endif
