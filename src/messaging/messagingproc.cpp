// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include "core/lmccategories.h"
#include "core/stdlocation.h"
#include "messaging.h"
#include "core/linkinfo.h"
#include "core/crypto.h"
#include <QDataStream>
#include <QDateTime>
#include "message.h"
#include "network/network.h"
#include <QDir>

//	A broadcast is to be sent
void lmcMessaging::sendBroadcast(MessageType type, XmlMessage* pMessage) {
  prepareBroadcast(type, pMessage);
}

//	A message is to be sent
void lmcMessaging::sendMessage(MessageType type, QString* lpszUserId, XmlMessage* pMessage) {
  QString data = QString();
  XmlMessage message;

  switch(type) {
  case MT_Group:
    data = pMessage->data(XN_GROUP);
    updateUser(type, *lpszUserId, data);
    break;
  case MT_Status:
  case MT_UserName:
  case MT_Note:
  case MT_PublicMessage:
    for(int index = 0; index < userList.count(); index++)
      prepareMessage(type, msgId, false, &userList[index].id, pMessage);
    msgId++;
    break;
  case MT_GroupMessage:
    if(lpszUserId)
      prepareMessage(type, msgId, false, lpszUserId, pMessage);
    else {
      for(int index = 0; index < userList.count(); index++)
        prepareMessage(type, msgId, false, &userList[index].id, pMessage);
    }
    msgId++;
    break;
  case MT_Avatar:
    //	if user id is specified send to that user alone, else send to all
    if(lpszUserId) {
      prepareMessage(type, msgId, false, lpszUserId, pMessage);
    } else {
      message = pMessage->clone();
      emit messageReceived(MT_Avatar, &localUser->id, &message);
      for(int index = 0; index < userList.count(); index++) {
        message = pMessage->clone();
        prepareMessage(type, msgId, false, &userList[index].id, &message);
      }
    }
    msgId++;
    break;
  case MT_Version:
    sendWebMessage(type, pMessage);
    break;
  case MT_Relay: {
    User* peer = lpszUserId ? getUser(lpszUserId) : NULL;
    if(peer && (peer->caps & UC_Relay)) {
      prepareMessage(type, msgId, false, lpszUserId, pMessage);
      msgId++;
    }
    break;
  }
  case MT_Action: {
    //  Older peers do not know this message type: do not send it to them.
    User* peer = lpszUserId ? getUser(lpszUserId) : NULL;
    if(peer && (peer->caps & UC_Compact)) {
      prepareMessage(type, msgId, false, lpszUserId, pMessage);
      msgId++;
    }
    break;
  }
  default:
    prepareMessage(type, msgId, false, lpszUserId, pMessage);
    msgId++;
    break;
  }
}

void lmcMessaging::sendWebMessage(MessageType type, XmlMessage* pMessage) {
  Q_UNUSED(pMessage);

  QString szUrl;

  qCDebug(lmcMsg(), "Sending web message type %d", type);

  switch(type) {
  case MT_Version:
    // No update server for this product: nothing is sent.
    break;
  default:
    break;
  }
}

//	A broadcast has been received
void lmcMessaging::receiveBroadcast(DatagramHeader* pHeader, QString* lpszData) {
  MessageHeader* pMsgHeader = NULL;
  XmlMessage* pMessage = NULL;
  if(!Message::getHeader(lpszData, &pMsgHeader, &pMessage)) {
    qCWarning(lmcMsg(), "Broadcast header parse failed");
    return;
  }
  pMsgHeader->address = pHeader->address;
  processBroadcast(pMsgHeader, pMessage);
}

//	A message has been received
void lmcMessaging::receiveMessage(DatagramHeader* pHeader, QString* lpszData) {
  MessageHeader* pMsgHeader = NULL;
  XmlMessage* pMessage = NULL;
  if(!Message::getHeader(lpszData, &pMsgHeader, &pMessage)) {
    qCWarning(lmcMsg(), "Message header parse failed");
    return;
  }
  pMsgHeader->address = pHeader->address;
  processMessage(pMsgHeader, pMessage);
}

//	A web message has been received
void lmcMessaging::receiveWebMessage(QString* lpszData) {
  MessageHeader* pMsgHeader = NULL;
  XmlMessage* pMessage = NULL;
  if(!Message::getHeader(lpszData, &pMsgHeader, &pMessage)) {
    qCWarning(lmcMsg(), "Web message header parse failed");
    return;
  }

  processWebMessage(pMsgHeader, pMessage);
}

//	Handshake procedure has been completed
void lmcMessaging::newConnection(QString* lpszUserId, QString* lpszAddress) {
  qCInfo(lmcMsg(), "Connection completed with user %s at %s", qPrintable(*lpszUserId),
         qPrintable(*lpszAddress));
  sendUserData(MT_UserData, QO_Get, lpszUserId, lpszAddress);
}

