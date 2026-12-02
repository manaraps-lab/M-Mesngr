// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2010 - 2012 Qualia Digital Solutions.
// Copyright (c) 2026 LAN Messenger.
#include "core/arabictext.h"
#include "historywindow.h"
#include "historytreewidget.h"
#include <QGuiApplication>
#include <QLocale>
#include <QScreen>
#include <QTreeWidgetItem>
#include <QKeyEvent>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QFileDialog>
#include <QMessageBox>
#include <QTextStream>
#include <QFile>
#include <QRegularExpression>
#include <QStringConverter>
#include <QDateTime>
#include "core/lmccategories.h"
#include "core/definitions.h"
#include "core/settings.h"
#include "gui/chat/chathelper.h"
#include "gui/chat/chatmessageview.h"
#include "messaging/xmlmessage.h"
#include "storage/historystore.h"

lmcHistoryWindow::lmcHistoryWindow(QWidget* parent, Qt::WindowFlags flags)
    : QWidget(parent, flags) {
  ui.setupUi(this);

  //	Destroy the window when it closes
  setAttribute(Qt::WA_DeleteOnClose, true);

  pMessageLog = new ChatMessageView(ui.fraMessageLog);
  ui.logLayout->addWidget(pMessageLog);

  //  MANARA card list: search box on top, no table header, two-line rows.
  {
    QWidget* left = new QWidget(this);
    left->setObjectName("historyListPane");
    QVBoxLayout* lv = new QVBoxLayout(left);
    lv->setContentsMargins(8, 8, 8, 8);
    lv->setSpacing(8);
    txtSearch = new QLineEdit(left);
    txtSearch->setObjectName("txtHistorySearch");
    txtSearch->setClearButtonEnabled(true);
    lv->addWidget(txtSearch);
    ui.tvMsgList->setObjectName("historyList");
    ui.tvMsgList->setHeaderHidden(true);
    ui.tvMsgList->setColumnHidden(1, true);
    ui.tvMsgList->setAlternatingRowColors(false);
    ui.tvMsgList->setRootIsDecorated(false);
    ui.tvMsgList->setFrameShape(QFrame::NoFrame);
    ui.tvMsgList->setUniformRowHeights(true);
    lv->addWidget(ui.tvMsgList, 1);
    ui.splitter->insertWidget(0, left);
    connect(txtSearch, &QLineEdit::textChanged, this, &lmcHistoryWindow::applyFilter);

    btnExport = new QPushButton(this);
    btnExport->setObjectName("btnHistoryExport");
    ui.horizontalLayout->insertWidget(1, btnExport);
    connect(btnExport, &QAbstractButton::clicked, this, &lmcHistoryWindow::btnExport_clicked);
  }

  //	List takes ~1/3, log the rest; style/DPI agnostic.
  ui.splitter->setStretchFactor(0, 1);
  ui.splitter->setStretchFactor(1, 2);
  QRect scr = QGuiApplication::primaryScreen()->geometry();
  move(scr.center() - rect().center());

  connect(ui.tvMsgList, &QTreeWidget::currentItemChanged,
          this, &lmcHistoryWindow::tvMsgList_currentItemChanged);
  connect(ui.btnClearHistory, &QAbstractButton::clicked, this, &lmcHistoryWindow::btnClearHistory_clicked);
  connect(HistoryStore::instance(), &HistoryStore::sessionsChanged, this,
          &lmcHistoryWindow::updateList);

  ui.tvMsgList->installEventFilter(this);
  pMessageLog->installEventFilter(this);
  ui.btnClearHistory->installEventFilter(this);
  ui.btnClose->installEventFilter(this);
}

lmcHistoryWindow::~lmcHistoryWindow() {
  qCDebug(lmcUi(), "History window destroyed");
}

