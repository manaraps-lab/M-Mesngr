// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include "core/arabictext.h"
#include "mainwindow.h"
#include "connectiondialog.h"
#include "core/applock.h"
#include <QInputDialog>
#include "core/mute.h"
#include "core/diagnostics.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QStackedWidget>
#include <QSplitter>
#include <QDesktopServices>
#include <QLabel>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QPixmap>
#include <QTimer>
#include <QRandomGenerator>
#include <QUrl>
#include <QMenuBar>
#include <QMenu>
#include <QToolBar>
#include <QToolButton>
#include <QAction>
#include <QActionGroup>
#include <QIcon>
#include <QPixmap>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QInputDialog>
#include <QMessageBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QKeyEvent>
#include <QCloseEvent>
#include <QtGlobal>
#include "core/lmccategories.h"
#include "core/shared.h"
#include "app/application.h"
#include "core/settings.h"
#include "core/stdlocation.h"
#include "core/soundplayer.h"
#include "messaging/xmlmessage.h"
#include "gui/widgets/actionhelper.h"
#include "gui/widgets/imagepickeraction.h"
#include "gui/chat/chatmessageview.h"
#include "storage/historystore.h"
#include "gui/widgets/screenshot.h"
#include "gui/main/globalhotkey.h"
#include "gui/main/voicerecorder.h"
#include "core/voicenote.h"
#include "core/appfont.h"
#include "core/userdatapaths.h"
#include <QFileDialog>
#include <QActionGroup>
#include <QClipboard>
#include <QDialog>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QImage>
#include <QPushButton>
#include "gui/main/navrail.h"

lmcMainWindow::lmcMainWindow(QWidget* parent, Qt::WindowFlags flags)
    : QWidget(parent, flags) {
  ui.setupUi(this);

  //  Re-home the people list into a sidebar so a chat pane can sit beside it.
  {
    lmcSettings modeSettings;
    singleWindow = modeSettings.value(IDS_SINGLEWINDOW, IDS_SINGLEWINDOW_VAL).toBool();
  }
  sidebar = new QWidget(this);
  sidebar->setObjectName("wgtSidebar");
  sideBox = new QVBoxLayout(sidebar);
  sideBox->setContentsMargins(0, 0, 0, 0);
  sideBox->setSpacing(0);
  if(QLayout* old = layout()) {
    while(QLayoutItem* item = old->takeAt(0)) {
      if(item->widget())
        sideBox->addWidget(item->widget());
      else
        sideBox->addItem(item);
    }
    delete old;
  }
  QHBoxLayout* outer = new QHBoxLayout(this);
  outer->setContentsMargins(0, 0, 0, 0);
  outer->setSpacing(0);
  navRail = new NavRail(this);
  outer->addWidget(navRail);
  splitter = new QSplitter(Qt::Horizontal, this);
  splitter->setObjectName("mainSplitter");
  splitter->setChildrenCollapsible(false);
  splitter->setHandleWidth(1);
  splitter->addWidget(sidebar);
  chatStack = new QStackedWidget(splitter);
  chatStack->setObjectName("chatStack");
  chatPlaceholder = new QWidget(chatStack);
  chatPlaceholder->setObjectName("chatPlaceholder");
  {
    QVBoxLayout* pl = new QVBoxLayout(chatPlaceholder);
    pl->addStretch(1);
    QLabel* logo = new QLabel(chatPlaceholder);
    logo->setAlignment(Qt::AlignCenter);
    QPixmap lp(IDR_LOGO, "PNG");
    if(!lp.isNull())
      logo->setPixmap(lp.scaledToHeight(96, Qt::SmoothTransformation));
    QLabel* hint = new QLabel(tr("Select a person from the list to start chatting"), chatPlaceholder);
    chatHint = hint;
    hint->setObjectName("chatPlaceholderText");
    hint->setAlignment(Qt::AlignCenter);
    hint->setWordWrap(true);
    overviewLabel = new QLabel(chatPlaceholder);
    overviewLabel->setObjectName("chatPlaceholderOverview");
    overviewLabel->setAlignment(Qt::AlignCenter);
    overviewLabel->setWordWrap(true);
    pl->addWidget(logo);
    pl->addWidget(hint);
    pl->addSpacing(10);
    pl->addWidget(overviewLabel);
    pl->addStretch(1);
  }
  chatStack->addWidget(chatPlaceholder);
  splitter->addWidget(chatStack);
  splitter->setStretchFactor(0, 0);
  splitter->setStretchFactor(1, 1);
  sidebar->setMinimumWidth(300);
  sidebar->setMaximumWidth(460);
  chatStack->setVisible(singleWindow);
  outer->addWidget(splitter);

  connect(ui.tvUserList, &QTreeWidget::itemActivated,
          this, &lmcMainWindow::tvUserList_itemActivated);
  connect(ui.tvUserList, &lmcUserTreeWidget::itemContextMenu, this, &lmcMainWindow::tvUserList_itemContextMenu);
  connect(ui.tvUserList, &lmcUserTreeWidget::itemDragDropped, this, &lmcMainWindow::tvUserList_itemDragDropped);
  connect(ui.tvUserList, &QTreeWidget::currentItemChanged,
          this, &lmcMainWindow::tvUserList_currentItemChanged);
  connect(ui.txtNote, &QLineEdit::returnPressed, this, &lmcMainWindow::txtNote_returnPressed);
  connect(ui.txtNote, &lmcLineEdit::lostFocus, this, &lmcMainWindow::txtNote_lostFocus);

  ui.txtNote->installEventFilter(this);
  ui.tvUserList->installEventFilter(this);

  windowLoaded = false;
  shuttingDown = false;
}

lmcMainWindow::~lmcMainWindow(void) {
}

void lmcMainWindow::init(User* pLocalUser, QList<Group>* pGroupList, bool connected) {
  setWindowIcon(QIcon(IDR_APPICON));

  this->pLocalUser = pLocalUser;

  createMainMenu();
  createBrandBar();
  createToolBar();
  createSearchAndEmptyState();
  createStatusMenu();
  createAvatarMenu();

  createTrayMenu();
  createTrayIcon();
  connectionStateChanged(connected);

  createGroupMenu();
  createUserMenu();

  // System-wide screenshot key (Ctrl+Alt+S). If another program owns it, the app goes without it.
  hotkey = new GlobalHotkey(this);
  connect(hotkey, &GlobalHotkey::triggered, this, &lmcMainWindow::screenshotHotkey_triggered);
  if(GlobalHotkey::isSupported() && !hotkey->registerScreenshotKey())
    qWarning("screenshot hotkey Ctrl+Alt+S could not be registered");

  applyUserCardDirection();
  ui.tvUserList->setIconSize(QSize(16, 16));
  ui.tvUserList->setProperty("sidebarStyle", true);
  ui.tvUserList->header()->setSectionsMovable(false);
  ui.tvUserList->header()->setStretchLastSection(false);
  ui.tvUserList->header()->setSectionResizeMode(0, QHeaderView::Stretch);
  btnStatus->setIconSize(QSize(20, 20));
  int index = Helper::statusIndexFromCode(pLocalUser->status);
  //	if status is not recognized, default to available
  index = qMax(index, 0);
  btnStatus->setIcon(QIcon(QPixmap(statusPic[index], "PNG")));
  statusGroup->actions()[index]->setChecked(true);
  QFont font = ui.lblUserName->font();
  int fontSize = ui.lblUserName->fontInfo().pixelSize();
  fontSize += (fontSize * 0.1);
  font.setPixelSize(fontSize);
  font.setBold(true);
  ui.lblUserName->setFont(font);
  ui.lblStatus->setText(statusGroup->checkedAction()->text());
  nAvatar = pLocalUser->avatar;
  ui.txtNote->setText(pLocalUser->note);

  pSoundPlayer = new lmcSoundPlayer();
  pSettings = new lmcSettings();
  restoreGeometry(pSettings->value(IDS_WINDOWMAIN).toByteArray());
  if(singleWindow) {
    setMinimumSize(880, 520);
    if(width() < 960 || height() < 600)
      resize(1040, 680);
    splitter->setSizes(QList<int>() << 340 << 700);
  }
  //	get saved settings
  settingsChanged(true);
  setUIText();

  initGroups(pGroupList);
}

void lmcMainWindow::start(void) {
  //	if no avatar is set, select a random avatar (useful when running for the first time)
  if(nAvatar > AVT_COUNT) {
    nAvatar = QRandomGenerator::global()->bounded(AVT_COUNT);
  }
  // This method should only be called from here, otherwise an MT_Notify message is sent
  // and the program will connect to the network before start() is called.
  setAvatar();
  pTrayIcon->setVisible(showSysTray);
  if(pSettings->value(IDS_AUTOSHOW, IDS_AUTOSHOW_VAL).toBool())
    show();
}

void lmcMainWindow::embedChat(QWidget* chat) {
  if(!chatStack || chatStack->indexOf(chat) != -1)
    return;
  chatStack->addWidget(chat);
  //  When the chat is closed (deleted) fall back to the neighbour or the hint page.
  connect(chat, &QObject::destroyed, this, [this]() {
    if(chatStack && chatStack->currentWidget() == nullptr)
      chatStack->setCurrentWidget(chatPlaceholder);
  });
}

void lmcMainWindow::showEmbeddedChat(QWidget* chat) {
  embedChat(chat);
  chatStack->setCurrentWidget(chat);
  chat->show();
  clearUnread(chat->property("manaraPeer").toString());
}

void lmcMainWindow::setUnread(const QString& userId, int count) {
  QTreeWidgetItem* item = getUserItem(const_cast<QString*>(&userId));
  if(!item)
    return;
  item->setData(0, UnreadRole, count);
  ui.tvUserList->viewport()->update();
}