void lmcMessaging::connectionLost(QString* lpszUserId) {
  qCInfo(lmcMsg(), "Connection to user %s lost", qPrintable(*lpszUserId));
  removeUser(*lpszUserId);
}

void lmcMessaging::sendUserData(MessageType type, QueryOp op, QString* lpszUserId, QString* lpszAddress) {
  qCInfo(lmcMsg(), "Sending local user details to user %s at %s", qPrintable(*lpszUserId),
         qPrintable(*lpszAddress));
  XmlMessage xmlMessage;
  xmlMessage.addData(XN_USERID, localUser->id);
  xmlMessage.addData(XN_NAME, localUser->name);
  xmlMessage.addData(XN_ADDRESS, localUser->address);
  xmlMessage.addData(XN_VERSION, localUser->version);
  xmlMessage.addData(XN_STATUS, localUser->status);
  xmlMessage.addData(XN_NOTE, localUser->note);
  xmlMessage.addData(XN_USERCAPS, QString::number(localUser->caps));
  xmlMessage.addData(XN_SUBNETS, pNetwork->knownSubnets());
  xmlMessage.addData(XN_NETTYPE, QString::number(LinkInfo::localNetType(localUser->address)));
  xmlMessage.addData(XN_QUERYOP, QueryOpNames[op]);
  QString szMessage = Message::addHeader(type, msgId, &localUser->id, lpszUserId, &xmlMessage);
  pNetwork->sendMessage(lpszUserId, lpszAddress, &szMessage);
}

void lmcMessaging::prepareBroadcast(MessageType type, XmlMessage* pMessage) {
  if(!isConnected()) {
    qCWarning(lmcMsg(), "Not connected. Broadcast not sent");
    return;
  }
  if(localUser->id.isEmpty()) {
    qCWarning(lmcMsg(), "Local user not initialized. Broadcast not sent");
    return;
  }

  qCDebug(lmcMsg(), "Sending broadcast type %d", type);
  XmlMessage message;
  if(pMessage)
    message = pMessage->clone();
  if(type == MT_Announce) {
    int tcpPort = pNetwork->tcpServerPort();
    if(tcpPort > 0)
      message.addData(XN_TCPPORT, QString::number(tcpPort));
  }
  QString szMessage = Message::addHeader(type, msgId, &localUser->id, NULL, &message);
  pNetwork->sendBroadcast(&szMessage);
  qCDebug(lmcMsg(), "Broadcast sending done");
}

//	This method converts a Message from ui layer to a Datagram that can be passed to network layer
void lmcMessaging::prepareMessage(MessageType type, qint64 msgId, bool retry, QString* lpszUserId, XmlMessage* pMessage) {
  if(!isConnected()) {
    qCWarning(lmcMsg(), "Not connected. Message not sent");
    return;
  }
  if(localUser->id.isEmpty()) {
    qCWarning(lmcMsg(), "Local user not initialized. Message not sent");
    return;
  }

  User* receiver = getUser(lpszUserId);

  switch(type) {
  case MT_Status:
    pMessage->addData(XN_STATUS, localUser->status);
    break;
  case MT_UserName:
    pMessage->addData(XN_NAME, localUser->name);
    break;
  case MT_Note:
    pMessage->addData(XN_NOTE, localUser->note);
    break;
  case MT_Ping:
    //	add message to pending list
    if(!retry)
      addPendingMsg(msgId, MT_Ping, lpszUserId, pMessage);
    break;
  case MT_Message:
    if(!receiver) {
      //	peer not visible right now: keep the message and deliver it when it reappears
      queueOffline(msgId, *lpszUserId, pMessage);
      break;
    }
    //	add message to pending list
    if(!retry)
      addPendingMsg(msgId, MT_Message, lpszUserId, pMessage);
    break;
  case MT_Relay:
    //	tracked like a message: a resend happens until the peer acknowledges
    if(!retry)
      addPendingMsg(msgId, MT_Relay, lpszUserId, pMessage);
    break;
  case MT_GroupMessage:
    break;
  case MT_PublicMessage:
    break;
  case MT_Broadcast:
    break;
  case MT_Acknowledge:
    break;
  case MT_Query:
    //	if its a 'get' query add message to pending list
    if(pMessage->data(XN_QUERYOP) == QueryOpNames[QO_Get] && !retry)
      addPendingMsg(msgId, MT_Query, lpszUserId, pMessage);
    else if(pMessage->data(XN_QUERYOP) == QueryOpNames[QO_Result])
      getUserInfo(pMessage);
    break;
  case MT_ChatState:
    break;
  case MT_File:
  case MT_Avatar:
    prepareFile(type, msgId, retry, lpszUserId, pMessage);
    break;
  case MT_Folder:
    prepareFolder(type, msgId, retry, lpszUserId, pMessage);
    break;
  default:
    break;
  }

  if(!receiver) {
    qCWarning(lmcMsg(), "Recipient %s not found. Message not sent", qPrintable(*lpszUserId));
    return;
  }

  qCDebug(lmcMsg(), "Sending message type %d to user %s at %s", type, qPrintable(receiver->id),
          qPrintable(receiver->address));
  QString szMessage = Message::addHeader(type, msgId, &localUser->id, lpszUserId, pMessage);
  pNetwork->sendMessage(&receiver->id, &receiver->address, &szMessage);
  qCDebug(lmcMsg(), "Message sending done");
}

