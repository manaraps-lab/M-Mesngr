// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QWidget>
#include <QLineEdit>
#include <QLabel>
#include <QString>
#include <QList>
#include <QVariant>
#include <QSystemTrayIcon>
#include "ui_mainwindow.h"
#include "core/definitions.h"

struct User;
struct Group;
class XmlMessage;
class lmcSettings;
class lmcSoundPlayer;
class QMenuBar;
class QMenu;
class QAction;
class QActionGroup;
class QToolButton;
class QFrame;
class QPushButton;
class QTreeWidgetItem;
class QPoint;
class QRect;
class QEvent;
class QCloseEvent;
class QSplitter;
class QStackedWidget;
class QVBoxLayout;

class lmcMainWindow : public QWidget {
  Q_OBJECT

public:
  void setLink(const QString& userId, int netType, int quality, int rttMs);
  //  Single-window mode: one-to-one chats live in a pane next to the people list.
  bool isSingleWindow() const { return singleWindow; }
  void embedChat(QWidget* chat);
  void showEmbeddedChat(QWidget* chat);
  void showForChat();
  //  If no conversation is open yet, open this one so a new message is visible at once.
  void showChatIfIdle(QWidget* chat);
  //  Unread badges. incoming(): count it unless that chat is on screen and the window is active.
  void noteIncoming(const QString& userId, QWidget* chat, bool isFile);
  void clearUnread(const QString& userId);
  lmcMainWindow(QWidget* parent = 0, Qt::WindowFlags flags = Qt::WindowFlags());
  ~lmcMainWindow(void);

  void init(User* pLocalUser, QList<Group>* pGroupList, bool connected);
  void start(void);
  void show(void);
  void restore(void);
  void minimize(void);
  void stop(void);
  void setShuttingDown(bool shuttingDown);
  void addUser(User* pUser);
  void updateUser(User* pUser);
  void removeUser(QString* lpszUserId);
  void receiveMessage(MessageType type, QString* lpszUserId, XmlMessage* pMessage);
  void connectionStateChanged(bool connected);
  void settingsChanged(bool init = false);
  void showTrayMessage(TrayMessageType type, QString szMessage, QString szTitle = QString(), TrayMessageIcon icon = TMI_Info);
  QList<QTreeWidgetItem*> getContactsList(void);
  //  Balloon "New message from X" (no text, for privacy); clicking it opens that chat.
  void showMessageAlert(const QString& userId, const QString& name);

signals:
  void appExiting(void);
  void messageSent(MessageType type, QString* lpszUserId, XmlMessage* pMessage);
  void chatStarting(QString* lpszUserId);
  void chatRoomStarting(QString* lpszThreadId);
  void showTransfers(void);
  void showHistory(void);
  void showSettings(void);
  void deviceAddressAdded(const QString& address);
  void verifyIdentityRequested(const QString& userId);
  void appearanceToggled(void);
  void showHelp(QRect* pRect);
  void showUpdate(QRect* pRect);
  void showAbout(void);
  void showBroadcast(void);
  void showPublicChat(void);
  void groupUpdated(GroupOp op, QVariant value1, QVariant value2);

protected:
  bool eventFilter(QObject* pObject, QEvent* pEvent);
  void closeEvent(QCloseEvent* pEvent);
  void changeEvent(QEvent* pEvent);

private slots:
  void sendMessage(MessageType type, QString* lpszUserId, XmlMessage* pMessage);
  void trayShowAction_triggered(void);
  void trayHistoryAction_triggered(void);
  void trayFileAction_triggered(void);
  void traySettingsAction_triggered(void);
  void trayAboutAction_triggered(void);
  void trayExitAction_triggered(void);
  void statusAction_triggered(QAction* action);
  void avatarAction_triggered(void);
  void avatarBrowseAction_triggered(void);
  void helpAction_triggered(void);
  void homePageAction_triggered(void);
  void updateAction_triggered(void);
  void chatRoomAction_triggered(void);
  void publicChatAction_triggered(void);
  void refreshAction_triggered(void);
  void trayIcon_activated(QSystemTrayIcon::ActivationReason reason);
  void trayMessage_clicked(void);
  void tvUserList_itemActivated(QTreeWidgetItem* pItem, int column);
  void diagnosticsAction_triggered(void);
  void findDeviceAction_triggered(void);
  void appLockAction_triggered(void);
  void tvUserList_itemContextMenu(QTreeWidgetItem* pItem, QPoint& pos);
  void tvUserList_itemDragDropped(QTreeWidgetItem* pItem);
  void tvUserList_currentItemChanged(QTreeWidgetItem* pCurrent, QTreeWidgetItem* pPrevious);
  void groupAddAction_triggered(void);
  void groupRenameAction_triggered(void);
  void groupDeleteAction_triggered(void);
  void userConversationAction_triggered(void);
  void userBroadcastAction_triggered(void);
  void userFileAction_triggered(void);
  void userFolderAction_triggered(void);
  void userInfoAction_triggered(void);
  void txtNote_returnPressed(void);
  void txtNote_lostFocus(void);

private:
  void sendVoiceNote(const QString& userId);
  void screenshotHotkey_triggered(void);
  class GlobalHotkey* hotkey = nullptr;
  void createMainMenu(void);
  void createTrayMenu(void);
  void createTrayIcon(void);
  void createStatusMenu(void);
  void createAvatarMenu(void);
  void createGroupMenu(void);
  void createUserMenu(void);
  void createToolBar(void);
  void setUIText(void);
  void showMinimizeMessage(void);
  void initGroups(QList<Group>* pGroupList);
  void updateStatusImage(QTreeWidgetItem* pItem, QString* lpszStatus);
  void setAvatar(QString fileName = QString());
  QTreeWidgetItem* getUserItem(QString* lpszUserId);
  QTreeWidgetItem* getGroupItem(QString* lpszGroupId);
  QTreeWidgetItem* getGroupItemByName(QString* lpszGroupName);
  void sendMessage(MessageType type, QString* lpszUserId, QString* lpszMessage);
  void sendAvatar(QString* lpszUserId);
  void setUserAvatar(QString* lpszUserId, QString* lpszFilePath);
  void processTrayIconTrigger(void);
  void setTrayTooltip(void);