void lmcMainWindow::setLink(const QString& userId, int netType, int quality, int rttMs) {
  QTreeWidgetItem* item = getUserItem(const_cast<QString*>(&userId));
  if(!item)
    return;
  item->setData(0, NetTypeRole, netType);
  item->setData(0, QualityRole, quality);
  item->setToolTip(0, rttMs >= 0 ? tr("Response time: %1 ms").arg(rttMs) : QString());
  ui.tvUserList->viewport()->update();
}

int lmcMainWindow::unreadOf(const QString& userId) {
  QTreeWidgetItem* item = getUserItem(const_cast<QString*>(&userId));
  return item ? item->data(0, UnreadRole).toInt() : 0;
}

void lmcMainWindow::noteIncoming(const QString& userId, QWidget* chat, bool isFile) {
  if(!chatStack)
    return;
  const bool seen = chatStack->currentWidget() == chat && isActiveWindow() && !isMinimized() && !isHidden();
  if(seen)
    return;
  if(QTreeWidgetItem* mi = getUserItem(const_cast<QString*>(&userId)))
    mi->setData(0, MutedRole, Mute::isMuted(userId));
  setUnread(userId, unreadOf(userId) + 1);
  if(isFile && !isActiveWindow() && !Mute::isMuted(userId)) {
    QTreeWidgetItem* item = getUserItem(const_cast<QString*>(&userId));
    const QString who = item ? item->text(0) : userId;
    showTrayMessage(TM_Transfer, tr("%1 wants to send you a file").arg(who));
  }
}

void lmcMainWindow::clearUnread(const QString& userId) {
  if(unreadOf(userId) > 0)
    setUnread(userId, 0);
}

void lmcMainWindow::showChatIfIdle(QWidget* chat) {
  if(chatStack && chatStack->currentWidget() == chatPlaceholder)
    showEmbeddedChat(chat);
}

void lmcMainWindow::showForChat() {
  //  Same idea as the old minimised chat window: make sure the user can notice it.
  if(isHidden()) {
    setWindowState(windowState() | Qt::WindowMinimized);
    show();
  }
}

void lmcMainWindow::show(void) {
  windowLoaded = true;
  QWidget::show();
}

void lmcMainWindow::restore(void) {
  qCDebug(lmcUi(), "Main restore/show");
  //	if window is minimized, restore it to previous state
  if(windowState().testFlag(Qt::WindowMinimized))
    setWindowState(windowState() & ~Qt::WindowMinimized);
  setWindowState(windowState() | Qt::WindowActive);
  raise(); // make main window the top most window of the application
  show();
  activateWindow(); // bring window to foreground
}

void lmcMainWindow::minimize(void) {
  // This function actually hides the window, basically the opposite of restore()
  qCDebug(lmcUi(), "Main minimize/hide");
  hide();
  showMinimizeMessage();
}

void lmcMainWindow::setShuttingDown(bool shuttingDown) {
  this->shuttingDown = shuttingDown;
}

void lmcMainWindow::stop(void) {
  //	These settings are saved only if the window was opened at least once by the user
  if(windowLoaded) {
    pSettings->setValue(IDS_WINDOWMAIN, saveGeometry());
    pSettings->setValue(IDS_MINIMIZEMSG, showMinimizeMsg, IDS_MINIMIZEMSG_VAL);
  }

  pSettings->beginWriteArray(IDS_GROUPEXPHDR);
  for(int index = 0; index < ui.tvUserList->topLevelItemCount(); index++) {
    pSettings->setArrayIndex(index);
    pSettings->setValue(IDS_GROUP, ui.tvUserList->topLevelItem(index)->isExpanded());
  }
  pSettings->endArray();

  pTrayIcon->hide();

  //	delete all temp files from cache
  QDir cacheDir(StdLocation::cacheDir());
  if(!cacheDir.exists())
    return;
  QDir::Filters filters = QDir::Files | QDir::Readable;
  QDir::SortFlags sort = QDir::Name;
  //  save all cached conversations to history, then delete the files
  QString filter = "msg_*.tmp";
  // One view reused across files: clear identity + rows before each restore.
  // Corrupt cache is always deleted; valid only after a successful save
  // (closed store keeps the cache for the next shutdown).
  ChatMessageView messageLog;
  const QString shutdownLocalId = pLocalUser ? pLocalUser->id : QString();
  QStringList fileNames = cacheDir.entryList(QStringList() << filter, filters, sort);
  for(QString fileName : fileNames) {
    QString filePath = cacheDir.absoluteFilePath(fileName);
    messageLog.localId = shutdownLocalId;
    messageLog.initChat();
    if(!messageLog.restoreMessageLog(filePath, false)) {
      QFile::remove(filePath);
      continue;
    }
    if(HistoryStore::instance()->saveSession(messageLog.peerName,
                                             QDateTime::currentDateTime(),
                                             messageLog.storedMessages()))
      QFile::remove(filePath);
  }

  // Delete all other temp files, preserving unsaved msg_*.tmp.
  filter = "*.tmp";
  fileNames = cacheDir.entryList(QStringList() << filter, filters, sort);
  for(QString fileName : fileNames) {
    if(fileName.startsWith(QStringLiteral("msg_")))
      continue;
    QString filePath = cacheDir.absoluteFilePath(fileName);
    QFile::remove(filePath);
  }
}

void lmcMainWindow::addUser(User* pUser) {
  if(!pUser)
    return;

  int index = Helper::statusIndexFromCode(pUser->status);
  if(!pUser->address.isEmpty())
    Diagnostics::seenPeers().insert(pUser->address);

  lmcUserTreeWidgetUserItem* pItem = new lmcUserTreeWidgetUserItem();
  pItem->setData(0, IdRole, pUser->id);
  pItem->setData(0, TypeRole, "User");
  pItem->setData(0, StatusRole, index);
  pItem->setData(0, SubtextRole, pUser->note);
  pItem->setData(0, CapsRole, pUser->caps);
  pItem->setText(0, pUser->name);
  if(statusToolTip)
    pItem->setToolTip(0, lmcStrings::statusDesc()[index]);

  if(index != -1)
    pItem->setIcon(0, QIcon(QPixmap(statusPic[index], "PNG")));

  lmcUserTreeWidgetGroupItem* pGroupItem = (lmcUserTreeWidgetGroupItem*)getGroupItem(&pUser->group);
  pGroupItem->addChild(pItem);
  pGroupItem->sortChildren(0, Qt::AscendingOrder);

  // this should be called after item has been added to tree
  setUserAvatar(&pUser->id, &pUser->avatarPath);

  if(isHidden() || !isActiveWindow()) {
    QString msg = tr("%1 is online.");
    showTrayMessage(TM_Status, msg.arg(pItem->text(0)));
    pSoundPlayer->play(SE_UserOnline);
  }

  sendAvatar(&pUser->id);
  updateEmptyState();
  if(txtSearch && !txtSearch->text().isEmpty())
    applySearchFilter(txtSearch->text());
}

void lmcMainWindow::updateUser(User* pUser) {
  if(!pUser)
    return;

  QTreeWidgetItem* pItem = getUserItem(&pUser->id);
  if(pItem) {
    updateStatusImage(pItem, &pUser->status);
    int index = Helper::statusIndexFromCode(pUser->status);
    pItem->setData(0, StatusRole, index);
    pItem->setData(0, SubtextRole, pUser->note);
    pItem->setText(0, pUser->name);
    if(statusToolTip)
      pItem->setToolTip(0, lmcStrings::statusDesc()[index]);
    QTreeWidgetItem* pGroupItem = pItem->parent();
    pGroupItem->sortChildren(0, Qt::AscendingOrder);
  }
}

void lmcMainWindow::removeUser(QString* lpszUserId) {
  QTreeWidgetItem* pItem = getUserItem(lpszUserId);
  if(!pItem)
    return;

  QString name = pItem->text(0);
  QTreeWidgetItem* pGroup = pItem->parent();
  if(pGroup)
    pGroup->removeChild(pItem);
  delete pItem;
  updateEmptyState();

  if(isHidden() || !isActiveWindow()) {
    QString msg = tr("%1 is offline.");
    showTrayMessage(TM_Status, msg.arg(name));
    pSoundPlayer->play(SE_UserOffline);
  }
}

void lmcMainWindow::receiveMessage(MessageType type, QString* lpszUserId, XmlMessage* pMessage) {
  QString filePath;

  switch(type) {
  case MT_Avatar:
    filePath = pMessage->data(XN_FILEPATH);
    setUserAvatar(lpszUserId, &filePath);
    break;
  default:
    break;
  }
}

void lmcMainWindow::connectionStateChanged(bool connected) {
  if(connected)
    showTrayMessage(TM_Connection, tr("You are online."));
  else
    showTrayMessage(TM_Connection, tr("You are no longer connected."), lmcStrings::appName(), TMI_Warning);

  bConnected = connected;
  setTrayTooltip();
  updateOverview();
}

