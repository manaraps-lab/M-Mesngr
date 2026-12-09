// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include "chatwindow.h"
#include "gui/chat/chatactions.h"
#include <QFrame>
#include <QLabel>
#include <QPushButton>
#include <QHBoxLayout>
#include <QToolBar>
#include <QToolButton>
#include "core/mute.h"
#include <QImage>
#include <QStandardPaths>
#include <QMessageBox>
#include <QInputDialog>
#include <QPainter>
#include "gui/widgets/screenshot.h"
#include <QGuiApplication>
#include <QClipboard>
#include <QMenu>
#include <QAction>
#include <QFileDialog>
#include <QFontDialog>
#include <QColorDialog>
#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QTextCursor>
#include <QTextDocument>
#include <QKeyEvent>
#include <QCloseEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QDesktopServices>
#include <QTimer>
#include <QMimeData>
#include <QDir>
#include <QApplication>
#include <QPixmap>
#include <QIcon>
#include <QDateTime>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QHBoxLayout>
#include "core/shared.h"
#include "core/settings.h"
#include "core/stdlocation.h"
#include "core/uidefinitions.h"
#include "core/lmccategories.h"
#include "storage/historystore.h"
#include "messaging/xmlmessage.h"
#include "gui/chat/chatmessageview.h"
#include "gui/widgets/subcontrols.h"
#include "gui/chat/emojipicker.h"
#include "gui/chat/emojipickeraction.h"
#include "gui/chat/emojihighlighter.h"
#include "gui/chat/chathelper.h"
#include "gui/widgets/actionhelper.h"
#include "gui/widgets/infobar.h"
#include "gui/widgets/glyphbutton.h"
#include "core/lmcstrings.h"
#include <QMenu>
#include <QToolButton>
#include "core/soundplayer.h"

const qint64 pauseTime = 5000;

lmcChatWindow::lmcChatWindow(QWidget* parent, Qt::WindowFlags flags)
    : QWidget(parent, flags) {
  ui.setupUi(this);
  //	Destroy the window when it closes
  setAttribute(Qt::WA_DeleteOnClose, true);
  setAcceptDrops(true);

  pMessageLog = new ChatMessageView(ui.wgtLog);
  ui.logLayout->addWidget(pMessageLog);
  connect(pMessageLog, &ChatMessageView::messageSent, this, &lmcChatWindow::log_sendMessage);
  connect(pMessageLog, &ChatMessageView::replyRequested, this, &lmcChatWindow::onReplyRequested);
  connect(pMessageLog, &ChatMessageView::reactionRequested, this, &lmcChatWindow::onReactionRequested);
  connect(pMessageLog, &ChatMessageView::editRequested, this, &lmcChatWindow::onEditRequested);
  connect(pMessageLog, &ChatMessageView::deleteRequested, this, &lmcChatWindow::onDeleteRequested);
  connect(pMessageLog, &ChatMessageView::pinRequested, this, &lmcChatWindow::onPinRequested);
  connect(pMessageLog, &ChatMessageView::voteRequested, this, &lmcChatWindow::onVoteRequested);

  //  Pinned announcement above the log (hidden while nothing is pinned).
  pinBar = new QFrame(this);
  pinBar->setObjectName("pinnedBar");
  pinBar->setVisible(false);
  {
    QHBoxLayout* pinRow = new QHBoxLayout(pinBar);
    pinRow->setContentsMargins(10, 4, 6, 4);
    pinLabel = new QLabel(pinBar);
    pinLabel->setObjectName("pinnedLabel");
    pinLabel->setTextFormat(Qt::PlainText);
    QPushButton* unpin = new QPushButton(QStringLiteral("\u2715"), pinBar);
    unpin->setFlat(true);
    unpin->setFixedSize(26, 26);
    unpin->setAccessibleName(tr("Unpin"));
    pinRow->addWidget(pinLabel, 1);
    pinRow->addWidget(unpin);
    connect(unpin, &QPushButton::clicked, this, [this]() {
      if(!pinnedMid.isEmpty())
        sendAction(QStringLiteral("pin"), pinnedMid, QStringLiteral("0"));
    });
  }
  ui.logLayout->insertWidget(0, pinBar);

  //  Bar above the composer that shows "Replying to ..." / "Editing message" with a cancel button.
  modeBar = new QFrame(this);
  modeBar->setObjectName("composerModeBar");
  modeBar->setVisible(false);
  QHBoxLayout* modeRow = new QHBoxLayout(modeBar);
  modeRow->setContentsMargins(10, 4, 6, 4);
  modeLabel = new QLabel(modeBar);
  modeLabel->setObjectName("composerModeLabel");
  QPushButton* modeCancel = new QPushButton(QStringLiteral("\u2715"), modeBar);
  modeCancel->setFlat(true);
  modeCancel->setFixedSize(26, 26);
  modeCancel->setAccessibleName(tr("Cancel"));
  modeRow->addWidget(modeLabel, 1);
  modeRow->addWidget(modeCancel);
  connect(modeCancel, &QPushButton::clicked, this, &lmcChatWindow::clearComposerMode);
  ui.verticalLayout_3->insertWidget(1, modeBar);

  pMessageLog->installEventFilter(this);
  ui.txtMessage->installEventFilter(this);
  ui.txtMessage->viewport()->installEventFilter(this);
  ui.btnSend->installEventFilter(this);
  connect(ui.btnSend, &QAbstractButton::clicked, this, &lmcChatWindow::btnSend_clicked);
  infoFlag = IT_Ok;

  localId = QString();
  localName = QString();
  peerIds.clear();
  peerNames.clear();
  peerStatuses.clear();
  peerCaps.clear();
  threadId = QString();
  groupMode = false;
  loopbackMode = false;
  loopbackEchoId = QString();
  dataSaved = false;

  chatState = CS_Blank;
  keyStroke = 0;
}

lmcChatWindow::~lmcChatWindow(void) {
}