  Ui::MainWindow ui;
  bool singleWindow = true;
  QWidget* sidebar = nullptr;
  QVBoxLayout* sideBox = nullptr;
  QSplitter* splitter = nullptr;
  QStackedWidget* chatStack = nullptr;
  class NavRail* navRail = nullptr;
  class TitleBar* titleBar = nullptr;
  class WelcomePage* welcome = nullptr;
  class FramelessResizer* resizer = nullptr;
  QWidget* chatPlaceholder = nullptr;
  QLabel* chatHint = nullptr;
  QLabel* overviewLabel = nullptr;
  bool userCardMirrored = false;
  bool destroying = false;
  void applyUserCardDirection(void);
  void buildProfileCard(void);
  void positionStatusDot(void);
  QWidget* avatarHolder = nullptr;
  QWidget* emptyCard = nullptr;
  void createTextSizeMenu(void);
  void backupAction_triggered(void);
  void restoreAction_triggered(void);
  QMenu* textSizeMenu = nullptr;
  void updateOverview(void);
  void setUnread(const QString& userId, int count);
  int unreadOf(const QString& userId);
  lmcSettings* pSettings;
  QMenuBar* pMainMenu;
  QLineEdit* txtSearch = nullptr;
  QFrame* lblEmpty = nullptr;
  QLabel* emptyTitle = nullptr;
  QLabel* emptyText = nullptr;
  QPushButton* emptyButton = nullptr;
  void retranslateEmpty(void);
  void createBrandBar();
  void createSearchAndEmptyState();
  void updateEmptyState();
  void applySearchFilter(const QString& text);
  QSystemTrayIcon* pTrayIcon;
  QMenu* pFileMenu;
  QMenu* pToolsMenu;
  QMenu* pTrayMenu;
  QMenu* pHelpMenu;
  QMenu* pStatusMenu;
  QMenu* pAvatarMenu;
  QMenu* pGroupMenu;
  QMenu* pUserMenu;
  QToolButton* btnStatus;
  QAction* toolChatAction;
  QAction* toolFileAction;
  QAction* toolBroadcastAction;
  QAction* toolChatRoomAction;
  QAction* toolPublicChatAction;
  User* pLocalUser;
  bool bConnected;
  int nAvatar;
  bool showSysTray;
  bool showSysTrayMsg;
  bool showMinimizeMsg;
  bool minimizeHide;
  bool singleClickActivation;
  bool allowSysTrayMinimize;
  bool showAlert;
  bool noBusyAlert;
  bool noDNDAlert;
  bool statusToolTip;
  bool shuttingDown;
  lmcSoundPlayer* pSoundPlayer;
  TrayMessageType lastTrayMessageType;
  QString lastAlertPeer;
  QActionGroup* statusGroup;
  QAction* chatRoomAction;
  QAction* publicChatAction;
  QAction* refreshAction;
  QAction* exitAction;
  QAction* historyAction;
  QAction* transferAction;
  QAction* settingsAction;
  QAction* helpAction;
  QAction* updateAction;
  QAction* aboutAction;
  QAction* diagnosticsAction;
  QAction* findDeviceAction;
  QAction* appLockAction;
  QAction* backupAction = nullptr;
  QAction* restoreAction = nullptr;
  QAction* trayShowAction;
  QAction* trayStatusAction;
  QAction* trayHistoryAction;
  QAction* trayTransferAction;
  QAction* traySettingsAction;
  QAction* trayAboutAction;
  QAction* trayExitAction;
  QAction* groupAddAction;
  QAction* groupRenameAction;
  QAction* groupDeleteAction;
  QAction* userChatAction;
  QAction* userBroadcastAction;
  QAction* userFileAction;
  QAction* userFolderAction;
  QAction* userInfoAction;
  QAction* avatarBrowseAction;
  bool windowLoaded;
};