void lmcMainWindow::settingsChanged(bool init) {
  if(navRail)
    navRail->setDark(Application::wantsDarkStyle());
  showSysTray = pSettings->value(IDS_SYSTRAY, IDS_SYSTRAY_VAL).toBool();
  showSysTrayMsg = pSettings->value(IDS_SYSTRAYMSG, IDS_SYSTRAYMSG_VAL).toBool();
  //	this setting should be loaded only at window init
  if(init)
    showMinimizeMsg = pSettings->value(IDS_MINIMIZEMSG, IDS_MINIMIZEMSG_VAL).toBool();
  //	this operation should not be done when window inits
  if(!init)
    pTrayIcon->setVisible(showSysTray);
  minimizeHide = pSettings->value(IDS_MINIMIZETRAY, IDS_MINIMIZETRAY_VAL).toBool();
  singleClickActivation = pSettings->value(IDS_SINGLECLICKTRAY, IDS_SINGLECLICKTRAY_VAL).toBool();
  allowSysTrayMinimize = pSettings->value(IDS_ALLOWSYSTRAYMIN, IDS_ALLOWSYSTRAYMIN_VAL).toBool();
  showAlert = pSettings->value(IDS_ALERT, IDS_ALERT_VAL).toBool();
  noBusyAlert = pSettings->value(IDS_NOBUSYALERT, IDS_NOBUSYALERT_VAL).toBool();
  noDNDAlert = pSettings->value(IDS_NODNDALERT, IDS_NODNDALERT_VAL).toBool();
  statusToolTip = pSettings->value(IDS_STATUSTOOLTIP, IDS_STATUSTOOLTIP_VAL).toBool();
  int viewType = pSettings->value(IDS_USERLISTVIEW, IDS_USERLISTVIEW_VAL).toInt();
  ui.tvUserList->setView((UserListView)viewType);
  for(int index = 0; index < ui.tvUserList->topLevelItemCount(); index++) {
    QTreeWidgetItem* item = ui.tvUserList->topLevelItem(index);
    for(int childIndex = 0; childIndex < item->childCount(); childIndex++) {
      QTreeWidgetItem* childItem = item->child(childIndex);
      //			QSize itemSize = ui.tvUserList->view() == ULV_Detailed ? QSize(0, 36) : QSize(0, 20);
      //			childItem->setSizeHint(0, itemSize);

      QString toolTip = statusToolTip ? lmcStrings::statusDesc()[childItem->data(0, StatusRole).toInt()] : QString();
      childItem->setToolTip(0, toolTip);
    }
  }
  pSoundPlayer->settingsChanged();
  ui.lblUserName->setText(pLocalUser->name); // in case display name has been changed
}

void lmcMainWindow::showTrayMessage(TrayMessageType type, QString szMessage, QString szTitle, TrayMessageIcon icon) {
  if(!showSysTray || !showSysTrayMsg)
    return;

  bool showMsg = showSysTray;

  switch(type) {
  case TM_Message:
  case TM_Status:
    if(!showAlert || (pLocalUser->status == "Busy" && noBusyAlert) || (pLocalUser->status == "NoDisturb" && noDNDAlert))
      return;
    break;
  default:
    break;
  }

  if(szTitle.isNull())
    szTitle = lmcStrings::appName();

  QSystemTrayIcon::MessageIcon trayIcon = QSystemTrayIcon::Information;
  switch(icon) {
  case TMI_Info:
    trayIcon = QSystemTrayIcon::Information;
    break;
  case TMI_Warning:
    trayIcon = QSystemTrayIcon::Warning;
    break;
  case TMI_Error:
    trayIcon = QSystemTrayIcon::Critical;
    break;
  default:
    break;
  }

  if(showMsg) {
    lastTrayMessageType = type;
    pTrayIcon->showMessage(szTitle, szMessage, trayIcon);
  }
}

QList<QTreeWidgetItem*> lmcMainWindow::getContactsList(void) {
  QList<QTreeWidgetItem*> contactsList;
  for(int index = 0; index < ui.tvUserList->topLevelItemCount(); index++)
    contactsList.append(ui.tvUserList->topLevelItem(index)->clone());

  return contactsList;
}

bool lmcMainWindow::eventFilter(QObject* pObject, QEvent* pEvent) {
  Q_UNUSED(pObject);
  if(pEvent->type() == QEvent::KeyPress) {
    QKeyEvent* pKeyEvent = static_cast<QKeyEvent*>(pEvent);
    if(pKeyEvent->key() == Qt::Key_Escape) {
      close();
      return true;
    }
  }

  return false;
}

void lmcMainWindow::closeEvent(QCloseEvent* pEvent) {
  if(shuttingDown) {
    qCInfo(lmcUi(), "Shutdown: main close accepted (shutdown)");
    pEvent->accept();
    return;
  }
  qCDebug(lmcUi(), "Main closeEvent, minimizing to tray");
  pEvent->ignore();
  minimize();
}

void lmcMainWindow::changeEvent(QEvent* pEvent) {
  switch(pEvent->type()) {
  case QEvent::WindowStateChange:
    if(minimizeHide) {
      QWindowStateChangeEvent* e = (QWindowStateChangeEvent*)pEvent;
      if(isMinimized() && e->oldState() != Qt::WindowMinimized) {
        QTimer::singleShot(0, this, &QWidget::hide);
        pEvent->ignore();
        showMinimizeMessage();
      }
    }
    break;
  case QEvent::ActivationChange:
    if(isActiveWindow() && chatStack && chatStack->currentWidget() != chatPlaceholder)
      clearUnread(chatStack->currentWidget()->property("manaraPeer").toString());
    break;
  case QEvent::LanguageChange:
    setUIText();
    break;
  case QEvent::LayoutDirectionChange:
    applyUserCardDirection();
    break;
  default:
    break;
  }

  QWidget::changeEvent(pEvent);
}

void lmcMainWindow::sendMessage(MessageType type, QString* lpszUserId, XmlMessage* pMessage) {
  emit messageSent(type, lpszUserId, pMessage);
}

void lmcMainWindow::trayShowAction_triggered(void) {
  restore();
}

void lmcMainWindow::trayHistoryAction_triggered(void) {
  emit showHistory();
}

void lmcMainWindow::trayFileAction_triggered(void) {
  emit showTransfers();
}

void lmcMainWindow::traySettingsAction_triggered(void) {
  emit showSettings();
}

//  Set, change or remove the start-up password. Changing/removing asks for the current one first.
void lmcMainWindow::appLockAction_triggered(void) {
  lmcSettings st;
  const QString record = st.value(IDS_APPLOCK).toString();
  if(!record.isEmpty()) {
    bool ok = false;
    const QString cur = QInputDialog::getText(this, tr("App lock"), tr("Current password:"), QLineEdit::Password, QString(), &ok);
    if(!ok)
      return;
    if(!AppLock::verify(cur, record)) {
      QMessageBox::warning(this, tr("App lock"), tr("Wrong password."));
      return;
    }
  }
  bool ok = false;
  const QString first = QInputDialog::getText(this, tr("App lock"),
                                              tr("New password (leave empty to turn the lock off):"),
                                              QLineEdit::Password, QString(), &ok);
  if(!ok)
    return;
  if(first.isEmpty()) {
    st.setValue(IDS_APPLOCK, QString());
    st.sync();
    QMessageBox::information(this, tr("App lock"), tr("The lock is off."));
    return;
  }
  if(first.size() < 4) {
    QMessageBox::warning(this, tr("App lock"), tr("The password must be at least 4 characters."));
    return;
  }
  const QString again = QInputDialog::getText(this, tr("App lock"), tr("Type it again:"), QLineEdit::Password, QString(), &ok);
  if(!ok)
    return;
  if(again != first) {
    QMessageBox::warning(this, tr("App lock"), tr("The two passwords differ."));
    return;
  }
  st.setValue(IDS_APPLOCK, AppLock::makeRecord(first));
  st.sync();
  QMessageBox::information(this, tr("App lock"),
                           tr("The lock is on. The password is asked each time the program starts. It keeps people out of "
                              "the program window; it does not encrypt your messages or files."));
}

void lmcMainWindow::findDeviceAction_triggered(void) {
  lmcConnectionDialog dlg(this);
  connect(&dlg, &lmcConnectionDialog::addressAdded, this, &lmcMainWindow::deviceAddressAdded);
  dlg.exec();
}

void lmcMainWindow::diagnosticsAction_triggered(void) {
  const QString path = QFileDialog::getSaveFileName(this, tr("Save Diagnostics Report..."),
                                                    QStringLiteral("MANARA-diagnostics.txt"), tr("Text files (*.txt)"));
  if(path.isEmpty())
    return;
  if(Diagnostics::save(path))
    QMessageBox::information(this, windowTitle(),
                             tr("The report was saved. It contains no messages or file names, but it lists your network "
                                "addresses: read it before you send it."));
  else
    QMessageBox::warning(this, windowTitle(), tr("The file could not be written."));
}

void lmcMainWindow::trayAboutAction_triggered(void) {
  emit showAbout();
}

void lmcMainWindow::trayExitAction_triggered(void) {
  emit appExiting();
}

void lmcMainWindow::statusAction_triggered(QAction* action) {
  QString status = action->data().toString();
  int index = Helper::statusIndexFromCode(status);
  if(index != -1) {
    btnStatus->setIcon(QIcon(QPixmap(statusPic[index], "PNG")));
    ui.lblStatus->setText(statusGroup->checkedAction()->text());
    pLocalUser->status = statusCode[index];
    pSettings->setValue(IDS_STATUS, pLocalUser->status);

    sendMessage(MT_Status, NULL, &status);
  }
}

void lmcMainWindow::avatarAction_triggered(void) {
  setAvatar();
}

void lmcMainWindow::avatarBrowseAction_triggered(void) {
  QString dir = pSettings->value(IDS_OPENPATH, IDS_OPENPATH_VAL).toString();
  QString fileName = QFileDialog::getOpenFileName(this, tr("Select avatar picture"), dir,
                                                  "Images (*.bmp *.gif *.jpg *.jpeg *.png *.tif *.tiff)");
  if(!fileName.isEmpty()) {
    pSettings->setValue(IDS_OPENPATH, QFileInfo(fileName).dir().absolutePath());
    setAvatar(fileName);
  }
}

void lmcMainWindow::chatRoomAction_triggered(void) {
  // Generate a thread id which is a combination of the local user id and a guid
  // This ensures that no other user will generate an identical thread id
  QString threadId = Helper::getUuid();
  threadId.prepend(pLocalUser->id);
  emit chatRoomStarting(&threadId);
}

void lmcMainWindow::publicChatAction_triggered(void) {
  emit showPublicChat();
}