//	This method converts a Datagram from network layer to a Message that can be passed to ui layer
void lmcMessaging::processBroadcast(MessageHeader* pHeader, XmlMessage* pMessage) {
  //	do not process broadcasts from local user unless loopback is specified in command line
  if(!loopback && pHeader->userId.compare(localUser->id) == 0)
    return;

  qCDebug(lmcMsg(), "Processing broadcast type %d from user %s", pHeader->type,
          qPrintable(pHeader->userId));

  switch(pHeader->type) {
  case MT_Announce:
    if(!getUser(&pHeader->userId)) {
      //	Old peers send no port (data() is null -> toInt() == 0) and we
      //	fall back to the local port, i.e. the previous behavior.
      int tcpPort = pMessage ? pMessage->data(XN_TCPPORT).toInt() : 0;
      pNetwork->addConnection(&pHeader->userId, &pHeader->address, tcpPort);
    }
    break;
  case MT_Depart:
    removeUser(pHeader->userId);
    break;
  default:
    break;
  }

  qCDebug(lmcMsg(), "Broadcast processing done");
}

void lmcMessaging::processMessage(MessageHeader* pHeader, XmlMessage* pMessage) {
  QString msgId;
  QString data = QString();
  XmlMessage reply;

  qCDebug(lmcMsg(), "Processing message type %d from user %s", pHeader->type,
          qPrintable(pHeader->userId));

  switch(pHeader->type) {
  case MT_UserData:
    if(pMessage->data(XN_QUERYOP) == QueryOpNames[QO_Get])
      sendUserData(pHeader->type, QO_Result, &pHeader->userId, &pHeader->address);
    if(!pMessage->data(XN_SUBNETS).isEmpty())
      pNetwork->learnSubnets(pMessage->data(XN_SUBNETS));
    //	add the user only after sending back user data, this way both parties will have added each other
    addUser(pMessage->data(XN_USERID), pMessage->data(XN_VERSION), pMessage->data(XN_ADDRESS),
            pMessage->data(XN_NAME), pMessage->data(XN_STATUS), QString(), pMessage->data(XN_NOTE),
            pMessage->data(XN_USERCAPS));
    {
      User* peer = getUser(&pHeader->userId);
      if(peer) {
        const int nt = LinkInfo::parseNetType(pMessage->data(XN_NETTYPE));
        const bool first = (peer->rttMs < 0);
        if(peer->netType != nt) {
          peer->netType = nt;
          emit peerLinkChanged(pHeader->userId);
        }
        if(first)
          sendMessage(MT_Ping, &pHeader->userId, NULL); // first quality sample right away
      }
    }
    break;
  case MT_Broadcast:
    emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    break;
  case MT_Status:
    data = pMessage->data(XN_STATUS);
    updateUser(pHeader->type, pHeader->userId, data);
    break;
  case MT_UserName:
    data = pMessage->data(XN_NAME);
    updateUser(pHeader->type, pHeader->userId, data);
    break;
  case MT_Note:
    data = pMessage->data(XN_NOTE);
    updateUser(pHeader->type, pHeader->userId, data);
    break;
  case MT_Message:
    //	add message to received message list
    if(addReceivedMsg(pHeader->id, pHeader->userId)) {
      emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    }
    //	send an acknowledgement
    msgId = QString::number(pHeader->id);
    reply.addData(XN_MESSAGEID, msgId);
    sendMessage(MT_Acknowledge, &pHeader->userId, &reply);
    break;
  case MT_Relay:
    processRelay(pHeader, pMessage);
    msgId = QString::number(pHeader->id);
    reply.addData(XN_MESSAGEID, msgId);
    sendMessage(MT_Acknowledge, &pHeader->userId, &reply);
    break;
  case MT_Action:
    //  Duplicates (resends) are dropped; every action is acknowledged like a message.
    if(addReceivedMsg(pHeader->id, pHeader->userId))
      emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    msgId = QString::number(pHeader->id);
    reply.addData(XN_MESSAGEID, msgId);
    sendMessage(MT_Acknowledge, &pHeader->userId, &reply);
    break;
  case MT_GroupMessage:
    emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    break;
  case MT_PublicMessage:
    emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    break;
  case MT_Ping:
    //	send an acknowledgement
    msgId = QString::number(pHeader->id);
    reply.addData(XN_MESSAGEID, msgId);
    sendMessage(MT_Acknowledge, &pHeader->userId, &reply);
    break;
  case MT_Query:
    //	send a reply cum acknowledgement if its a 'get' query
    if(pMessage->data(XN_QUERYOP) == QueryOpNames[QO_Get]) {
      msgId = QString::number(pHeader->id);
      reply.addData(XN_MESSAGEID, msgId);
      reply.addData(XN_QUERYOP, QueryOpNames[QO_Result]);
      sendMessage(pHeader->type, &pHeader->userId, &reply);
    } else if(pMessage->data(XN_QUERYOP) == QueryOpNames[QO_Result]) {
      msgId = pMessage->data(XN_MESSAGEID);
      removePendingMsg(msgId.toLongLong());
      //  Add the path to the user's avatar image stored locally
      data = "avt_" + pHeader->userId + ".png";
      data = QDir(StdLocation::cacheDir()).absoluteFilePath(data);
      pMessage->addData(XN_AVATAR, data);
      emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    }
    break;
  case MT_ChatState:
    emit messageReceived(pHeader->type, &pHeader->userId, pMessage);
    break;
  case MT_Acknowledge:
    //	remove message from pending list
    msgId = pMessage->data(XN_MESSAGEID);
    removePendingMsg(msgId.toLongLong());
    break;
  case MT_File:
  case MT_Avatar:
    processFile(pHeader, pMessage);
    break;
  case MT_Folder:
    processFolder(pHeader, pMessage);
    break;
  default:
    break;
  }

  qCDebug(lmcMsg(), "Message processing done");
}