// Slim header: round avatar, name and note of the person you are talking to.
void lmcChatWindow::createHeader(User* pRemoteUser) {
  QVBoxLayout* box = qobject_cast<QVBoxLayout*>(layout());
  if(!box || !pRemoteUser)
    return;
  QWidget* bar = new QWidget(this);
  bar->setObjectName("chatHeader");
  QHBoxLayout* row = new QHBoxLayout(bar);
  row->setContentsMargins(12, 8, 12, 8);
  row->setSpacing(10);

  const int d = 36;
  const qreal dpr = devicePixelRatioF();
  QPixmap pm(QSize(d, d) * dpr);
  pm.setDevicePixelRatio(dpr);
  pm.fill(Qt::transparent);
  {
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addEllipse(QRectF(0, 0, d, d));
    p.setClipPath(clip);
    QPixmap src(pRemoteUser->avatarPath);
    if(!src.isNull()) {
      p.drawPixmap(QRect(0, 0, d, d), src);
    } else {
      p.fillRect(QRect(0, 0, d, d), QColor("#1E4FC2"));
      p.setPen(Qt::white);
      QFont f = font();
      f.setBold(true);
      f.setPixelSize(16);
      p.setFont(f);
      p.drawText(QRect(0, 0, d, d), Qt::AlignCenter, pRemoteUser->name.left(1).toUpper());
    }
  }
  QLabel* avatar = new QLabel(bar);
  avatar->setPixmap(pm);
  avatar->setFixedSize(d, d);

  QVBoxLayout* text = new QVBoxLayout();
  text->setSpacing(0);
  QLabel* name = new QLabel(pRemoteUser->name, bar);
  name->setObjectName("chatHeaderName");
  QLabel* note = new QLabel(bar);
  note->setObjectName("chatHeaderNote");
  headerNote = pRemoteUser->note.trimmed();
  headerStatus = note;
  refreshHeaderStatus(pRemoteUser->status);
  text->addWidget(name);
  text->addWidget(note);

  row->addWidget(avatar);
  row->addLayout(text, 1);
  {
    //  Trailing side: search in the conversation, share a file, colleague info.
    GlyphButton* search = new GlyphButton(GlyphButton::Search, bar);
    search->setToolTip(tr("Search in this conversation (opens the history)"));
    search->setAccessibleName(search->toolTip());
    connect(search, &QToolButton::clicked, this, &lmcChatWindow::btnHistory_clicked);
    GlyphButton* share = new GlyphButton(GlyphButton::Share, bar);
    share->setToolTip(tr("Share a file"));
    share->setAccessibleName(share->toolTip());
    share->setEnabled((pRemoteUser->caps & UC_File) == UC_File);
    connect(share, &QToolButton::clicked, this, &lmcChatWindow::btnFile_clicked);
    GlyphButton* info = new GlyphButton(GlyphButton::Info, bar);
    info->setToolTip(tr("Contact information"));
    info->setAccessibleName(info->toolTip());
    connect(info, &QToolButton::clicked, this, [this]() {
      QString id = peerId;
      XmlMessage msg;
      emit messageSent(MT_Query, &id, &msg);
    });
    row->addWidget(search);
    row->addWidget(share);
    row->addWidget(info);
  }
  QToolButton* closeBtn = new QToolButton(bar);
  closeBtn->setObjectName("chatCloseBtn");
  closeBtn->setText(QStringLiteral("\u2715"));
  closeBtn->setToolTip(tr("Close chat"));
  closeBtn->setCursor(Qt::PointingHandCursor);
  closeBtn->setAutoRaise(true);
  closeBtn->setVisible(false);
  connect(closeBtn, &QToolButton::clicked, this, [this]() { this->close(); });
  btnCloseChat = closeBtn;
  row->addWidget(closeBtn);
  box->insertWidget(0, bar);
}

void lmcChatWindow::refreshHeaderStatus(const QString& statusCode) {
  if(!headerStatus)
    return;
  const int idx = Helper::statusIndexFromCode(statusCode);
  QString line = idx >= 0 ? lmcStrings::statusDesc()[idx] : QString();
  if(!headerNote.isEmpty())
    line += (line.isEmpty() ? QString() : QStringLiteral(" \u00B7 ")) + headerNote;
  headerStatus->setText(line);
  headerStatus->setVisible(!line.isEmpty());
}

//  Composer: one rounded input bar. Attach, screenshot and emoji sit beside the field; the
//  less used tools (font, colour, folder, poll, save, transfers, history) live behind "more".
void lmcChatWindow::restyleComposer(void) {
  QToolBar* tb = ui.toolBar;
  QList<QAction*> rest = {pFontAction, pFontColorAction, pFolderAction, pPollAction, pSaveAction, pTransferAction, pHistoryAction};
  //  The old bar stays (hidden) so every action keeps its owner; shortcuts keep working because
  //  the chat window itself becomes an associated widget of each action.
  for(QAction* a : rest)
    if(a)
      addAction(a);
  GlyphButton* attach = new GlyphButton(GlyphButton::Attach, this);
  attach->setDefaultAction(pFileAction);
  attach->setToolTip(tr("Attach a file"));
  GlyphButton* shot = new GlyphButton(GlyphButton::Shot, this);
  if(pScreenAction)
    shot->setDefaultAction(pScreenAction);
  GlyphButton* emoji = new GlyphButton(GlyphButton::Emoji, this);
  emoji->setToolTip(tr("Insert Emoji"));
  emoji->setPopupMode(QToolButton::InstantPopup);
  emoji->setMenu(pEmojiMenu);
  GlyphButton* more = new GlyphButton(GlyphButton::More, this);
  more->setToolTip(tr("More tools"));
  more->setPopupMode(QToolButton::InstantPopup);
  QMenu* moreMenu = new QMenu(more);
  for(QAction* a : rest) {
    if(a)
      moreMenu->addAction(a);
  }
  more->setMenu(moreMenu);

  ui.verticalLayout_3->removeWidget(tb);
  tb->hide();
  ui.msgRowLayout->setSpacing(6);
  ui.msgRowLayout->setContentsMargins(10, 8, 10, 10);
  ui.msgRowLayout->insertWidget(0, more);
  ui.msgRowLayout->insertWidget(0, emoji);
  ui.msgRowLayout->insertWidget(0, shot);
  ui.msgRowLayout->insertWidget(0, attach);
  ui.btnSend->setObjectName("btnSend");
  ui.btnSend->setCursor(Qt::PointingHandCursor);
}

//  Ctrl+V with an image (or copied files) on the clipboard: offer to send it as a file.
bool lmcChatWindow::pasteIntoChat() {
  const QMimeData* md = QGuiApplication::clipboard()->mimeData();
  if(!md)
    return false;
  uint caps = peerCaps.value(peerId);
  if((caps & UC_File) != UC_File)
    return false;
  if(md->hasUrls() && !md->hasText()) {
    handleFileDrop(md);
    return true;
  }
  if(md->hasImage() && !md->hasText() && !md->hasHtml()) {
    QImage img = qvariant_cast<QImage>(md->imageData());
    if(img.isNull())
      return false;
    if(QMessageBox::question(this, windowTitle(), tr("Send the pasted image to %1?").arg(peerNames.value(peerId))) !=
       QMessageBox::Yes)
      return true;
    QDir dir(QStandardPaths::writableLocation(QStandardPaths::TempLocation));
    QString path = dir.filePath("MANARA-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss") + ".png");
    if(!img.save(path, "PNG"))
      return true;
    QMimeData tmp;
    tmp.setUrls(QList<QUrl>() << QUrl::fromLocalFile(path));
    handleFileDrop(&tmp);
    return true;
  }
  return false;
}

void lmcChatWindow::setEmbedded(bool embedded) {
  embeddedMode = embedded;
  if(btnCloseChat)
    btnCloseChat->setVisible(embedded);
}

void lmcChatWindow::focusInput() {
  ui.txtMessage->setFocus();
}