void lmcMainWindow::refreshAction_triggered(void) {
  QString szUserId;
  QString szMessage;

  sendMessage(MT_Refresh, &szUserId, &szMessage);
}

void lmcMainWindow::helpAction_triggered(void) {
  QRect rect = geometry();
  emit showHelp(&rect);
}

void lmcMainWindow::homePageAction_triggered(void) {
  QDesktopServices::openUrl(QUrl(IDA_DOMAIN));
}

void lmcMainWindow::updateAction_triggered(void) {
  QRect rect = geometry();
  emit showUpdate(&rect);
}

void lmcMainWindow::trayIcon_activated(QSystemTrayIcon::ActivationReason reason) {
  switch(reason) {
  case QSystemTrayIcon::Trigger:
    if(singleClickActivation)
      processTrayIconTrigger();
    break;
  case QSystemTrayIcon::DoubleClick:
    if(!singleClickActivation)
      processTrayIconTrigger();
    break;
  default:
    break;
  }
}

void lmcMainWindow::trayMessage_clicked(void) {
  switch(lastTrayMessageType) {
  case TM_Status:
    trayShowAction_triggered();
    break;
  case TM_Transfer:
    emit showTransfers();
    break;
  case TM_Message:
    if(!lastAlertPeer.isEmpty()) {
      QString id = lastAlertPeer;
      emit chatStarting(&id);
    }
    break;
  default:
    break;
  }
}

void lmcMainWindow::showMessageAlert(const QString& userId, const QString& name) {
  lastAlertPeer = userId;
  lastTrayMessageType = TM_Message;
  showTrayMessage(TM_Message, tr("New message from %1").arg(name));
}

void lmcMainWindow::tvUserList_itemActivated(QTreeWidgetItem* pItem, int column) {
  Q_UNUSED(column);
  if(pItem->data(0, TypeRole).toString().compare("User") == 0) {
    QString szUserId = pItem->data(0, IdRole).toString();
    emit chatStarting(&szUserId);
  }
}

void lmcMainWindow::tvUserList_itemContextMenu(QTreeWidgetItem* pItem, QPoint& pos) {
  if(!pItem)
    return;

  if(pItem->data(0, TypeRole).toString().compare("Group") == 0) {
    for(int index = 0; index < pGroupMenu->actions().count(); index++)
      pGroupMenu->actions()[index]->setData(pItem->data(0, IdRole));

    bool defGroup = (pItem->data(0, IdRole).toString().compare(GRP_DEFAULT_ID) == 0);
    pGroupMenu->actions()[3]->setEnabled(!defGroup);
    pGroupMenu->exec(pos);
  } else if(pItem->data(0, TypeRole).toString().compare("User") == 0) {
    for(int index = 0; index < pUserMenu->actions().count(); index++)
      pUserMenu->actions()[index]->setData(pItem->data(0, IdRole));

    bool fileCap = ((pItem->data(0, CapsRole).toUInt() & UC_File) == UC_File);
    pUserMenu->actions()[1]->setEnabled(fileCap);
    bool folderCap = ((pItem->data(0, CapsRole).toUInt() & UC_Folder) == UC_Folder);
    pUserMenu->actions()[2]->setEnabled(folderCap);

    const QString userId = pItem->data(0, IdRole).toString();
    const bool muted = Mute::isMuted(userId);
    QAction* shotAction = fileCap ? pUserMenu->addAction(tr("Send screenshot")) : nullptr;
    QAction* voiceAction = fileCap ? pUserMenu->addAction(tr("Send voice note...")) : nullptr;
    QAction* verifyAction = pUserMenu->addAction(tr("Verify identity..."));
    QAction* muteSep = pUserMenu->addSeparator();
    QAction* muteAction = pUserMenu->addAction(muted ? tr("Unmute notifications") : tr("Mute notifications"));
    QAction* chosen = pUserMenu->exec(pos);
    if(chosen == muteAction) {
      Mute::setMuted(userId, !muted);
      pItem->setData(0, MutedRole, !muted);
      ui.tvUserList->viewport()->update();
    }
    if(chosen == verifyAction)
      emit verifyIdentityRequested(userId);
    if(voiceAction && chosen == voiceAction)
      sendVoiceNote(userId);
    if(shotAction && chosen == shotAction) {
      QString path = ScreenShot::captureToTemp(this);
      if(!path.isEmpty())
        sendMessage(MT_File, const_cast<QString*>(&userId), &path);
    }
    if(shotAction) {
      pUserMenu->removeAction(shotAction);
      delete shotAction;
    }
    if(voiceAction) {
      pUserMenu->removeAction(voiceAction);
      delete voiceAction;
    }
    pUserMenu->removeAction(verifyAction);
    delete verifyAction;
    pUserMenu->removeAction(muteAction);
    pUserMenu->removeAction(muteSep);
    delete muteAction;
    delete muteSep;
  }
}

void lmcMainWindow::sendVoiceNote(const QString& userId) {
  if(!VoiceRecorder::isSupported()) {
    QMessageBox::information(this, lmcStrings::appName(), tr("No microphone was found on this computer."));
    return;
  }
  VoiceRecorder rec;
  QString err;
  if(!rec.start(&err)) {
    QMessageBox::warning(this, lmcStrings::appName(), tr("Recording could not start. Check that a microphone is connected and that apps are allowed to use it."));
    return;
  }
  QDialog dlg(this);
  dlg.setWindowTitle(tr("Voice note"));
  QVBoxLayout* col = new QVBoxLayout(&dlg);
  QLabel* info = new QLabel(tr("Recording... speak now."), &dlg);
  info->setAlignment(Qt::AlignCenter);
  QLabel* time = new QLabel(QStringLiteral("0:00"), &dlg);
  time->setAlignment(Qt::AlignCenter);
  QFont big = time->font();
  big.setPointSize(big.pointSize() + 12);
  big.setBold(true);
  time->setFont(big);
  QHBoxLayout* row = new QHBoxLayout();
  QPushButton* send = new QPushButton(tr("Stop and send"), &dlg);
  QPushButton* cancel = new QPushButton(tr("Cancel"), &dlg);
  send->setDefault(true);
  row->addWidget(send);
  row->addWidget(cancel);
  col->addWidget(info);
  col->addWidget(time);
  col->addLayout(row);
  connect(send, &QPushButton::clicked, &dlg, &QDialog::accept);
  connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
  connect(&rec, &VoiceRecorder::tick, &dlg, [time](int s) { time->setText(VoiceNote::durationText(s)); });
  connect(&rec, &VoiceRecorder::limitReached, &dlg, &QDialog::accept);
  if(dlg.exec() != QDialog::Accepted) {
    rec.cancel();
    return;
  }
  QString path = rec.stopAndSave();
  if(path.isEmpty()) {
    QMessageBox::information(this, lmcStrings::appName(), tr("The recording was too short to send."));
    return;
  }
  QString id = userId;
  sendMessage(MT_File, &id, &path);
}

void lmcMainWindow::screenshotHotkey_triggered(void) {
  const QString path = ScreenShot::captureRegionToTemp(this);
  if(path.isEmpty())
    return;
  QGuiApplication::clipboard()->setImage(QImage(path));
  QTreeWidgetItem* it = ui.tvUserList->currentItem();
  const bool canSend = it && it->data(0, TypeRole).toString().compare("User") == 0 &&
                       ((it->data(0, CapsRole).toUInt() & UC_File) == UC_File);
  if(canSend) {
    const QString name = it->text(0);
    if(QMessageBox::question(this, lmcStrings::appName(),
                             tr("The screenshot was copied to the clipboard. Send it to %1 as well?").arg(name)) == QMessageBox::Yes) {
      QString id = it->data(0, IdRole).toString();
      QString p = path;
      sendMessage(MT_File, &id, &p);
    }
  } else {
    showTrayMessage(TM_Minimize, tr("The screenshot was copied to the clipboard."), lmcStrings::appName(), TMI_Info);
  }
}

void lmcMainWindow::tvUserList_itemDragDropped(QTreeWidgetItem* pItem) {
  if(dynamic_cast<lmcUserTreeWidgetUserItem*>(pItem)) {
    QString szUserId = pItem->data(0, IdRole).toString();
    QString szMessage = pItem->parent()->data(0, IdRole).toString();
    sendMessage(MT_Group, &szUserId, &szMessage);
    QTreeWidgetItem* pGroupItem = pItem->parent();
    pGroupItem->sortChildren(0, Qt::AscendingOrder);
  } else if(dynamic_cast<lmcUserTreeWidgetGroupItem*>(pItem)) {
    int index = ui.tvUserList->indexOfTopLevelItem(pItem);
    QString groupId = pItem->data(0, IdRole).toString();
    emit groupUpdated(GO_Move, groupId, index);
  }
}

void lmcMainWindow::tvUserList_currentItemChanged(QTreeWidgetItem* pCurrent, QTreeWidgetItem* pPrevious) {
  Q_UNUSED(pPrevious);
  bool bEnabled = (pCurrent && pCurrent->data(0, TypeRole).toString().compare("User") == 0);
  toolChatAction->setEnabled(bEnabled);
  toolFileAction->setEnabled(bEnabled);
  const QString hintText = bEnabled ? QString() : tr("Select a person first");
  toolChatAction->setToolTip(hintText);
  toolFileAction->setToolTip(hintText);
}

void lmcMainWindow::groupAddAction_triggered(void) {
  QString groupName = QInputDialog::getText(this, tr("Add New Group"), tr("Enter a name for the group"));

  if(groupName.isNull())
    return;

  if(getGroupItemByName(&groupName)) {
    QString msg = tr("A group named '%1' already exists. Please enter a different name.");
    QMessageBox::warning(this, lmcStrings::appName(), msg.arg(groupName));
    return;
  }

  //generate a group id that is not assigned to any existing group
  QString groupId;
  do {
    groupId = Helper::getUuid();
  } while(getGroupItem(&groupId));

  emit groupUpdated(GO_New, groupId, groupName);
  lmcUserTreeWidgetGroupItem* pItem = new lmcUserTreeWidgetGroupItem();
  pItem->setData(0, IdRole, groupId);
  pItem->setData(0, TypeRole, "Group");
  pItem->setText(0, groupName);
  pItem->setSizeHint(0, QSize(0, 20));
  ui.tvUserList->addTopLevelItem(pItem);
  //	set the item as expanded after adding it to the treeview, else wont work
  pItem->setExpanded(true);
}