void lmcMessaging::processWebMessage(MessageHeader* pHeader, XmlMessage* pMessage) {
  qCDebug(lmcMsg(), "Processing web message type %d", pHeader->type);

  switch(pHeader->type) {
  case MT_Version:
    emit messageReceived(pHeader->type, NULL, pMessage);
    break;
  case MT_WebFailed:
    emit messageReceived(pHeader->type, NULL, pMessage);
    break;
  default:
    break;
  }
}


//	"store": keep a sealed envelope for an offline peer (and forward it at once if that peer is visible).
//	"deliver": a relay hands us an envelope addressed to this device; open, verify, dedupe, show.
void lmcMessaging::processRelay(MessageHeader* pHeader, XmlMessage* pMessage) {
  const QString op = pMessage->data(XN_RELAYOP);
  const QString to = pMessage->data(XN_RELAYTO);
  const QByteArray blob = QByteArray::fromBase64(pMessage->data(XN_RELAYBLOB).toLatin1());
  if(blob.isEmpty() || blob.size() > RelayStore::kMaxBlob)
    return;

  if(op == QLatin1String("store")) {
    if(to == localUser->id || !getUser(&pHeader->userId))
      return;
    if(relayStore.add(to, blob, QDateTime::currentMSecsSinceEpoch()) && getUser(const_cast<QString*>(&to)))
      deliverRelay(to);
    return;
  }

  if(op == QLatin1String("deliver") && to == localUser->id && pNetwork && pNetwork->crypto()) {
    lmcCrypto* crypto = pNetwork->crypto();
    //	first peek at the sender id to find the key we trust for it: open once without trust to read it
    RelayInner probe;
    QString why;
    const QByteArray plain = crypto->openSealed(blob);
    if(plain.isEmpty())
      return;
    QDataStream peek(plain);
    peek.setVersion(QDataStream::Qt_6_0);
    QByteArray magic;
    QString from;
    peek >> magic >> from;
    if(peek.status() != QDataStream::Ok || magic != "R1")
      return;
    const QString trusted = crypto->trustedKeyHash(from);
    if(crypto->peerKeyChanged(from) ||
       !RelayEnvelope::open(*crypto, blob, localUser->id, QDateTime::currentMSecsSinceEpoch(), trusted, &probe, &why)) {
      qCWarning(lmcMsg(), "Relayed message rejected: %s", qPrintable(why));
      return;
    }
    if(!addReceivedMsg(probe.mid, probe.from))
      return; // already received directly or earlier
    XmlMessage inner(QString::fromUtf8(probe.payload));
    if(!probe.name.isEmpty())
      relayNames.insert(probe.from, probe.name);
    QString fromId = probe.from;
    qCInfo(lmcMsg(), "Message %lld from %s received through relay", probe.mid, qPrintable(fromId));
    emit messageReceived(MT_Message, &fromId, &inner);
  }
}