void lmcChatWindow::init(User* pLocalUser, User* pRemoteUser, bool connected) {
  localId = pLocalUser->id;
  localName = pLocalUser->name;

  peerId = pRemoteUser->id;
  peerIds.insert(peerId, pRemoteUser->id);
  peerNames.insert(peerId, pRemoteUser->name);
  peerStatuses.insert(peerId, pRemoteUser->status);
  peerCaps.insert(peerId, pRemoteUser->caps);

  this->pLocalUser = pLocalUser;

  pMessageLog->localId = localId;
  pMessageLog->peerId = peerId;
  pMessageLog->peerName = pRemoteUser->name;

  //	get the avatar image for the users
  pMessageLog->participantAvatars.insert(localId, pLocalUser->avatarPath);
  pMessageLog->participantAvatars.insert(peerId, pRemoteUser->avatarPath);

  createEmojiMenu();
  createToolBar();
  createHeader(pRemoteUser);
  restyleComposer();

  //	Log takes extra space, composer collapses to its minimum.
  ui.splitter->setStretchFactor(0, 1);
  ui.splitter->setStretchFactor(1, 0);
  QList<int> sizes;
  sizes.append(1);
  sizes.append(0);
  ui.splitter->setSizes(sizes);

  bConnected = connected;
  if(!bConnected)
    showStatus(IT_Disconnected, true);

  int index = Helper::statusIndexFromCode(pRemoteUser->status);
  if(index != -1) {
    setWindowIcon(QIcon(bubblePic[index]));
    if(statusType[index] == StatusTypeOffline)
      showStatus(IT_Offline, true);
    else if(statusType[index] == StatusTypeAway)
      showStatus(IT_Away, true);
    else if(statusType[index] == StatusTypeBusy)
      showStatus(IT_Busy, true);
  }

  pSoundPlayer = new lmcSoundPlayer();

  pSettings = new lmcSettings();
  pMessageLog->autoFile = pSettings->value(IDS_AUTOFILE, IDS_AUTOFILE_VAL).toBool();
  pMessageLog->fontSizeVal = pSettings->value(IDS_FONTSIZE, IDS_FONTSIZE_VAL).toInt();
  pMessageLog->allowLinks = pSettings->value(IDS_ALLOWLINKS, IDS_ALLOWLINKS_VAL).toBool();
  pMessageLog->pathToLink = pSettings->value(IDS_PATHTOLINK, IDS_PATHTOLINK_VAL).toBool();
  pMessageLog->trimMessage = pSettings->value(IDS_TRIMMESSAGE, IDS_TRIMMESSAGE_VAL).toBool();
  QFont font = QApplication::font();
  font.fromString(pSettings->value(IDS_FONT, IDS_FONT_VAL).toString());
  messageColor = QApplication::palette().text().color();
  messageColor.setNamedColor(pSettings->value(IDS_COLOR, IDS_COLOR_VAL).toString());
  sendKeyMod = pSettings->value(IDS_SENDKEYMOD, IDS_SENDKEYMOD_VAL).toBool();
  clearOnClose = pSettings->value(IDS_CLEARONCLOSE, IDS_CLEARONCLOSE_VAL).toBool();
  showSendButton = pSettings->value(IDS_SHOWSENDBUTTON, IDS_SHOWSENDBUTTON_VAL).toBool();
  ui.btnSend->setVisible(showSendButton);

  setUIText();

  //  Highlighter owns the emoji runs; the widget font stays base-only.
  emojiHighlighter = new EmojiHighlighter(ui.txtMessage->document());
  setMessageFont(font);
  ChatHelper::applyComposerColor(ui.txtMessage, messageColor);
  ui.txtMessage->setFocus();

  //  Theme by name (user dir wins over built-in qrc), mode is Appearance/Mode.
  pMessageLog->setThemeName(pSettings->value(IDS_THEME, IDS_THEME_VAL).toString());
  pMessageLog->setAppearanceMode(
    pSettings->value(IDS_APPEARANCE_MODE, IDS_APPEARANCE_MODE_VAL).toString());
  pMessageLog->initChat();
  if(!clearOnClose) {
    // restoreMessageLog() clears identity when the tmp file is missing/corrupt;
    // a fresh chat must restore it (shutdown loop reuses one view).
    if(!pMessageLog->restoreMessageLog(QDir(StdLocation::cacheDir()).absoluteFilePath("msg_" + peerId + ".tmp"))) {
      pMessageLog->peerId = peerId;
      pMessageLog->peerName = peerNames.value(peerId);
    }
  }
  refreshPinBar();
}

void lmcChatWindow::enableLoopbackEcho(void) {
  loopbackMode = true;
  loopbackEchoId = localId + QStringLiteral("/echo");
  peerNames.insert(loopbackEchoId, peerNames.value(peerId));
  pMessageLog->participantAvatars.insert(loopbackEchoId,
                                         pMessageLog->participantAvatars.value(peerId));
}

QString* lmcChatWindow::loopbackEchoSender(bool loopbackMode, QString* lpszUserId,
                                           const QString& localId, QString* pEchoId) {
  if(loopbackMode && lpszUserId && pEchoId && !pEchoId->isEmpty() &&
     lpszUserId->compare(localId) == 0)
    return pEchoId;
  return lpszUserId;
}

void lmcChatWindow::stop(void) {
  bool saveHistory = pSettings->value(IDS_HISTORY, IDS_HISTORY_VAL).toBool();
  if(pMessageLog->hasData && saveHistory && !dataSaved) {
    if(clearOnClose) {
      QString name =
        !groupMode ? peerNames.value(peerId) : tr("Group Conversation");
      if(HistoryStore::instance()->saveSession(name, QDateTime::currentDateTime(),
                                               pMessageLog->storedMessages()))
        dataSaved = true;
      else
        qCWarning(lmcUi, "ChatWindow: saveSession failed, history not saved");
    } else {
      pMessageLog->saveMessageLog(QDir(StdLocation::cacheDir()).absoluteFilePath("msg_" + peerId + ".tmp"));
    }
  }
}

void lmcChatWindow::receiveMessage(MessageType type, QString* lpszUserId, XmlMessage* pMessage) {
  QString title;
  int statusIndex;

  //	if lpszUserId is NULL, the message was sent locally
  QString senderId = lpszUserId ? *lpszUserId : localId;
  QString senderName = lpszUserId ? peerNames.value(senderId) : localName;
  QString data;
  //  Status/name/avatar updates below keep addressing the real self id.
  QString* pLogId =
    lmcChatWindow::loopbackEchoSender(loopbackMode, lpszUserId, localId, &loopbackEchoId);
  if(pLogId != lpszUserId)
    senderName = peerNames.value(*pLogId);

  switch(type) {
  case MT_Message:
    appendMessageLog(type, pLogId, &senderName, pMessage);
    if(isHidden() || !isActiveWindow()) {
      if(!Mute::isMuted(peerId))
        pSoundPlayer->play(SE_NewMessage);
      title = tr("%1 says...");
      setWindowTitle(title.arg(senderName));
    }
    break;
  case MT_Broadcast:
    appendMessageLog(type, pLogId, &senderName, pMessage);
    if(isHidden() || !isActiveWindow()) {
      pSoundPlayer->play(SE_NewMessage);
      title = tr("Broadcast from %1");
      setWindowTitle(title.arg(senderName));
    }
    break;
  case MT_ChatState:
    appendMessageLog(type, pLogId, &senderName, pMessage);
    break;
  case MT_Action:
    pMessageLog->applyAction(pMessage->data(XN_ACTION), pMessage->data(XN_TARGET), senderId,
                             pMessage->data(XN_VALUE));
    refreshPinBar();
    break;
  case MT_Status:
    data = pMessage->data(XN_STATUS);
    statusIndex = Helper::statusIndexFromCode(data);
    if(statusIndex != -1) {
      setWindowIcon(QIcon(bubblePic[statusIndex]));
      statusType[statusIndex] == StatusTypeOffline ? showStatus(IT_Offline, true) : showStatus(IT_Offline, false);
      statusType[statusIndex] == StatusTypeBusy ? showStatus(IT_Busy, true) : showStatus(IT_Busy, false);
      statusType[statusIndex] == StatusTypeAway ? showStatus(IT_Away, true) : showStatus(IT_Away, false);
      peerStatuses.insert(senderId, data);
      refreshHeaderStatus(data);
    }
    break;
  case MT_Avatar:
    data = pMessage->data(XN_FILEPATH);
    // this message may come with or without user id. NULL user id means avatar change
    // by local user, while non NULL user id means avatar change by a peer.
    pMessageLog->updateAvatar(&senderId, &data);
    if(loopbackMode && senderId.compare(localId) == 0)
      pMessageLog->updateAvatar(&loopbackEchoId, &data);
    break;
  case MT_UserName:
    data = pMessage->data(XN_NAME);
    if(peerNames.contains(senderId)) {
      peerNames.insert(senderId, data);
      pMessageLog->peerName = data;
    }
    if(loopbackMode && senderId.compare(localId) == 0 && peerNames.contains(loopbackEchoId))
      peerNames.insert(loopbackEchoId, data);
    pMessageLog->updateUserName(&senderId, &data);
    if(loopbackMode && senderId.compare(localId) == 0)
      pMessageLog->updateUserName(&loopbackEchoId, &data);
    break;
  case MT_Failed:
    appendMessageLog(type, pLogId, &senderName, pMessage);
    break;
  case MT_File:
  case MT_Folder:
    if(pMessage->data(XN_FILEOP) == FileOpNames[FO_Request]) {
      //	a file request has been received
      appendMessageLog(type, pLogId, &senderName, pMessage);
      if(pMessage->data(XN_MODE) == FileModeNames[FM_Receive] && (isHidden() || !isActiveWindow())) {
        if(!Mute::isMuted(peerId))
          pSoundPlayer->play(SE_NewFile);
        if(type == MT_File)
          title = tr("%1 sends a file...");
        else
          title = tr("%1 sends a folder...");
        setWindowTitle(title.arg(senderName));
      }
    } else {
      // a file message of op other than request has been received
      processFileOp(pMessage);
    }
    break;
  case MT_Depart:
    pMessageLog->abortPendingFileOperations();
    break;
  default:
    break;
  }
}