void lmcMainWindow::groupRenameAction_triggered(void) {
  QTreeWidgetItem* pGroupItem = ui.tvUserList->currentItem();
  QString groupId = pGroupItem->data(0, IdRole).toString();
  QString oldName = pGroupItem->data(0, Qt::DisplayRole).toString();
  QString newName = QInputDialog::getText(this, tr("Rename Group"),
                                          tr("Enter a new name for the group"), QLineEdit::Normal, oldName);

  if(newName.isNull() || newName.compare(oldName) == 0)
    return;

  if(getGroupItemByName(&newName)) {
    QString msg = tr("A group named '%1' already exists. Please enter a different name.");
    QMessageBox::warning(this, lmcStrings::appName(), msg.arg(newName));
    return;
  }

  emit groupUpdated(GO_Rename, groupId, newName);
  pGroupItem->setText(0, newName);
}

void lmcMainWindow::groupDeleteAction_triggered(void) {
  QTreeWidgetItem* pGroupItem = ui.tvUserList->currentItem();
  QString groupId = pGroupItem->data(0, IdRole).toString();
  QString defGroupId = GRP_DEFAULT_ID;
  QTreeWidgetItem* pDefGroupItem = getGroupItem(&defGroupId);
  while(pGroupItem->childCount()) {
    QTreeWidgetItem* pUserItem = pGroupItem->child(0);
    pGroupItem->removeChild(pUserItem);
    pDefGroupItem->addChild(pUserItem);
    QString szUserId = pUserItem->data(0, IdRole).toString();
    QString szMessage = pUserItem->parent()->data(0, IdRole).toString();
    sendMessage(MT_Group, &szUserId, &szMessage);
  }
  pDefGroupItem->sortChildren(0, Qt::AscendingOrder);

  emit groupUpdated(GO_Delete, groupId, QVariant());
  ui.tvUserList->takeTopLevelItem(ui.tvUserList->indexOfTopLevelItem(pGroupItem));
}

void lmcMainWindow::userConversationAction_triggered(void) {
  QString userId = ui.tvUserList->currentItem()->data(0, IdRole).toString();
  emit chatStarting(&userId);
}

void lmcMainWindow::userBroadcastAction_triggered(void) {
  emit showBroadcast();
}

void lmcMainWindow::userFileAction_triggered(void) {
  QString userId = ui.tvUserList->currentItem()->data(0, IdRole).toString();
  QString dir = pSettings->value(IDS_OPENPATH, IDS_OPENPATH_VAL).toString();
  QString fileName = QFileDialog::getOpenFileName(this, QString(), dir);
  if(!fileName.isEmpty()) {
    pSettings->setValue(IDS_OPENPATH, QFileInfo(fileName).dir().absolutePath());
    sendMessage(MT_File, &userId, &fileName);
  }
}

void lmcMainWindow::userFolderAction_triggered(void) {
  QString userId = ui.tvUserList->currentItem()->data(0, IdRole).toString();
  QString dir = pSettings->value(IDS_OPENPATH, IDS_OPENPATH_VAL).toString();
  QString path = QFileDialog::getExistingDirectory(this, QString(), dir, QFileDialog::ShowDirsOnly);
  if(!path.isEmpty()) {
    pSettings->setValue(IDS_OPENPATH, QFileInfo(path).absolutePath());
    sendMessage(MT_Folder, &userId, &path);
  }
}

void lmcMainWindow::userInfoAction_triggered(void) {
  QString userId = ui.tvUserList->currentItem()->data(0, IdRole).toString();
  QString message;
  sendMessage(MT_Query, &userId, &message);
}

void lmcMainWindow::txtNote_returnPressed(void) {
  //	Shift the focus from txtNote to another control
  ui.tvUserList->setFocus();
}

void lmcMainWindow::txtNote_lostFocus(void) {
  QString note = ui.txtNote->text();
  if(note == pLocalUser->note)
    return;
  pSettings->setValue(IDS_NOTE, note, IDS_NOTE_VAL);
  pLocalUser->note = note;
  sendMessage(MT_Note, NULL, &note);
}

// ---- MANARA header, search field and empty state ----
void lmcMainWindow::createBrandBar(void) {
  QWidget* bar = new QWidget(this);
  bar->setObjectName("brandBar");
  // The brand lockup follows the UI direction: Arabic reads "منارة ماسنجر" from the right.
  QHBoxLayout* row = new QHBoxLayout(bar);
  row->setContentsMargins(4, 2, 4, 2);
  row->setSpacing(8);

  QLabel* mark = new QLabel(bar);
  mark->setObjectName("brandMark");
  mark->setPixmap(QIcon(IDR_APPICON).pixmap(QSize(28, 28)));
  mark->setFixedSize(28, 28);

  QLabel* name = new QLabel(tr("MANARA"), bar);
  name->setObjectName("brandName");
  QLabel* sub = new QLabel(tr("Messenger"), bar);
  sub->setObjectName("brandSub");

  row->addWidget(mark);
  row->addWidget(name);
  row->addWidget(sub);
  row->addStretch(1);

  //  Light/dark switch lives in the navigation rail (same setting as Preferences > Mode).
  navRail->setDark(Application::wantsDarkStyle());
  connect(navRail, &NavRail::themeClicked, this, [this]() {
    lmcSettings settings;
    settings.setValue(IDS_APPEARANCE_MODE,
                      Application::wantsDarkStyle() ? QStringLiteral("light") : QStringLiteral("dark"),
                      IDS_APPEARANCE_MODE_VAL);
    settings.sync();
    Application::applyBuiltInStyle();
    navRail->setDark(Application::wantsDarkStyle());
    emit appearanceToggled();
  });
  connect(navRail, &NavRail::chatsClicked, this, [this]() { ui.tvUserList->setFocus(); });
  connect(navRail, &NavRail::filesClicked, this, &lmcMainWindow::trayFileAction_triggered);
  connect(navRail, &NavRail::groupsClicked, this, &lmcMainWindow::chatRoomAction_triggered);
  connect(navRail, &NavRail::broadcastClicked, this, &lmcMainWindow::userBroadcastAction_triggered);
  connect(navRail, &NavRail::settingsClicked, this, &lmcMainWindow::traySettingsAction_triggered);

  // One menu button replaces the classic menu bar (same actions, same menus).
  QToolButton* menuButton = new QToolButton(bar);
  menuButton->setObjectName("btnMainMenu");
  menuButton->setText(QString::fromUtf8("\xE2\x8B\xAE"));
  menuButton->setToolTip(tr("Menu"));
  menuButton->setPopupMode(QToolButton::InstantPopup);
  menuButton->setAutoRaise(true);
  QMenu* allMenus = new QMenu(menuButton);
  if(pMainMenu) {
    //	One grouped list (design: files/history/broadcast | rooms | preferences | help | exit)
    allMenus->addAction(transferAction);
    allMenus->addAction(historyAction);
    allMenus->addSeparator();
    allMenus->addAction(chatRoomAction);
    allMenus->addAction(publicChatAction);
    allMenus->addAction(refreshAction);
    allMenus->addSeparator();
    allMenus->addAction(appLockAction);
    allMenus->addAction(backupAction);
    allMenus->addAction(restoreAction);
    if(textSizeMenu)
      allMenus->addMenu(textSizeMenu);
    allMenus->addAction(settingsAction);
    allMenus->addSeparator();
    QMenu* help = allMenus->addMenu(tr("&Help"));
    help->addAction(helpAction);
    help->addAction(updateAction);
    help->addAction(findDeviceAction);
    help->addAction(diagnosticsAction);
    help->addSeparator();
    help->addAction(aboutAction);
    allMenus->addSeparator();
    allMenus->addAction(exitAction);
    pMainMenu->hide();
  }
  menuButton->setMenu(allMenus);
  row->addWidget(menuButton);

  QVBoxLayout* box = sideBox;
  if(box)
    box->insertWidget(0, bar);
}

void lmcMainWindow::createSearchAndEmptyState(void) {
  QVBoxLayout* box = sideBox;
  if(!box)
    return;
  const int treeIndex = box->indexOf(ui.tvUserList);

  txtSearch = new QLineEdit(this);
  txtSearch->setObjectName("txtSearch");
  txtSearch->setClearButtonEnabled(true);
  txtSearch->setPlaceholderText(tr("Search people..."));
  connect(txtSearch, &QLineEdit::textChanged, this, &lmcMainWindow::applySearchFilter);
  box->insertWidget(treeIndex, txtSearch);

  lblEmpty = new QLabel(this);
  lblEmpty->setObjectName("lblEmpty");
  lblEmpty->setAlignment(Qt::AlignCenter);
  lblEmpty->setWordWrap(true);
  lblEmpty->setTextFormat(Qt::RichText);
  lblEmpty->setText(QStringLiteral("<p style='font-size:15pt;font-weight:600'>%1</p><p>%2</p><p style='font-size:9pt'>%3</p>")
                        .arg(tr("No one is online yet").toHtmlEscaped(),
                             tr("People on your network appear here automatically.").toHtmlEscaped(),
                             tr("Searching all networks. It can take a few minutes across separate networks. If nobody appears, make sure MANARA is running on the other device, then open the diagnostics report from the menu.").toHtmlEscaped()));
  box->insertWidget(treeIndex + 2, lblEmpty, 1);
  box->removeWidget(ui.wgtToolBar);
  box->addWidget(ui.wgtToolBar);
  updateEmptyState();
}