void lmcHistoryWindow::init(void) {
  setWindowIcon(QIcon(IDR_APPICON));

  pMessageLog->setAutoScroll(false);

  pSettings = new lmcSettings();
  //  Single chat view shares the saved theme and appearance mode.
  pMessageLog->setThemeName(pSettings->value(IDS_THEME, IDS_THEME_VAL).toString());
  pMessageLog->setAppearanceMode(
    pSettings->value(IDS_APPEARANCE_MODE, IDS_APPEARANCE_MODE_VAL).toString());
  //  Structured history keys own rows on this sentinel (right side).
  pMessageLog->localId = ChatMessageView::historyLocalId();
  pMessageLog->initChat();
  restoreGeometry(pSettings->value(IDS_WINDOWHISTORY).toByteArray());
  //	Forget pre-native handleWidth from saved state; follow the style.
  ui.splitter->setHandleWidth(-1);
  {
    //  Fixed, never collapsed: old saved splitter states could hide the log.
    ui.fraMessageLog->setVisible(true);
    ui.splitter->setChildrenCollapsible(false);
    ui.splitter->setSizes(QList<int>() << 260 << 440);
  }
  setUIText();

  displayList();
}

void lmcHistoryWindow::updateList(void) {
  displayList();
}

void lmcHistoryWindow::stop(void) {
  pSettings->setValue(IDS_WINDOWHISTORY, saveGeometry());
  pSettings->setValue(IDS_SPLITTERHISTORY, ui.splitter->saveState());
}

void lmcHistoryWindow::settingsChanged(void) {
  //  Legacy window ignored settings; theme and appearance mode are live
  //  (flags keep view defaults, as before).
  QString themeName = pSettings->value(IDS_THEME, IDS_THEME_VAL).toString();
  if(themeName.compare(pMessageLog->themeNameString()) != 0)
    pMessageLog->setThemeName(themeName);
  QString appearanceMode =
    pSettings->value(IDS_APPEARANCE_MODE, IDS_APPEARANCE_MODE_VAL).toString();
  if(appearanceMode.compare(pMessageLog->appearanceModeString()) != 0)
    pMessageLog->setAppearanceMode(appearanceMode);
}