void lmcChatWindow::connectionStateChanged(bool connected) {
  bConnected = connected;
  bConnected ? showStatus(IT_Disconnected, false) : showStatus(IT_Disconnected, true);
}

void lmcChatWindow::settingsChanged(void) {
  pMessageLog->fontSizeVal = pSettings->value(IDS_FONTSIZE, IDS_FONTSIZE_VAL).toInt();
  pMessageLog->autoFile = pSettings->value(IDS_AUTOFILE, IDS_AUTOFILE_VAL).toBool();
  sendKeyMod = pSettings->value(IDS_SENDKEYMOD, IDS_SENDKEYMOD_VAL).toBool();
  clearOnClose = pSettings->value(IDS_CLEARONCLOSE, IDS_CLEARONCLOSE_VAL).toBool();
  showSendButton = pSettings->value(IDS_SHOWSENDBUTTON, IDS_SHOWSENDBUTTON_VAL).toBool();
  ui.btnSend->setVisible(showSendButton);
  pSoundPlayer->settingsChanged();
  if(localName.compare(pLocalUser->name) != 0) {
    localName = pLocalUser->name;
    pMessageLog->updateUserName(&localId, &localName);
    if(loopbackMode && !loopbackEchoId.isEmpty())
      pMessageLog->updateUserName(&loopbackEchoId, &localName);
  }

  bool allowLinks = pSettings->value(IDS_ALLOWLINKS, IDS_ALLOWLINKS_VAL).toBool();
  bool pathToLink = pSettings->value(IDS_PATHTOLINK, IDS_PATHTOLINK_VAL).toBool();
  bool trim = pSettings->value(IDS_TRIMMESSAGE, IDS_TRIMMESSAGE_VAL).toBool();
  QString themeName = pSettings->value(IDS_THEME, IDS_THEME_VAL).toString();
  bool lookChanged = false;
  if(themeName.compare(pMessageLog->themeNameString()) != 0) {
    //  Theme switch alone: setThemeName repaints with the new theme,
    //  the log stays (no reloadMessageLog needed).
    pMessageLog->setThemeName(themeName);
    lookChanged = true;
  }
  QString appearanceMode =
    pSettings->value(IDS_APPEARANCE_MODE, IDS_APPEARANCE_MODE_VAL).toString();
  if(appearanceMode.compare(pMessageLog->appearanceModeString()) != 0) {
    //  Mode switch alone: setAppearanceMode repaints with the new palette,
    //  the log stays (no reloadMessageLog needed).
    pMessageLog->setAppearanceMode(appearanceMode);
    lookChanged = true;
  }
  if(allowLinks != pMessageLog->allowLinks || pathToLink != pMessageLog->pathToLink ||
     trim != pMessageLog->trimMessage) {
    pMessageLog->allowLinks = allowLinks;
    pMessageLog->pathToLink = pathToLink;
    pMessageLog->trimMessage = trim;
    pMessageLog->reloadMessageLog();
    lookChanged = true;
  }
  //  The view repaints only its viewport: siblings (toolbar, input)
  //  need a window-wide update or keep transition artifacts.
  if(lookChanged)
    update();
}

bool lmcChatWindow::eventFilter(QObject* pObject, QEvent* pEvent) {
  if(pObject == ui.txtMessage || pObject == ui.txtMessage->viewport()) {
    QEvent::Type type = pEvent->type();
    if(type == QEvent::DragEnter || type == QEvent::DragMove || type == QEvent::Drop)
      return filterInputFileDrag(static_cast<QDropEvent*>(pEvent), type);
  }
  if(pEvent->type() == QEvent::KeyPress) {
    QKeyEvent* pKeyEvent = static_cast<QKeyEvent*>(pEvent);
    if(pObject == ui.txtMessage && pKeyEvent->matches(QKeySequence::Paste) && pasteImageAsFile())
      return true;
    if(pObject == ui.txtMessage) {
      if(pKeyEvent->key() == Qt::Key_Return || pKeyEvent->key() == Qt::Key_Enter) {
        bool keyMod = ((pKeyEvent->modifiers() & Qt::ControlModifier) == Qt::ControlModifier);
        if(keyMod == sendKeyMod) {
          sendMessage();
          setChatState(CS_Active);
          return true;
        }
        // The TextEdit widget does not insert new line when Ctrl+Enter is pressed
        // So we insert a new line manually
        if(keyMod)
          ui.txtMessage->insertPlainText("\n");
      } else if(pKeyEvent->key() == Qt::Key_Escape) {
        if(!embeddedMode) {
          close();
          return true;
        }
      } else if(pKeyEvent->matches(QKeySequence::Paste)) {
        if(pasteIntoChat())
          return true;
      }
      keyStroke++;
      setChatState(CS_Composing);
    } else {
      if(pKeyEvent->key() == Qt::Key_Escape && !embeddedMode) {
        close();
        return true;
      }
    }
  }

  return false;
}

void lmcChatWindow::changeEvent(QEvent* pEvent) {
  switch(pEvent->type()) {
  case QEvent::ActivationChange:
    if(isActiveWindow())
      setWindowTitle(getWindowTitle());
    break;
  case QEvent::LanguageChange:
    setUIText();
    break;
  case QEvent::StyleChange: {
    ChatHelper::applyCompactToolBarIcons(ui.toolBar);
    break;
  }
  default:
    break;
  }

  QWidget::changeEvent(pEvent);
}

void lmcChatWindow::closeEvent(QCloseEvent* pEvent) {
  setChatState(CS_Inactive);
  // Call stop() to save history
  stop();
  emit closed(&peerId);

  QWidget::closeEvent(pEvent);
}

void lmcChatWindow::dragEnterEvent(QDragEnterEvent* pEvent) {
  if(fileDropAccepted(pEvent->mimeData()))
    pEvent->acceptProposedAction();
}

void lmcChatWindow::dragMoveEvent(QDragMoveEvent* pEvent) {
  if(fileDropHint(pEvent->mimeData()))
    pEvent->acceptProposedAction();
}