void lmcMainWindow::createTextSizeMenu(void) {
  textSizeMenu = pToolsMenu->addMenu(tr("&Text size"));
  QActionGroup* group = new QActionGroup(textSizeMenu);
  group->setExclusive(true);
  lmcSettings settings;
  const int current = AppFont::clampPercent(settings.value("Appearance/FontScalePct", AppFont::kDefaultPercent).toInt());
  for(const QString& c : AppFont::choices()) {
    const int pct = c.toInt();
    QAction* a = textSizeMenu->addAction(QStringLiteral("%1%").arg(pct));
    a->setCheckable(true);
    a->setActionGroup(group);
    a->setChecked(pct == current);
    connect(a, &QAction::triggered, this, [pct]() {
      lmcSettings s;
      s.setValue("Appearance/FontScalePct", pct, AppFont::kDefaultPercent);
      s.sync();
      AppFont::apply(pct);
    });
  }
}

void lmcMainWindow::backupAction_triggered(void) {
  const QString dest = QFileDialog::getExistingDirectory(this, tr("Choose where to save the backup"));
  if(dest.isEmpty())
    return;
  lmcSettings settings;
  settings.sync();
  QString out, err;
  if(UserBackup::create(UserDataPaths::sources(settings.fileName()), dest, &out, &err))
    QMessageBox::information(this, lmcStrings::appName(),
                             tr("Backup saved in:\n%1\n\nIt holds your settings, identity keys and chat history.").arg(QDir::toNativeSeparators(out)));
  else
    QMessageBox::warning(this, lmcStrings::appName(), tr("The backup could not be created. (%1)").arg(err));
}