bool lmcHistoryWindow::eventFilter(QObject* pObject, QEvent* pEvent) {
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

void lmcHistoryWindow::changeEvent(QEvent* pEvent) {
  switch(pEvent->type()) {
  case QEvent::LanguageChange:
    setUIText();
    break;
  default:
    break;
  }

  QWidget::changeEvent(pEvent);
}

void lmcHistoryWindow::tvMsgList_currentItemChanged(QTreeWidgetItem* current, QTreeWidgetItem* previous) {
  Q_UNUSED(previous);

  if(current) {
    qint64 sessionId = current->data(0, DataRole).toLongLong();
    QList<StoredMessage> rows = HistoryStore::instance()->messagesForSession(sessionId);
    QDateTime closedAt;
    for(const SessionInfo& s : msgList) {
      if(s.id == sessionId) {
        closedAt = s.closedAt;
        break;
      }
    }
    pMessageLog->initChat();
    for(const StoredMessage& row : rows) {
      MessageType type = restoredHistoryType(row.messageType);
      XmlMessage xml;
      qint64 ts = row.createdAt > 0 ? row.createdAt
                                    : (closedAt.isValid() ? closedAt.toMSecsSinceEpoch() : 0);
      xml.addHeader(XN_TIME, QString::number(ts));
      xml.addData(historyDataKey(type), row.body);
      QString userId = row.isOwn ? pMessageLog->localId
                                 : (!row.senderId.isEmpty() ? row.senderId : row.senderName);
      QString name = row.senderName;
      pMessageLog->appendMessageLog(type, &userId, &name, &xml);
    }
  }
}

void lmcHistoryWindow::btnClearHistory_clicked(void) {
  // Success arrives via sessionsChanged; no explicit displayList() (masks store failure).
  if(!HistoryStore::instance()->clearSessions())
    qCWarning(lmcUi(), "History window: clearSessions failed");
}

void lmcHistoryWindow::setUIText(void) {
  ui.retranslateUi(this);

  setWindowTitle(tr("Message History"));
  if(txtSearch)
    txtSearch->setPlaceholderText(tr("Search conversations..."));
  if(btnExport)
    btnExport->setText(tr("Export conversation"));
}

void lmcHistoryWindow::applyFilter(void) {
  const QString q = txtSearch->text().trimmed();
  QTreeWidgetItem* firstVisible = nullptr;
  for(int i = 0; i < ui.tvMsgList->topLevelItemCount(); i++) {
    QTreeWidgetItem* it = ui.tvMsgList->topLevelItem(i);
    bool match = q.isEmpty() || ArabicText::contains(it->data(0, Qt::UserRole + 50).toString(), q);
    if(!match && q.length() >= 2) {
      const qint64 sid = it->data(0, DataRole).toLongLong();
      const QList<StoredMessage> rows = HistoryStore::instance()->messagesForSession(sid);
      for(const StoredMessage& r : rows) {
        if(ArabicText::contains(r.body, q)) {
          match = true;
          break;
        }
      }
    }
    it->setHidden(!match);
    if(match && !firstVisible)
      firstVisible = it;
  }
  if(firstVisible && (!ui.tvMsgList->currentItem() || ui.tvMsgList->currentItem()->isHidden()))
    ui.tvMsgList->setCurrentItem(firstVisible);
}

void lmcHistoryWindow::btnExport_clicked(void) {
  QTreeWidgetItem* cur = ui.tvMsgList->currentItem();
  if(!cur)
    return;
  QString base = cur->data(0, Qt::UserRole + 50).toString();
  base.replace(QRegularExpression("[\\\\/:*?\"<>|]"), "_");
  const QString path = QFileDialog::getSaveFileName(this, tr("Export conversation"),
                                                    base + ".txt", tr("Text files (*.txt)"));
  if(path.isEmpty())
    return;
  QFile f(path);
  if(!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
    QMessageBox::warning(this, windowTitle(), tr("The file could not be written."));
    return;
  }
  QTextStream out(&f);
  out.setEncoding(QStringConverter::Utf8);
  out.setGenerateByteOrderMark(true);
  const qint64 sid = cur->data(0, DataRole).toLongLong();
  const QList<StoredMessage> rows = HistoryStore::instance()->messagesForSession(sid);
  for(const StoredMessage& r : rows) {
    const QString when = r.createdAt > 0 ? QDateTime::fromMSecsSinceEpoch(r.createdAt).toString("yyyy-MM-dd hh:mm") : QString();
    out << "[" << when << "] " << r.senderName << ": " << r.body << "\n";
  }
}

void lmcHistoryWindow::displayList(void) {
  qint64 selectedId = 0;
  if(ui.tvMsgList->currentItem())
    selectedId = ui.tvMsgList->currentItem()->data(0, DataRole).toLongLong();
  pMessageLog->initChat();
  ui.tvMsgList->clear();
  msgList.clear();

  msgList = HistoryStore::instance()->listSessions();

  QTreeWidgetItem* toSelect = nullptr;
  for(int index = 0; index < msgList.count(); index++) {
    lmcHistoryTreeWidgetItem* pItem = new lmcHistoryTreeWidgetItem();
    pItem->setText(0, msgList[index].name + "\n" +
                         QLocale::system().toString(msgList[index].closedAt, QLocale::ShortFormat));
    pItem->setData(0, Qt::UserRole + 50, msgList[index].name);
    pItem->setText(1, QLocale::system().toString(msgList[index].closedAt, QLocale::ShortFormat));
    pItem->setData(0, DataRole, msgList[index].id);
    pItem->setData(1, DataRole, msgList[index].closedAt);
    pItem->setSizeHint(0, QSize(0, 54));
    ui.tvMsgList->addTopLevelItem(pItem);
    if(msgList[index].id == selectedId)
      toSelect = pItem;
  }

  ui.tvMsgList->sortByColumn(1, Qt::DescendingOrder);

  if(txtSearch && !txtSearch->text().isEmpty())
    applyFilter();
  if(toSelect)
    ui.tvMsgList->setCurrentItem(toSelect);
  else if(ui.tvMsgList->topLevelItemCount() > 0)
    ui.tvMsgList->setCurrentItem(ui.tvMsgList->topLevelItem(0));
}