void lmcChatWindow::dropEvent(QDropEvent* pEvent) {
  if(!fileDropAccepted(pEvent->mimeData()))
    return;
  handleFileDrop(pEvent->mimeData());
  pEvent->acceptProposedAction();
}

bool lmcChatWindow::fileDropAccepted(const QMimeData* pMime) const {
  if(!pMime || !pMime->hasUrls())
    return false;
  uint caps = peerCaps.value(peerId);
  for(const QUrl& url : pMime->urls()) {
    QString path = url.toLocalFile();
    if(path.isEmpty())
      continue;
    QFileInfo fileInfo(path);
    if(!fileInfo.exists())
      continue;
    if(fileInfo.isDir()) {
      if((caps & UC_Folder) == UC_Folder)
        return true;
    } else if(fileInfo.isFile()) {
      if((caps & UC_File) == UC_File)
        return true;
    }
  }
  return false;
}

bool lmcChatWindow::fileDropHint(const QMimeData* pMime) const {
  // Optimistic: type/exists unchecked, Enter/Drop revalidate.
  if(!hasLocalFile(pMime))
    return false;
  uint caps = peerCaps.value(peerId);
  return (caps & (UC_File | UC_Folder)) != 0;
}

bool lmcChatWindow::filterInputFileDrag(QDropEvent* pEvent, QEvent::Type type) {
  const QMimeData* pMime = pEvent->mimeData();
  if(type == QEvent::DragMove) {
    if(fileDropHint(pMime)) {
      pEvent->acceptProposedAction();
      return true;
    }
  } else if(fileDropAccepted(pMime)) {
    if(type == QEvent::Drop)
      handleFileDrop(pMime);
    pEvent->acceptProposedAction();
    return true;
  }
  if(hasLocalFile(pMime))
    return true;
  return false;
}

bool lmcChatWindow::hasLocalFile(const QMimeData* pMime) {
  if(!pMime || !pMime->hasUrls())
    return false;
  for(const QUrl& url : pMime->urls()) {
    if(!url.toLocalFile().isEmpty())
      return true;
  }
  return false;
}

void lmcChatWindow::handleFileDrop(const QMimeData* pMime) {
  if(!pMime)
    return;
  const auto urls = pMime->urls();
  if(urls.isEmpty())
    return;

  uint caps = peerCaps.value(peerId);
  for(const QUrl& url : urls) {
    QString path = url.toLocalFile();
    if(path.isEmpty())
      continue;

    QFileInfo fileInfo(path);
    if(!fileInfo.exists())
      continue;

    if(fileInfo.isFile()) {
      if((caps & UC_File) != UC_File)
        continue;
      sendFile(&path);
    } else if(fileInfo.isDir()) {
      if((caps & UC_Folder) != UC_Folder)
        continue;
      sendFolder(&path);
    }
  }
}

void lmcChatWindow::btnFont_clicked(void) {
  bool ok;
  QFont font = ui.txtMessage->font();
  font.setPointSize(ui.txtMessage->fontPointSize());
  QFont newFont = QFontDialog::getFont(&ok, font, this, tr("Select Font"));
  if(ok) {
    setMessageFont(newFont);
    messageFontSet = true;
  }
}

void lmcChatWindow::btnFontColor_clicked(void) {
  QColor color = QColorDialog::getColor(messageColor, this, tr("Select Color"));
  if(color.isValid()) {
    messageColor = color;
    messageColorSet = true;
    ChatHelper::applyComposerColor(ui.txtMessage, messageColor);
    QTextCharFormat format;
    format.setForeground(color);
    ChatHelper::mergeFormatOverDocument(ui.txtMessage, format);
  }
}

void lmcChatWindow::btnFile_clicked(void) {
  QString dir = pSettings->value(IDS_OPENPATH, IDS_OPENPATH_VAL).toString();
  // E2E (Robot through the in-process lmc-agent) cannot drive the
  // platform-native open panel (NSOpenPanel on macOS is outside the Qt
  // object tree): force the Qt dialog when the harness asks for it.
  // Unset => production behavior on every OS.
  QFileDialog::Options options;
  if(!qEnvironmentVariableIsEmpty("LMC_NON_NATIVE_DIALOGS"))
    options |= QFileDialog::DontUseNativeDialog;
  QString fileName = QFileDialog::getOpenFileName(this, QString(), dir, QString(), nullptr, options);
  if(!fileName.isEmpty()) {
    pSettings->setValue(IDS_OPENPATH, QFileInfo(fileName).dir().absolutePath());
    sendFile(&fileName);
  }
}

void lmcChatWindow::btnFolder_clicked(void) {
  QString dir = pSettings->value(IDS_OPENPATH, IDS_OPENPATH_VAL).toString();
  QString path = QFileDialog::getExistingDirectory(this, QString(), dir, QFileDialog::ShowDirsOnly);
  if(!path.isEmpty()) {
    pSettings->setValue(IDS_OPENPATH, QFileInfo(path).absolutePath());
    sendFolder(&path);
  }
}

//  Ctrl+V with a picture (and no text or files) on the clipboard sends the picture as a PNG file.
bool lmcChatWindow::pasteImageAsFile(void) {
  const QMimeData* mime = QGuiApplication::clipboard()->mimeData();
  if(!mime || !mime->hasImage() || mime->hasText() || mime->hasUrls())
    return false;
  if((peerCaps.value(peerId) & UC_File) != UC_File)
    return false;
  const QImage image = qvariant_cast<QImage>(mime->imageData());
  if(image.isNull())
    return false;
  const QString path = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
                         .filePath(QStringLiteral("MANARA-image-") +
                                   QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")) +
                                   QStringLiteral(".png"));
  if(!image.save(path, "PNG"))
    return false;
  QMimeData tmp;
  tmp.setUrls(QList<QUrl>() << QUrl::fromLocalFile(path));
  handleFileDrop(&tmp);
  return true;
}

void lmcChatWindow::btnScreenshot_clicked(void) {
  if((peerCaps.value(peerId) & UC_File) != UC_File)
    return;
  const QString path = ScreenShot::captureToTemp(this);
  if(path.isEmpty()) {
    QMessageBox::warning(this, windowTitle(), tr("Could not capture the screen."));
    return;
  }
  QMimeData tmp;
  tmp.setUrls(QList<QUrl>() << QUrl::fromLocalFile(path));
  handleFileDrop(&tmp);
}

void lmcChatWindow::btnSave_clicked(void) {
  QString dir = pSettings->value(IDS_SAVEPATH, IDS_SAVEPATH_VAL).toString();
  QString fileName = QFileDialog::getSaveFileName(this, tr("Save Conversation"), dir,
                                                  "HTML File (*.html);;Text File (*.txt)");
  if(!fileName.isEmpty()) {
    pSettings->setValue(IDS_SAVEPATH, QFileInfo(fileName).dir().absolutePath());
    QFile file(fileName);
    if(!file.open(QIODevice::WriteOnly | QIODevice::Text))
      return;
    QTextStream stream(&file);
    Helper::setUtf8Stream(stream);
    stream.setGenerateByteOrderMark(true);
    if(fileName.endsWith(".html", Qt::CaseInsensitive))
      stream << pMessageLog->prepareMessageLogForSave();
    else
      stream << pMessageLog->prepareMessageLogForSave(TextFormat);
    file.close();
  }
}

void lmcChatWindow::btnHistory_clicked(void) {
  emit showHistory();
}

void lmcChatWindow::btnTransfers_clicked(void) {
  emit showTransfers();
}