void lmcMainWindow::restoreAction_triggered(void) {
  const QString dir = QFileDialog::getExistingDirectory(this, tr("Choose the backup folder (MANARA-backup-...)"));
  if(dir.isEmpty())
    return;
  if(!UserBackup::isBackup(dir)) {
    QMessageBox::warning(this, lmcStrings::appName(), tr("That folder is not a MANARA backup."));
    return;
  }
  if(QMessageBox::warning(this, lmcStrings::appName(),
                          tr("Restoring replaces your current settings, keys and chat history with the backup. "
                             "Your current data is kept beside it in a folder ending with \".before-restore\".\n\n"
                             "The program will close now and apply the restore the next time you start it. Continue?"),
                          QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
    return;
  QString err;
  if(!UserBackup::stage(dir, UserDataPaths::pendingDir(), &err)) {
    QMessageBox::warning(this, lmcStrings::appName(), tr("The backup could not be prepared. Nothing was changed. (%1)").arg(err));
    return;
  }
  trayExitAction_triggered();
}

void lmcMainWindow::updateOverview(void) {
  if(!overviewLabel)
    return;
  int users = 0;
  for(int i = 0; i < ui.tvUserList->topLevelItemCount(); i++)
    users += ui.tvUserList->topLevelItem(i)->childCount();
  QString line = !bConnected ? tr("Not connected to the network")
                             : (users == 0 ? tr("No one is online yet") : tr("%n person(s) online", "", users));
  if(GlobalHotkey::isSupported())
    line += QStringLiteral("<br/>") + tr("Tip: press Ctrl+Alt+S anywhere to take a screenshot").toHtmlEscaped();
  overviewLabel->setTextFormat(Qt::RichText);
  overviewLabel->setText(line);
}

//  The avatar sits at the start edge of the user card and the status button at the end edge, in either direction.
void lmcMainWindow::applyUserCardDirection(void) {
  QWidget* card = ui.btnAvatar->parentWidget();
  QHBoxLayout* row = card ? qobject_cast<QHBoxLayout*>(card->layout()) : nullptr;
  if(!row)
    return;
  const bool wantMirrored = (layoutDirection() == Qt::RightToLeft);
  if(wantMirrored == userCardMirrored)
    return;
  QList<QLayoutItem*> items;
  while(row->count())
    items.append(row->takeAt(0));
  for(int i = items.size() - 1; i >= 0; i--)
    row->addItem(items[i]);
  userCardMirrored = wantMirrored;
}

void lmcMainWindow::updateEmptyState(void) {
  updateOverview();
  if(!lblEmpty)
    return;
  int users = 0;
  for(int i = 0; i < ui.tvUserList->topLevelItemCount(); i++)
    users += ui.tvUserList->topLevelItem(i)->childCount();
  lblEmpty->setVisible(users == 0);
  ui.tvUserList->setVisible(users != 0);
  if(txtSearch)
    txtSearch->setVisible(users != 0);
}

void lmcMainWindow::applySearchFilter(const QString& text) {
  const QString needle = text.trimmed();
  for(int g = 0; g < ui.tvUserList->topLevelItemCount(); g++) {
    QTreeWidgetItem* group = ui.tvUserList->topLevelItem(g);
    int shown = 0;
    for(int u = 0; u < group->childCount(); u++) {
      QTreeWidgetItem* item = group->child(u);
      const bool match = needle.isEmpty() || ArabicText::contains(item->text(0), needle) ||
                         ArabicText::contains(item->data(0, SubtextRole).toString(), needle);
      item->setHidden(!match);
      if(match)
        ++shown;
    }
    group->setHidden(!needle.isEmpty() && shown == 0);
  }
}

void lmcMainWindow::createMainMenu(void) {
  pMainMenu = new QMenuBar(this);
  pFileMenu = pMainMenu->addMenu("&Messenger");
  chatRoomAction = ActionHelper::createAction(pFileMenu, "&New Chat Room", this,
                                              &lmcMainWindow::chatRoomAction_triggered, QIcon(),
                                              QKeySequence::New);
  publicChatAction = ActionHelper::createAction(pFileMenu, "&Public Chat", this,
                                                &lmcMainWindow::publicChatAction_triggered,
                                                QIcon(QPixmap(IDR_CHATROOM, "PNG")));
  pFileMenu->addSeparator();
  refreshAction = ActionHelper::createAction(pFileMenu, "&Refresh contacts list", this,
                                             &lmcMainWindow::refreshAction_triggered,
                                             QIcon(QPixmap(IDR_REFRESH, "PNG")), QKeySequence::Refresh);
  pFileMenu->addSeparator();
  exitAction = ActionHelper::createAction(pFileMenu, "E&xit", this, &lmcMainWindow::trayExitAction_triggered,
                                          QIcon(QPixmap(IDR_CLOSE, "PNG")));
  pToolsMenu = pMainMenu->addMenu("&Tools");
  historyAction = ActionHelper::createAction(pToolsMenu, "&History", this,
                                             &lmcMainWindow::trayHistoryAction_triggered,
                                             QIcon(QPixmap(IDR_HISTORY, "PNG")),
                                             QKeySequence(Qt::CTRL | Qt::Key_H));
  transferAction = ActionHelper::createAction(pToolsMenu, "File &Transfers", this,
                                              &lmcMainWindow::trayFileAction_triggered,
                                              QIcon(QPixmap(IDR_TRANSFER, "PNG")),
                                              QKeySequence(Qt::CTRL | Qt::Key_J));
  appLockAction = ActionHelper::createAction(pToolsMenu, "App &Lock...", this, &lmcMainWindow::appLockAction_triggered);
  createTextSizeMenu();
  backupAction = ActionHelper::createAction(pToolsMenu, "&Back up my data...", this, &lmcMainWindow::backupAction_triggered);
  restoreAction = ActionHelper::createAction(pToolsMenu, "&Restore from backup...", this, &lmcMainWindow::restoreAction_triggered);
  pToolsMenu->addSeparator();
  settingsAction = ActionHelper::createAction(pToolsMenu, "&Preferences", this,
                                              &lmcMainWindow::traySettingsAction_triggered,
                                              QIcon(QPixmap(IDR_TOOLS, "PNG")), QKeySequence::Preferences);
  pHelpMenu = pMainMenu->addMenu("&Help");
  helpAction = ActionHelper::createAction(pHelpMenu, "&Help", this, &lmcMainWindow::helpAction_triggered,
                                          QIcon(QPixmap(IDR_QUESTION, "PNG")), QKeySequence::HelpContents);
  pHelpMenu->addSeparator();
  updateAction = ActionHelper::createAction(pHelpMenu, "Check for &Updates", this,
                                            &lmcMainWindow::updateAction_triggered);
  findDeviceAction = ActionHelper::createAction(pHelpMenu, "&Find a Device...", this,
                                                &lmcMainWindow::findDeviceAction_triggered);
  diagnosticsAction = ActionHelper::createAction(pHelpMenu, "Save &Diagnostics Report...", this,
                                                 &lmcMainWindow::diagnosticsAction_triggered);
  aboutAction = ActionHelper::createAction(pHelpMenu, "&About", this, &lmcMainWindow::trayAboutAction_triggered,
                                           QIcon(QPixmap(IDR_INFO, "PNG")));

  layout()->setMenuBar(pMainMenu);
}

void lmcMainWindow::createTrayMenu(void) {
  pTrayMenu = new QMenu(this);

  QString text = "&Show %1";
  trayShowAction = ActionHelper::createAction(pTrayMenu, text.arg(lmcStrings::appName()), this,
                                              &lmcMainWindow::trayShowAction_triggered,
                                              QIcon(QPixmap(IDR_MESSENGER, "PNG")));
  pTrayMenu->addSeparator();
  trayStatusAction = pTrayMenu->addMenu(pStatusMenu);
  trayStatusAction->setText("&Change Status");
  pTrayMenu->addSeparator();
  trayHistoryAction = ActionHelper::createAction(pTrayMenu, "&History", this,
                                                 &lmcMainWindow::trayHistoryAction_triggered,
                                                 QIcon(QPixmap(IDR_HISTORY, "PNG")));
  trayTransferAction = ActionHelper::createAction(pTrayMenu, "File &Transfers", this,
                                                  &lmcMainWindow::trayFileAction_triggered,
                                                  QIcon(QPixmap(IDR_TRANSFER, "PNG")));
  pTrayMenu->addSeparator();
  traySettingsAction = ActionHelper::createAction(pTrayMenu, "&Preferences", this,
                                                  &lmcMainWindow::traySettingsAction_triggered,
                                                  QIcon(QPixmap(IDR_TOOLS, "PNG")));
  trayAboutAction = ActionHelper::createAction(pTrayMenu, "&About", this,
                                               &lmcMainWindow::trayAboutAction_triggered,
                                               QIcon(QPixmap(IDR_INFO, "PNG")));
  pTrayMenu->addSeparator();
  trayExitAction = ActionHelper::createAction(pTrayMenu, "E&xit", this, &lmcMainWindow::trayExitAction_triggered,
                                              QIcon(QPixmap(IDR_CLOSE, "PNG")));

  pTrayMenu->setDefaultAction(trayShowAction);
}

void lmcMainWindow::createTrayIcon(void) {
  pTrayIcon = new QSystemTrayIcon(this);
  pTrayIcon->setIcon(QIcon(IDR_APPICON));
  pTrayIcon->setContextMenu(pTrayMenu);

  connect(pTrayIcon, &QSystemTrayIcon::activated,
          this, &lmcMainWindow::trayIcon_activated);
  connect(pTrayIcon, &QSystemTrayIcon::messageClicked, this, &lmcMainWindow::trayMessage_clicked);
}

void lmcMainWindow::createStatusMenu(void) {
  pStatusMenu = new QMenu(this);
  statusGroup = new QActionGroup(this);
  connect(statusGroup, &QActionGroup::triggered, this, &lmcMainWindow::statusAction_triggered);

  for(int index = 0; index < ST_COUNT; index++) {
    QAction* pAction = new QAction(QIcon(QPixmap(statusPic[index], "PNG")), lmcStrings::statusDesc()[index], this);
    pAction->setData(statusCode[index]);
    pAction->setCheckable(true);
    statusGroup->addAction(pAction);
    pStatusMenu->addAction(pAction);
  }

  btnStatus->setMenu(pStatusMenu);
}

void lmcMainWindow::createAvatarMenu(void) {
  pAvatarMenu = new QMenu(this);

  lmcImagePickerAction* pAction = new lmcImagePickerAction(this, avtPic, AVT_COUNT, 48, 4, &nAvatar);
  connect(pAction, &QAction::triggered, this, &lmcMainWindow::avatarAction_triggered);
  pAvatarMenu->addAction(pAction);
  pAvatarMenu->addSeparator();
  avatarBrowseAction = ActionHelper::createAction(pAvatarMenu, "&Select picture...", this,
                                                  &lmcMainWindow::avatarBrowseAction_triggered);

  ui.btnAvatar->setMenu(pAvatarMenu);
}

void lmcMainWindow::createGroupMenu(void) {
  pGroupMenu = new QMenu(this);

  groupAddAction = ActionHelper::createAction(pGroupMenu, "Add &New Group", this,
                                              &lmcMainWindow::groupAddAction_triggered);
  pGroupMenu->addSeparator();
  groupRenameAction = ActionHelper::createAction(pGroupMenu, "&Rename This Group", this,
                                                 &lmcMainWindow::groupRenameAction_triggered);
  groupDeleteAction = ActionHelper::createAction(pGroupMenu, "&Delete This Group", this,
                                                 &lmcMainWindow::groupDeleteAction_triggered);
}

void lmcMainWindow::createUserMenu(void) {
  pUserMenu = new QMenu(this);

  userChatAction = ActionHelper::createAction(pUserMenu, "&Conversation", this,
                                              &lmcMainWindow::userConversationAction_triggered);
  userFileAction = ActionHelper::createAction(pUserMenu, "Send &File", this,
                                              &lmcMainWindow::userFileAction_triggered);
  userFolderAction = ActionHelper::createAction(pUserMenu, "Send a Fol&der", this,
                                                &lmcMainWindow::userFolderAction_triggered);
  pUserMenu->addSeparator();
  userBroadcastAction = ActionHelper::createAction(pUserMenu, "Send &Broadcast Message", this,
                                                   &lmcMainWindow::userBroadcastAction_triggered);
  pUserMenu->addSeparator();
  userInfoAction = ActionHelper::createAction(pUserMenu, "Get &Information", this,
                                              &lmcMainWindow::userInfoAction_triggered);
}

void lmcMainWindow::createToolBar(void) {
  QToolBar* pStatusBar = new QToolBar(ui.frame);
  ui.statusLayout->insertWidget(0, pStatusBar);
  QAction* pStatusAction = pStatusBar->addAction("");
  btnStatus = qobject_cast<QToolButton*>(pStatusBar->widgetForAction(pStatusAction));

  QToolBar* pToolBar = new QToolBar(ui.wgtToolBar);
  pToolBar->setIconSize(QSize(24, 24));
  pToolBar->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  ui.toolBarLayout->addWidget(pToolBar);

  pToolBar->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
  toolChatAction = ActionHelper::createAction(pToolBar, "&Conversation", this,
                                              &lmcMainWindow::userConversationAction_triggered,
                                              QIcon(QPixmap(IDR_TOOLCHAT, "PNG")));
  toolChatAction->setIconText(tr("Chat"));
  toolChatAction->setEnabled(false);
  toolFileAction = ActionHelper::createAction(pToolBar, "Send &File", this,
                                              &lmcMainWindow::userFileAction_triggered,
                                              QIcon(QPixmap(IDR_TOOLFILE, "PNG")));
  toolFileAction->setIconText(tr("Files"));
  toolFileAction->setEnabled(false);
  toolBroadcastAction = ActionHelper::createAction(pToolBar, "Send &Broadcast Message", this,
                                                   &lmcMainWindow::userBroadcastAction_triggered,
                                                   QIcon(QPixmap(IDR_TOOLBROADCAST, "PNG")));
  toolBroadcastAction->setIconText(tr("Broadcast"));
  toolChatRoomAction = ActionHelper::createAction(pToolBar, "&New Chat Room", this,
                                                  &lmcMainWindow::chatRoomAction_triggered,
                                                  QIcon(QPixmap(IDR_TOOLROOM, "PNG")));
  toolChatRoomAction->setIconText(tr("New room"));
  toolPublicChatAction = ActionHelper::createAction(pToolBar, "&Public Chat", this,
                                                    &lmcMainWindow::publicChatAction_triggered,
                                                    QIcon(QPixmap(IDR_TOOLPUBLIC, "PNG")));
  toolPublicChatAction->setIconText(tr("Public"));

  //	QToolBar buttons do not take Tab focus by default, so enable it explicitly.
  QToolButton* btnChat = qobject_cast<QToolButton*>(pToolBar->widgetForAction(toolChatAction));
  QToolButton* btnFile = qobject_cast<QToolButton*>(pToolBar->widgetForAction(toolFileAction));
  QToolButton* btnBroadcast = qobject_cast<QToolButton*>(pToolBar->widgetForAction(toolBroadcastAction));
  QToolButton* btnChatRoom = qobject_cast<QToolButton*>(pToolBar->widgetForAction(toolChatRoomAction));
  QToolButton* btnPublicChat = qobject_cast<QToolButton*>(pToolBar->widgetForAction(toolPublicChatAction));
  Q_ASSERT(btnStatus && btnChat && btnFile && btnBroadcast && btnChatRoom && btnPublicChat);
  //  Broadcast and new room are on the navigation rail: no duplicates in the bottom bar.
  toolBroadcastAction->setVisible(false);
  toolChatRoomAction->setVisible(false);
  // Equal-width tabs that share the bar; nothing is pushed into the overflow menu.
  for(QToolButton* b : {btnChat, btnFile, btnBroadcast, btnChatRoom, btnPublicChat}) {
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
  }
  btnStatus->setPopupMode(QToolButton::InstantPopup);
  btnStatus->setFocusPolicy(Qt::StrongFocus);
  btnChat->setFocusPolicy(Qt::StrongFocus);
  btnFile->setFocusPolicy(Qt::StrongFocus);
  btnBroadcast->setFocusPolicy(Qt::StrongFocus);
  btnChatRoom->setFocusPolicy(Qt::StrongFocus);
  btnPublicChat->setFocusPolicy(Qt::StrongFocus);
  QWidget::setTabOrder(ui.tvUserList, btnStatus);
  QWidget::setTabOrder(btnStatus, ui.txtNote);
  QWidget::setTabOrder(ui.txtNote, btnChat);
  QWidget::setTabOrder(btnChat, btnFile);
  QWidget::setTabOrder(btnFile, btnBroadcast);
  QWidget::setTabOrder(btnBroadcast, btnChatRoom);
  QWidget::setTabOrder(btnChatRoom, btnPublicChat);
}

void lmcMainWindow::setUIText(void) {
  if(chatHint)
    chatHint->setText(tr("Select a person from the list to start chatting"));
  ui.retranslateUi(this);

  setWindowTitle(lmcStrings::appName());

  pFileMenu->setTitle(tr("&Messenger"));
  chatRoomAction->setText(tr("&New Chat Room"));
  publicChatAction->setText(tr("&Public Chat"));
  refreshAction->setText(tr("&Refresh Contacts List"));
  exitAction->setText(tr("E&xit"));
  pToolsMenu->setTitle(tr("&Tools"));
  historyAction->setText(tr("&History"));
  transferAction->setText(tr("File &Transfers"));
  settingsAction->setText(tr("&Preferences"));
  appLockAction->setText(tr("App &Lock..."));
  backupAction->setText(tr("&Back up my data..."));
  restoreAction->setText(tr("&Restore from backup..."));
  if(textSizeMenu)
    textSizeMenu->setTitle(tr("&Text size"));
  pHelpMenu->setTitle(tr("&Help"));
  helpAction->setText(tr("&Help"));
  updateAction->setText(tr("Check for &Updates..."));
  aboutAction->setText(tr("&About"));
  diagnosticsAction->setText(tr("Save Diagnostics Report..."));
  findDeviceAction->setText(tr("Find a Device..."));
  QString text = tr("&Show %1");
  trayShowAction->setText(text.arg(lmcStrings::appName()));
  trayStatusAction->setText(tr("&Change Status"));
  trayHistoryAction->setText(tr("&History"));
  trayTransferAction->setText(tr("File &Transfers"));
  traySettingsAction->setText(tr("&Preferences"));
  trayAboutAction->setText(tr("&About"));
  trayExitAction->setText(tr("E&xit"));
  groupAddAction->setText(tr("Add &New Group"));
  groupRenameAction->setText(tr("&Rename This Group"));
  groupDeleteAction->setText(tr("&Delete This Group"));
  userChatAction->setText(tr("&Conversation"));
  userBroadcastAction->setText(tr("Send &Broadcast Message"));
  userFileAction->setText(tr("Send &File"));
  userFolderAction->setText(tr("Send Fol&der"));
  userInfoAction->setText(tr("Get &Information"));
  avatarBrowseAction->setText(tr("&Browse for more pictures..."));
  toolChatAction->setText(tr("&Conversation"));
  toolFileAction->setText(tr("Send &File"));
  toolBroadcastAction->setText(tr("Send &Broadcast Message"));
  toolChatRoomAction->setText(tr("&New Chat Room"));
  toolPublicChatAction->setText(tr("&Public Chat"));

  for(int index = 0; index < statusGroup->actions().count(); index++)
    statusGroup->actions()[index]->setText(lmcStrings::statusDesc()[index]);

  ui.lblUserName->setText(pLocalUser->name); // in case of retranslation
  if(statusGroup->checkedAction())
    ui.lblStatus->setText(statusGroup->checkedAction()->text());

  for(int index = 0; index < ui.tvUserList->topLevelItemCount(); index++) {
    QTreeWidgetItem* item = ui.tvUserList->topLevelItem(index);
    for(int childIndex = 0; childIndex < item->childCount(); childIndex++) {
      QTreeWidgetItem* childItem = item->child(childIndex);
      int statusIndex = childItem->data(0, StatusRole).toInt();
      childItem->setToolTip(0, lmcStrings::statusDesc()[statusIndex]);
    }
  }

  setTrayTooltip();
}

void lmcMainWindow::showMinimizeMessage(void) {
  if(showMinimizeMsg) {
    QString msg = tr("%1 will continue to run in the background. Activate this icon to restore the application window.");
    showTrayMessage(TM_Minimize, msg.arg(lmcStrings::appName()));
    showMinimizeMsg = false;
  }
}

void lmcMainWindow::initGroups(QList<Group>* pGroupList) {
  for(int index = 0; index < pGroupList->count(); index++) {
    lmcUserTreeWidgetGroupItem* pItem = new lmcUserTreeWidgetGroupItem();
    pItem->setData(0, IdRole, pGroupList->value(index).id);
    pItem->setData(0, TypeRole, "Group");
    pItem->setText(0, pGroupList->value(index).name);
    pItem->setSizeHint(0, QSize(0, 22));
    ui.tvUserList->addTopLevelItem(pItem);
  }

  ui.tvUserList->expandAll();
  // size will be either number of items in group expansion list or number of top level items in
  // treeview control, whichever is less. This is to  eliminate arary out of bounds error.
  int size = qMin(pSettings->beginReadArray(IDS_GROUPEXPHDR), ui.tvUserList->topLevelItemCount());
  for(int index = 0; index < size; index++) {
    pSettings->setArrayIndex(index);
    ui.tvUserList->topLevelItem(index)->setExpanded(pSettings->value(IDS_GROUP).toBool());
  }
  pSettings->endArray();
}

void lmcMainWindow::updateStatusImage(QTreeWidgetItem* pItem, QString* lpszStatus) {
  int index = Helper::statusIndexFromCode(*lpszStatus);
  if(index != -1)
    pItem->setIcon(0, QIcon(QPixmap(statusPic[index], "PNG")));
}

void lmcMainWindow::setAvatar(QString fileName) {
  //	create cache folder if it does not exist
  QDir cacheDir(StdLocation::cacheDir());
  if(!cacheDir.exists())
    cacheDir.mkdir(cacheDir.absolutePath());
  QString filePath = StdLocation::avatarFile();

  //	Save the image as a file in the data folder
  QPixmap avatar;
  bool loadFromStdPath = false;
  if(!fileName.isEmpty()) {
    //	save a backup of the image in the cache folder
    avatar = QPixmap(fileName);
    nAvatar = -1;
  } else {
    //	nAvatar = -1 means custom avatar is set, otherwise load from resource
    if(nAvatar < 0) {
      //	load avatar from image file if file exists, else load default
      if(QFile::exists(filePath)) {
        avatar = QPixmap(filePath);
        loadFromStdPath = true;
      } else
        avatar = QPixmap(AVT_DEFAULT);
    } else
      avatar = QPixmap(avtPic[nAvatar]);
  }

  if(!loadFromStdPath) {
    avatar = avatar.scaled(QSize(AVT_WIDTH, AVT_HEIGHT), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    avatar.save(filePath);
  }

  ui.btnAvatar->setIcon(QIcon(QPixmap(filePath, "PNG")));
  pLocalUser->avatar = nAvatar;
  sendAvatar(NULL);
}

QTreeWidgetItem* lmcMainWindow::getUserItem(QString* lpszUserId) {
  for(int topIndex = 0; topIndex < ui.tvUserList->topLevelItemCount(); topIndex++) {
    for(int index = 0; index < ui.tvUserList->topLevelItem(topIndex)->childCount(); index++) {
      QTreeWidgetItem* pItem = ui.tvUserList->topLevelItem(topIndex)->child(index);
      if(pItem->data(0, IdRole).toString().compare(*lpszUserId) == 0)
        return pItem;
    }
  }

  return NULL;
}

QTreeWidgetItem* lmcMainWindow::getGroupItem(QString* lpszGroupId) {
  for(int topIndex = 0; topIndex < ui.tvUserList->topLevelItemCount(); topIndex++) {
    QTreeWidgetItem* pItem = ui.tvUserList->topLevelItem(topIndex);
    if(pItem->data(0, IdRole).toString().compare(*lpszGroupId) == 0)
      return pItem;
  }

  return NULL;
}

QTreeWidgetItem* lmcMainWindow::getGroupItemByName(QString* lpszGroupName) {
  for(int topIndex = 0; topIndex < ui.tvUserList->topLevelItemCount(); topIndex++) {
    QTreeWidgetItem* pItem = ui.tvUserList->topLevelItem(topIndex);
    if(pItem->data(0, Qt::DisplayRole).toString().compare(*lpszGroupName) == 0)
      return pItem;
  }

  return NULL;
}

void lmcMainWindow::sendMessage(MessageType type, QString* lpszUserId, QString* lpszMessage) {
  XmlMessage xmlMessage;

  switch(type) {
  case MT_Status:
    xmlMessage.addData(XN_STATUS, *lpszMessage);
    break;
  case MT_Note:
    xmlMessage.addData(XN_NOTE, *lpszMessage);
    break;
  case MT_Refresh:
    break;
  case MT_Group:
    xmlMessage.addData(XN_GROUP, *lpszMessage);
    break;
  case MT_File:
  case MT_Folder:
    xmlMessage.addData(XN_FILETYPE, FileTypeNames[FT_Normal]);
    xmlMessage.addData(XN_FILEOP, FileOpNames[FO_Request]);
    xmlMessage.addData(XN_FILEPATH, *lpszMessage);
    break;
  case MT_Avatar:
    xmlMessage.addData(XN_FILETYPE, FileTypeNames[FT_Avatar]);
    xmlMessage.addData(XN_FILEOP, FileOpNames[FO_Request]);
    xmlMessage.addData(XN_FILEPATH, *lpszMessage);
    break;
  case MT_Query:
    xmlMessage.addData(XN_QUERYOP, QueryOpNames[QO_Get]);
    break;
  default:
    break;
  }

  sendMessage(type, lpszUserId, &xmlMessage);
}

void lmcMainWindow::sendAvatar(QString* lpszUserId) {
  QString filePath = StdLocation::avatarFile();
  if(!QFile::exists(filePath))
    return;

  sendMessage(MT_Avatar, lpszUserId, &filePath);
}

void lmcMainWindow::setUserAvatar(QString* lpszUserId, QString* lpszFilePath) {
  QTreeWidgetItem* pUserItem = getUserItem(lpszUserId);
  if(!pUserItem)
    return;

  QPixmap avatar;
  if(!lpszFilePath || !QFile::exists(*lpszFilePath))
    avatar.load(AVT_DEFAULT);
  else
    avatar.load(*lpszFilePath);
  avatar = avatar.scaled(QSize(32, 32), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
  pUserItem->setData(0, AvatarRole, QIcon(avatar));
}

void lmcMainWindow::processTrayIconTrigger(void) {
  // If system tray minimize is disabled, restore() will be called every time.
  // Otherwise, window is restored or minimized
  if(!allowSysTrayMinimize || isHidden() || isMinimized())
    restore();
  else
    minimize();
}

void lmcMainWindow::setTrayTooltip(void) {
  if(bConnected)
    pTrayIcon->setToolTip(lmcStrings::appName());
  else {
    QString msg = tr("%1 - Not Connected");
    pTrayIcon->setToolTip(msg.arg(lmcStrings::appName()));
  }
}