void lmcChatWindow::btnSend_clicked(void) {
  sendMessage();
  setChatState(CS_Active);
}

void lmcChatWindow::emojiAction_triggered(void) {
  if(nEmoji < 0)
    return;
  const QString emoji = EmojiPicker::emojiAt(nEmoji);
  nEmoji = -1;
  if(emoji.isEmpty())
    return;
  ui.txtMessage->insertPlainText(emoji);
}

void lmcChatWindow::log_sendMessage(MessageType type, QString* lpszUserId, XmlMessage* pMessage) {
  emit messageSent(type, lpszUserId, pMessage);
}

void lmcChatWindow::checkChatState(void) {
  if(keyStroke > snapKeyStroke) {
    snapKeyStroke = keyStroke;
    QTimer::singleShot(pauseTime, this, &lmcChatWindow::checkChatState);
    return;
  }

  if(ui.txtMessage->document()->isEmpty())
    setChatState(CS_Active);
  else
    setChatState(CS_Paused);
}

void lmcChatWindow::createEmojiMenu(void) {
  pEmojiAction = new EmojiPickerAction(this, &nEmoji);
  connect(pEmojiAction, &QAction::triggered, this, &lmcChatWindow::emojiAction_triggered);

  pEmojiMenu = new QMenu(this);
  pEmojiMenu->addAction(pEmojiAction);
}

void lmcChatWindow::createToolBar(void) {
  QToolBar* pToolBar = ui.toolBar;
  pToolBar->setMovable(false);
  pToolBar->setFloatable(false);
  pToolBar->setContextMenuPolicy(Qt::PreventContextMenu);
  ChatHelper::applyCompactToolBarIcons(pToolBar);

  pFontAction = ActionHelper::createAction(pToolBar, "Change Font...", this, &lmcChatWindow::btnFont_clicked,
                                           QIcon(QPixmap(IDR_FONT, "PNG")));
  pFontColorAction = ActionHelper::createAction(pToolBar, "Change Color...", this,
                                                &lmcChatWindow::btnFontColor_clicked,
                                                QIcon(QPixmap(IDR_FONTCOLOR, "PNG")));

  pToolBar->addSeparator();

  pbtnEmoji = new lmcToolButton(pToolBar);
  pbtnEmoji->setObjectName(QStringLiteral("btnEmoji"));
  pbtnEmoji->setIcon(QIcon(QPixmap(IDR_SMILEY, "PNG")));
  pbtnEmoji->setPopupMode(QToolButton::InstantPopup);
  pbtnEmoji->setMenu(pEmojiMenu);
  pToolBar->addWidget(pbtnEmoji);

  pToolBar->addSeparator();

  pFileAction = ActionHelper::createAction(pToolBar, "Send A &File...", this, &lmcChatWindow::btnFile_clicked,
                                           QIcon(QPixmap(IDR_FILE, "PNG")), QKeySequence::Open);
  bool fileCap = ((peerCaps.value(peerId) & UC_File) == UC_File);
  pFileAction->setEnabled(fileCap);
  pFolderAction = ActionHelper::createAction(pToolBar, "Send A Fol&der...", this, &lmcChatWindow::btnFolder_clicked,
                                             QIcon(QPixmap(IDR_SENDFOLDER, "PNG")));
  bool folderCap = ((peerCaps.value(peerId) & UC_Folder) == UC_Folder);
  pFolderAction->setEnabled(folderCap);

  {
    //  Painted bar-chart icon in the toolbar's own text colour (no image asset needed).
    QIcon pollIcon;
    for(int px : {16, 24, 32, 48}) {
      QPixmap pm(px, px);
      pm.fill(Qt::transparent);
      QPainter p(&pm);
      p.setRenderHint(QPainter::Antialiasing, true);
      p.setPen(Qt::NoPen);
      p.setBrush(pToolBar->palette().color(QPalette::ButtonText));
      const qreal w = px / 6.0;
      p.drawRoundedRect(QRectF(px * 0.14, px * 0.50, w, px * 0.36), 1, 1);
      p.drawRoundedRect(QRectF(px * 0.42, px * 0.22, w, px * 0.64), 1, 1);
      p.drawRoundedRect(QRectF(px * 0.70, px * 0.38, w, px * 0.48), 1, 1);
      pollIcon.addPixmap(pm);
    }
    pPollAction = ActionHelper::createAction(pToolBar, tr("New &Poll..."), this, &lmcChatWindow::btnPoll_clicked,
                                             pollIcon);
    pPollAction->setToolTip(tr("Create a quick poll"));

    QIcon shotIcon;
    for(int px : {16, 24, 32, 48}) {
      QPixmap pm(px, px);
      pm.fill(Qt::transparent);
      QPainter p(&pm);
      p.setRenderHint(QPainter::Antialiasing, true);
      const QColor ink = pToolBar->palette().color(QPalette::ButtonText);
      p.setPen(QPen(ink, qMax(1.0, px / 14.0)));
      p.setBrush(Qt::NoBrush);
      p.drawRoundedRect(QRectF(px * 0.12, px * 0.2, px * 0.76, px * 0.56), 2, 2);
      p.drawLine(QPointF(px * 0.35, px * 0.86), QPointF(px * 0.65, px * 0.86));
      p.drawLine(QPointF(px * 0.5, px * 0.76), QPointF(px * 0.5, px * 0.86));
      shotIcon.addPixmap(pm);
    }
    pScreenAction = ActionHelper::createAction(pToolBar, tr("Send &Screenshot"), this,
                                               &lmcChatWindow::btnScreenshot_clicked, shotIcon,
                                               QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
    pScreenAction->setToolTip(tr("Send a screenshot (Ctrl+Shift+S)"));
    pScreenAction->setEnabled((peerCaps.value(peerId) & UC_File) == UC_File);
  }
  pToolBar->addSeparator();

  pSaveAction = ActionHelper::createAction(pToolBar, "&Save As...", this, &lmcChatWindow::btnSave_clicked,
                                           QIcon(QPixmap(IDR_SAVE, "PNG")), QKeySequence::Save);
  pSaveAction->setEnabled(false);

  QWidget* pSpacer = new QWidget(pToolBar);
  pSpacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
  pToolBar->addWidget(pSpacer);

  pTransferAction = ActionHelper::createAction(pToolBar, "File &Transfers", this,
                                               &lmcChatWindow::btnTransfers_clicked,
                                               QIcon(QPixmap(IDR_TRANSFER, "PNG")),
                                               QKeySequence(Qt::CTRL | Qt::Key_J));
  pHistoryAction = ActionHelper::createAction(pToolBar, "&History", this, &lmcChatWindow::btnHistory_clicked,
                                              QIcon(QPixmap(IDR_HISTORY, "PNG")),
                                              QKeySequence(Qt::CTRL | Qt::Key_H));
}

void lmcChatWindow::setUIText(void) {
  ui.retranslateUi(this);

  setWindowTitle(getWindowTitle());

  pFileAction->setText(tr("Send A &File..."));
  pFolderAction->setText(tr("Send A Fol&der..."));
  pSaveAction->setText(tr("&Save As..."));
  if(pPollAction) {
    pPollAction->setText(tr("New &Poll..."));
    pPollAction->setToolTip(tr("Create a quick poll"));
  }
  if(pScreenAction) {
    pScreenAction->setText(tr("Send &Screenshot"));
    pScreenAction->setToolTip(tr("Send a screenshot (Ctrl+Shift+S)"));
  }
  pHistoryAction->setText(tr("&History"));
  pTransferAction->setText(tr("File &Transfers"));
  if(!groupMode) {
    QString toolTip = tr("Send a file to %1");
    pFileAction->setToolTip(toolTip.arg(peerNames.value(peerId)));
    toolTip = tr("Send a folder to %1");
    pFolderAction->setToolTip(toolTip.arg(peerNames.value(peerId)));
  }
  pSaveAction->setToolTip(tr("Save this conversation"));
  pHistoryAction->setToolTip(tr("View History"));
  pTransferAction->setToolTip(tr("View File Transfers"));
  ui.btnSend->setText(tr("Send"));
  ui.btnSend->setToolTip(tr("Send message"));
  pFontAction->setText(tr("Change Font..."));
  pFontAction->setToolTip(tr("Change message font"));
  pFontColorAction->setText(tr("Change Color..."));
  pFontColorAction->setToolTip(tr("Change message text color"));
  pbtnEmoji->setToolTip(tr("Insert Emoji"));

  showStatus(IT_Ok, true); //	this will force the info label to retranslate
}

void lmcChatWindow::setComposerMode(const QString& label) {
  modeLabel->setText(label);
  modeBar->setVisible(true);
  ui.txtMessage->setFocus();
}

void lmcChatWindow::clearComposerMode() {
  replyMid.clear();
  replyName.clear();
  replyText.clear();
  if(!editMid.isEmpty())
    ui.txtMessage->clear();
  editMid.clear();
  modeBar->setVisible(false);
}

void lmcChatWindow::onReplyRequested(const QString& mid) {
  QString text, name;
  if(!pMessageLog->messageInfo(mid, &text, &name))
    return;
  clearComposerMode();
  replyMid = mid;
  replyName = name;
  replyText = ChatActions::snippet(text);
  setComposerMode(tr("Replying to %1: %2").arg(name, replyText));
}

void lmcChatWindow::onEditRequested(const QString& mid) {
  QString text, name;
  if(!pMessageLog->messageInfo(mid, &text, &name))
    return;
  clearComposerMode();
  editMid = mid;
  ui.txtMessage->setPlainText(text);
  setComposerMode(tr("Editing message"));
}

void lmcChatWindow::refreshPinBar() {
  QString mid, text, name;
  if(pMessageLog->lastPinned(&mid, &text, &name)) {
    pinnedMid = mid;
    pinLabel->setText(tr("Pinned - %1: %2").arg(name, ChatActions::snippet(text, 160)));
    pinBar->setVisible(true);
  } else {
    pinnedMid.clear();
    pinBar->setVisible(false);
  }
}

void lmcChatWindow::onPinRequested(const QString& mid, bool pin) {
  sendAction(QStringLiteral("pin"), mid, pin ? QStringLiteral("1") : QStringLiteral("0"));
}

void lmcChatWindow::onVoteRequested(const QString& mid, const QString& key) {
  sendAction(QStringLiteral("vote"), mid, key);
}

//  Quick poll: first line is the question, the next 2-4 lines are the options.
void lmcChatWindow::btnPoll_clicked(void) {
  if(!bConnected)
    return;
  bool ok = false;
  const QString input = QInputDialog::getMultiLineText(
      this, tr("New poll"), tr("First line: the question. Next 2 to 4 lines: the options."), QString(), &ok);
  if(!ok)
    return;
  QString question;
  QStringList options;
  if(!ChatActions::parsePoll(input, &question, &options)) {
    QMessageBox::information(this, tr("New poll"), tr("A poll needs a question and 2 to 4 options, one per line."));
    return;
  }
  MessageType type = groupMode ? MT_GroupMessage : MT_Message;
  XmlMessage xmlMessage;
  xmlMessage.addHeader(XN_TIME, QString::number(QDateTime::currentDateTime().toMSecsSinceEpoch()));
  xmlMessage.addData(XN_MID, ChatActions::newMid());
  xmlMessage.addData(XN_POLL, QString::number(options.size()));
  const QString body = ChatActions::pollBody(question, options);
  if(groupMode) {
    xmlMessage.addData(XN_THREAD, threadId);
    xmlMessage.addData(XN_GROUPMESSAGE, body);
  } else
    xmlMessage.addData(XN_MESSAGE, body);
  appendMessageLog(MT_Message, &localId, &localName, &xmlMessage);
  QHash<QString, QString>::const_iterator index = peerIds.constBegin();
  while(index != peerIds.constEnd()) {
    QString userId = index.value();
    emit messageSent(type, &userId, &xmlMessage);
    ++index;
  }
}

void lmcChatWindow::onReactionRequested(const QString& mid, const QString& key) {
  sendAction(QStringLiteral("react"), mid, key);
}

void lmcChatWindow::onDeleteRequested(const QString& mid) {
  if(QMessageBox::question(this, tr("Delete message"), tr("Delete this message for everyone in the chat?")) !=
     QMessageBox::Yes)
    return;
  sendAction(QStringLiteral("delete"), mid, QString());
}

//  Applies the action to the local log first (the author check and the toggle are the same code
//  the peers run), then tells every peer of this conversation.
void lmcChatWindow::sendAction(const QString& action, const QString& mid, const QString& value) {
  if(!pMessageLog->applyAction(action, mid, localId, value))
    return;
  refreshPinBar();
  if(!bConnected)
    return;
  QHash<QString, QString>::const_iterator index = peerIds.constBegin();
  while(index != peerIds.constEnd()) {
    XmlMessage xml;
    xml.addHeader(XN_TIME, QString::number(QDateTime::currentDateTime().toMSecsSinceEpoch()));
    xml.addData(XN_ACTION, action);
    xml.addData(XN_TARGET, mid);
    xml.addData(XN_VALUE, value);
    if(groupMode)
      xml.addData(XN_THREAD, threadId);
    QString userId = index.value();
    emit messageSent(MT_Action, &userId, &xml);
    ++index;
  }
}

void lmcChatWindow::sendMessage(void) {
  if(ui.txtMessage->document()->isEmpty())
    return;

  if(bConnected) {
    QString szMessage(ui.txtMessage->toPlainText());

    QFont font = ui.txtMessage->font();
    font.setPointSize(ui.txtMessage->fontPointSize());

    //  Editing an earlier message sends an edit action instead of a new message.
    if(!editMid.isEmpty()) {
      const QString mid = editMid;
      clearComposerMode();
      if(!szMessage.trimmed().isEmpty())
        sendAction(QStringLiteral("edit"), mid, szMessage);
      ui.txtMessage->clear();
      ui.txtMessage->setFocus();
      return;
    }

    MessageType type = groupMode ? MT_GroupMessage : MT_Message;
    XmlMessage xmlMessage;
    xmlMessage.addHeader(XN_TIME, QString::number(QDateTime::currentDateTime().toMSecsSinceEpoch()));
    xmlMessage.addData(XN_MID, ChatActions::newMid());
    if(!replyMid.isEmpty()) {
      xmlMessage.addData(XN_REPLYTO, replyMid);
      xmlMessage.addData(XN_REPLYNAME, replyName);
      xmlMessage.addData(XN_REPLYTEXT, replyText);
      clearComposerMode();
    }
    if(messageFontSet)
      xmlMessage.addData(XN_FONT, font.toString());
    if(messageColorSet)
      xmlMessage.addData(XN_COLOR, messageColor.name());
    if(groupMode) {
      xmlMessage.addData(XN_THREAD, threadId);
      xmlMessage.addData(XN_GROUPMESSAGE, szMessage);
    } else
      xmlMessage.addData(XN_MESSAGE, szMessage);

    appendMessageLog(MT_Message, &localId, &localName, &xmlMessage);

    QHash<QString, QString>::const_iterator index = peerIds.constBegin();
    while(index != peerIds.constEnd()) {
      QString userId = index.value();
      emit messageSent(type, &userId, &xmlMessage);
      index++;
    }

    //  One-shot override: an explicitly chosen font/color applies to this
    //  message only, then the composer falls back to the settings defaults.
    if(messageFontSet || messageColorSet) {
      QFont defaultFont = QApplication::font();
      defaultFont.fromString(pSettings->value(IDS_FONT, IDS_FONT_VAL).toString());
      setMessageFont(defaultFont);
      messageFontSet = false;
      messageColor = QApplication::palette().text().color();
      messageColor.setNamedColor(pSettings->value(IDS_COLOR, IDS_COLOR_VAL).toString());
      messageColorSet = false;
      ChatHelper::applyComposerColor(ui.txtMessage, messageColor);
    }
  } else
    appendMessageLog(MT_Error, NULL, NULL, NULL);

  ui.txtMessage->clear();
  ui.txtMessage->setFocus();
}

void lmcChatWindow::sendFile(QString* lpszFilePath) {
  sendObject(MT_File, lpszFilePath);
}

void lmcChatWindow::sendFolder(QString* lpszFolderPath) {
  sendObject(MT_Folder, lpszFolderPath);
}

void lmcChatWindow::sendObject(MessageType type, QString* lpszPath) {
  if(bConnected) {
    XmlMessage xmlMessage;
    xmlMessage.addData(XN_FILETYPE, FileTypeNames[FT_Normal]);
    xmlMessage.addData(XN_FILEOP, FileOpNames[FO_Request]);
    xmlMessage.addData(XN_FILEPATH, *lpszPath);

    QString userId = peerIds.value(peerId);
    emit messageSent(type, &userId, &xmlMessage);
  } else
    appendMessageLog(MT_Error, NULL, NULL, NULL);
}

void lmcChatWindow::processFileOp(XmlMessage* pMessage) {
  int fileOp = Helper::indexOf(FileOpNames, FO_Max, pMessage->data(XN_FILEOP));
  int fileMode = Helper::indexOf(FileModeNames, FM_Max, pMessage->data(XN_MODE));
  QString fileId = pMessage->data(XN_FILEID);

  //  Local path (image preview) and live progress for the file card.
  {
    const QString path = QDir::fromNativeSeparators(pMessage->data(XN_FILEPATH));
    const qint64 pos = (fileOp == FO_Progress) ? pMessage->data(XN_FILESIZE).toLongLong() : -1;
    if(!path.isEmpty() || pos >= 0)
      pMessageLog->updateFileDetails((FileMode)fileMode, fileId, pos, path);
  }
  switch(fileOp) {
  case FO_Cancel:
  case FO_Accept:
  case FO_Decline:
  case FO_Error:
  case FO_Abort:
  case FO_Complete:
    updateFileMessage((FileMode)fileMode, (FileOp)fileOp, fileId);
    break;
  default:
    break;
  }
}

void lmcChatWindow::appendMessageLog(MessageType type, QString* lpszUserId, QString* lpszUserName, XmlMessage* pMessage) {
  pMessageLog->appendMessageLog(type, lpszUserId, lpszUserName, pMessage);
  if(!pSaveAction->isEnabled())
    pSaveAction->setEnabled(pMessageLog->hasData);
}

void lmcChatWindow::updateFileMessage(FileMode mode, FileOp op, QString fileId) {
  pMessageLog->updateFileMessage(mode, op, fileId);
}

void lmcChatWindow::showStatus(int flag, bool add) {
  infoFlag = add ? infoFlag | flag : infoFlag & ~flag;

  // TODO
  //	int relScrollPos = pMessageLog->page()->mainFrame()->scrollBarMaximum(Qt::Vertical) -
  //			pMessageLog->page()->mainFrame()->scrollBarValue(Qt::Vertical);

  if(infoFlag & IT_Disconnected) {
    ui.lblInfo->showMessage(lmcInfoBar::Info, tr("You are no longer connected."));
  } else if(!groupMode && (infoFlag & IT_Offline)) {
    QString msg = tr("%1 is offline.");
    ui.lblInfo->showMessage(lmcInfoBar::Info, msg.arg(peerNames.value(peerId)));
  } else if(!groupMode && (infoFlag & IT_Away)) {
    QString msg = tr("%1 is away.");
    ui.lblInfo->showMessage(lmcInfoBar::Warning, msg.arg(peerNames.value(peerId)));
  } else if(!groupMode && (infoFlag & IT_Busy)) {
    QString msg = tr("%1 is busy. You may be interrupting.");
    ui.lblInfo->showMessage(lmcInfoBar::Error, msg.arg(peerNames.value(peerId)));
  } else {
    ui.lblInfo->clear();
  }

  // TODO
  //	int scrollPos = pMessageLog->page()->mainFrame()->scrollBarMaximum(Qt::Vertical) - relScrollPos;
  //	pMessageLog->page()->mainFrame()->setScrollBarValue(Qt::Vertical, scrollPos);
}

QString lmcChatWindow::getWindowTitle(void) {
  QString title = QString();

  QHash<QString, QString>::const_iterator index = peerNames.constBegin();
  while(index != peerNames.constEnd()) {
    title.append(index.value() + ", ");
    index++;
  }

  //	remove the final comma and space
  title.remove(title.length() - 2, 2);
  title.append(" - ");
  title.append(tr("Conversation"));
  return title;
}

void lmcChatWindow::setMessageFont(QFont& font) {
  QStringList baseFamilies;
  if(!font.family().isEmpty())
    baseFamilies.append(font.family());
  QFont baseFont = font;
  if(!baseFamilies.isEmpty())
    baseFont.setFamilies(baseFamilies);
  ui.txtMessage->setFont(baseFont);
  if(baseFamilies.isEmpty())
    ChatHelper::clearFamiliesOverDocument(ui.txtMessage);
  QTextCharFormat format;
  if(!baseFamilies.isEmpty())
    format.setFontFamilies(baseFamilies);
  if(baseFont.pointSize() > 0)
    format.setFontPointSize(baseFont.pointSize());
  ChatHelper::mergeFormatOverDocument(ui.txtMessage, format);
  if(emojiHighlighter)
    emojiHighlighter->setBaseFamily(baseFamilies.value(0));
}

void lmcChatWindow::setChatState(ChatState newChatState) {
  if(chatState == newChatState)
    return;

  bool bNotify = false;

  switch(newChatState) {
  case CS_Active:
  case CS_Inactive:
    chatState = newChatState;
    bNotify = true;
    break;
  case CS_Composing:
    chatState = newChatState;
    bNotify = true;
    snapKeyStroke = keyStroke;
    QTimer::singleShot(pauseTime, this, &lmcChatWindow::checkChatState);
    break;
  case CS_Paused:
    if(chatState != CS_Inactive) {
      chatState = newChatState;
      bNotify = true;
    }
    break;
  default:
    break;
  }

  // send a chat state message
  if(bNotify && bConnected) {
    XmlMessage xmlMessage;
    if(groupMode)
      xmlMessage.addData(XN_THREAD, threadId);
    xmlMessage.addData(XN_CHATSTATE, ChatStateNames[chatState]);

    QHash<QString, QString>::const_iterator index = peerIds.constBegin();
    while(index != peerIds.constEnd()) {
      QString userId = index.value();
      emit messageSent(MT_ChatState, &userId, &xmlMessage);
      index++;
    }
  }
}
