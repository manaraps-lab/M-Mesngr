// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "wizard.h"

#include "ringprogress.h"

#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QProcess>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QStackedWidget>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>

using namespace SetupCore;

namespace {

const char* kStyle = R"(
QWidget#root { background: #FFFFFF; }
QLabel { color: #0B1F4D; font-size: 14px; }
QLabel#h1 { font-size: 26px; font-weight: 700; color: #0B1F4D; }
QLabel#muted { color: #5B6785; font-size: 13px; }
QLabel#note { color: #B45309; font-size: 12px; }
QLineEdit { border: 1px solid #C9D3E6; border-radius: 8px; padding: 9px 10px; font-size: 14px; background: #F8FAFF; color: #0B1F4D; }
QLineEdit:focus { border: 2px solid #1756BF; }
QCheckBox { color: #0B1F4D; font-size: 14px; spacing: 8px; padding: 3px 0; }
QPushButton { border-radius: 9px; padding: 10px 24px; font-size: 14px; font-weight: 600; }
QPushButton#primary { background: #F97316; color: #0B1F4D; border: none; }
QPushButton#primary:hover { background: #FB8B3B; }
QPushButton#primary:disabled { background: #F5D2B5; color: #7C86A3; }
QPushButton#secondary { background: #FFFFFF; color: #1756BF; border: 1px solid #C9D3E6; }
QPushButton#secondary:hover { background: #EEF3FD; }
QPushButton#lang { background: transparent; color: #FFFFFF; border: 1px solid rgba(255,255,255,0.45); padding: 5px 14px; font-size: 12px; }
QPushButton#lang:hover { background: rgba(255,255,255,0.15); }
)";

//  Navy-to-blue panel with soft circles; the logo and name sit on it.
class SidePanel : public QWidget {
public:
  explicit SidePanel(QWidget* parent) : QWidget(parent), logo(QStringLiteral(":/logo.png")) {}
protected:
  void paintEvent(QPaintEvent*) override {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    QLinearGradient g(0, 0, width() * 0.6, height());
    g.setColorAt(0, QColor(0x0B, 0x1F, 0x4D));
    g.setColorAt(1, QColor(0x17, 0x56, 0xBF));
    p.fillRect(rect(), g);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 16));
    p.drawEllipse(QPointF(width() * 0.9, height() * 0.88), width() * 0.6, width() * 0.6);
    p.setBrush(QColor(249, 115, 22, 40));
    p.drawEllipse(QPointF(width() * 0.05, height() * 0.1), width() * 0.3, width() * 0.3);
    if(!logo.isNull()) {
      const int s = 108;
      const QRect r((width() - s) / 2, 56, s, s);
      p.setBrush(QColor(255, 255, 255));
      p.drawEllipse(r.adjusted(-10, -10, 10, 10));
      p.drawPixmap(r, logo.scaled(s, s, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    }
  }
private:
  QPixmap logo;
};

QLabel* makeLabel(const QString& name = QString(), bool wrap = true) {
  QLabel* l = new QLabel;
  if(!name.isEmpty())
    l->setObjectName(name);
  l->setWordWrap(wrap);
  return l;
}

}  // namespace

Wizard::Wizard(bool uninstallMode, const QString& sourceDir, const QString& version, bool arabic, QWidget* parent)
    : QWidget(parent), uninstallMode(uninstallMode), sourceDir(sourceDir), version(version), arabic(arabic) {
  setObjectName("root");
  setFixedSize(780, 500);
  setWindowTitle(uninstallMode ? tr2("Uninstall MANARA Messenger", QString::fromUtf8("إزالة منارة ماسنجر"))
                               : tr2("MANARA Messenger Setup", QString::fromUtf8("تثبيت منارة ماسنجر")));
  setStyleSheet(QLatin1String(kStyle));
  buildUi();
  retranslate();
  updateButtons();
}

QString Wizard::tr2(const char* en, const QString& ar) const {
  return arabic ? ar : QString::fromLatin1(en);
}

void Wizard::buildUi() {
  QHBoxLayout* root = new QHBoxLayout(this);
  root->setContentsMargins(0, 0, 0, 0);
  root->setSpacing(0);

  side = new SidePanel(this);
  side->setFixedWidth(250);
  QVBoxLayout* sl = new QVBoxLayout(side);
  sl->setContentsMargins(20, 200, 20, 24);
  sideTitle = makeLabel(QString(), true);
  sideTitle->setAlignment(Qt::AlignHCenter);
  sideTitle->setStyleSheet("color:#fff;font-size:22px;font-weight:700;");
  sideSub = makeLabel(QString(), true);
  sideSub->setAlignment(Qt::AlignHCenter);
  sideSub->setStyleSheet("color:rgba(255,255,255,0.78);font-size:12px;");
  langBtn = new QPushButton;
  langBtn->setObjectName("lang");
  langBtn->setCursor(Qt::PointingHandCursor);
  connect(langBtn, &QPushButton::clicked, this, &Wizard::toggleLanguage);
  sl->addWidget(sideTitle);
  sl->addWidget(sideSub);
  sl->addStretch();
  sl->addWidget(langBtn, 0, Qt::AlignHCenter);

  QWidget* right = new QWidget;
  QVBoxLayout* rl = new QVBoxLayout(right);
  rl->setContentsMargins(36, 32, 36, 22);
  stack = new QStackedWidget;

  // 0 welcome / confirm
  QWidget* p0 = new QWidget;
  QVBoxLayout* l0 = new QVBoxLayout(p0);
  welcomeTitle = makeLabel("h1");
  welcomeText = makeLabel("muted");
  keepHistoryCk = new QCheckBox;
  keepConfigCk = new QCheckBox;
  l0->addWidget(welcomeTitle);
  l0->addSpacing(6);
  l0->addWidget(welcomeText);
  l0->addSpacing(14);
  l0->addWidget(keepHistoryCk);
  l0->addWidget(keepConfigCk);
  l0->addStretch();
  stack->addWidget(p0);

  // 1 location
  QWidget* p1 = new QWidget;
  QVBoxLayout* l1 = new QVBoxLayout(p1);
  locTitle = makeLabel("h1");
  locHint = makeLabel("muted");
  QHBoxLayout* pathRow = new QHBoxLayout;
  pathEdit = new QLineEdit;
  pathEdit->setLayoutDirection(Qt::LeftToRight);
  QString pf = qEnvironmentVariable("ProgramFiles");
  if(pf.isEmpty())
    pf = QStringLiteral("C:/Program Files");
  pathEdit->setText(QDir::toNativeSeparators(pf + QStringLiteral("/MANARA Messenger")));
  browseBtn = new QPushButton;
  browseBtn->setObjectName("secondary");
  connect(browseBtn, &QPushButton::clicked, this, &Wizard::browse);
  pathRow->addWidget(pathEdit, 1);
  pathRow->addWidget(browseBtn);
  spaceInfo = makeLabel("muted");
  desktopCk = new QCheckBox;
  desktopCk->setChecked(true);
  menuCk = new QCheckBox;
  menuCk->setChecked(true);
  firewallCk = new QCheckBox;
  firewallCk->setChecked(true);
  l1->addWidget(locTitle);
  l1->addSpacing(4);
  l1->addWidget(locHint);
  l1->addSpacing(10);
  l1->addLayout(pathRow);
  l1->addWidget(spaceInfo);
  l1->addSpacing(10);
  l1->addWidget(desktopCk);
  l1->addWidget(menuCk);
  l1->addWidget(firewallCk);
  l1->addStretch();
  connect(pathEdit, &QLineEdit::textChanged, this, [this] { updateButtons(); });
  stack->addWidget(p1);

  // 2 working
  QWidget* p2 = new QWidget;
  QVBoxLayout* l2 = new QVBoxLayout(p2);
  workTitle = makeLabel("h1");
  workTitle->setAlignment(Qt::AlignHCenter);
  ring = new RingProgress;
  workFile = makeLabel("muted", false);
  workFile->setAlignment(Qt::AlignHCenter);
  l2->addWidget(workTitle);
  l2->addWidget(ring, 1, Qt::AlignHCenter);
  l2->addWidget(workFile);
  stack->addWidget(p2);

  // 3 done
  QWidget* p3 = new QWidget;
  QVBoxLayout* l3 = new QVBoxLayout(p3);
  doneTitle = makeLabel("h1");
  doneText = makeLabel("muted");
  noteText = makeLabel("note");
  launchCk = new QCheckBox;
  launchCk->setChecked(true);
  l3->addWidget(doneTitle);
  l3->addSpacing(6);
  l3->addWidget(doneText);
  l3->addSpacing(8);
  l3->addWidget(noteText);
  l3->addStretch();
  l3->addWidget(launchCk);
  stack->addWidget(p3);

  rl->addWidget(stack, 1);
  QHBoxLayout* btns = new QHBoxLayout;
  cancelBtn = new QPushButton;
  cancelBtn->setObjectName("secondary");
  backBtn = new QPushButton;
  backBtn->setObjectName("secondary");
  nextBtn = new QPushButton;
  nextBtn->setObjectName("primary");
  nextBtn->setDefault(true);
  btns->addWidget(cancelBtn);
  btns->addStretch();
  btns->addWidget(backBtn);
  btns->addWidget(nextBtn);
  rl->addLayout(btns);
  connect(nextBtn, &QPushButton::clicked, this, &Wizard::next);
  connect(backBtn, &QPushButton::clicked, this, &Wizard::back);
  connect(cancelBtn, &QPushButton::clicked, this, [this] { close(); });

  root->addWidget(side);
  root->addWidget(right, 1);
}

void Wizard::retranslate() {
  setLayoutDirection(arabic ? Qt::RightToLeft : Qt::LeftToRight);
  QFont f = font();
  f.setFamilies({QStringLiteral("Segoe UI"), QStringLiteral("Tahoma"), f.family()});
  setFont(f);
  const auto A = [](const char* s) { return QString::fromUtf8(s); };
  langBtn->setText(arabic ? QStringLiteral("English") : A("العربية"));
  sideTitle->setText(arabic ? A("منارة ماسنجر") : QStringLiteral("MANARA Messenger"));
  sideSub->setText(tr2("Secure messaging on your local network", A("مراسلة آمنة على شبكتك المحلية")));
  if(uninstallMode) {
    welcomeTitle->setText(tr2("Remove MANARA Messenger", A("إزالة منارة ماسنجر")));
    welcomeText->setText(tr2("The program will be removed from this computer. Choose what to do with your data.",
                             A("سيتم حذف البرنامج من هذا الجهاز. اختر ما تريد فعله ببياناتك.")));
    keepHistoryCk->setText(tr2("Delete chat and file history", A("حذف سجل المحادثات والملفات")));
    keepConfigCk->setText(tr2("Delete settings and identity", A("حذف الإعدادات والهوية")));
    keepHistoryCk->setChecked(false);
    keepConfigCk->setChecked(false);
  } else {
    welcomeTitle->setText(tr2("Welcome", A("أهلاً بك")));
    welcomeText->setText(tr2("MANARA Messenger sends messages and files between computers on your network, with no server and no internet. "
                             "This wizard installs version %1.", A("منارة ماسنجر تتيح تبادل الرسائل والملفات بين أجهزة شبكتك بدون خادم وبدون إنترنت. سيقوم هذا المعالج بتثبيت الإصدار %1."))
                                .arg(version));
    keepHistoryCk->hide();
    keepConfigCk->hide();
  }
  locTitle->setText(tr2("Where to install", A("مكان التثبيت")));
  locHint->setText(tr2("The program is installed for all users of this computer.", A("يُثبَّت البرنامج لجميع مستخدمي هذا الجهاز.")));
  browseBtn->setText(tr2("Browse...", A("استعراض...")));
  desktopCk->setText(tr2("Desktop shortcut", A("اختصار على سطح المكتب")));
  menuCk->setText(tr2("Start menu shortcut", A("اختصار في قائمة ابدأ")));
  firewallCk->setText(tr2("Allow through Windows Firewall (needed to see other devices)", A("السماح عبر جدار حماية ويندوز (لازم لرؤية الأجهزة الأخرى)")));
  const qint64 need = payloadSize(sourceDir);
  const qint64 freeB = freeSpace(pathEdit->text());
  spaceInfo->setText(tr2("Needs %1 MB", A("المساحة المطلوبة %1 ميغابايت")).arg(need / (1024 * 1024) + 1) +
                     (freeB >= 0 ? tr2("  |  free %1 MB", A("  |  المتاح %1 ميغابايت")).arg(freeB / (1024 * 1024)) : QString()));
  workTitle->setText(uninstallMode ? tr2("Removing...", A("جارٍ الإزالة...")) : tr2("Installing...", A("جارٍ التثبيت...")));
  launchCk->setText(tr2("Launch MANARA Messenger", A("تشغيل منارة ماسنجر")));
  cancelBtn->setText(tr2("Cancel", A("إلغاء")));
  backBtn->setText(tr2("Back", A("رجوع")));
  if(succeeded || !resultText.isEmpty()) {
    doneTitle->setText(succeeded ? (uninstallMode ? tr2("Removed", A("تمت الإزالة")) : tr2("All set", A("تم التثبيت بنجاح")))
                                 : tr2("Something went wrong", A("حدث خطأ")));
    doneText->setText(resultText);
  }
  updateButtons();
}

void Wizard::updateButtons() {
  const int i = stack->currentIndex();
  const int first = uninstallMode ? Welcome : Welcome;
  backBtn->setVisible(!uninstallMode && i == Location);
  cancelBtn->setVisible(i != Working && i != Done);
  nextBtn->setEnabled(!busy);
  QString text;
  switch(i) {
  case Welcome: text = uninstallMode ? tr2("Remove", QString::fromUtf8("إزالة")) : tr2("Next", QString::fromUtf8("التالي")); break;
  case Location: text = tr2("Install", QString::fromUtf8("تثبيت")); nextBtn->setEnabled(targetLooksValid(pathEdit->text())); break;
  case Working: text = tr2("Please wait", QString::fromUtf8("الرجاء الانتظار")); nextBtn->setEnabled(false); break;
  default: text = tr2("Finish", QString::fromUtf8("إنهاء")); break;
  }
  Q_UNUSED(first);
  nextBtn->setText(text);
}

void Wizard::fadeTo(int index) {
  stack->setCurrentIndex(index);
  QWidget* w = stack->currentWidget();
  QGraphicsOpacityEffect* fx = new QGraphicsOpacityEffect(w);
  w->setGraphicsEffect(fx);
  QPropertyAnimation* a = new QPropertyAnimation(fx, "opacity", w);
  a->setDuration(260);
  a->setStartValue(0.0);
  a->setEndValue(1.0);
  connect(a, &QPropertyAnimation::finished, w, [w] { w->setGraphicsEffect(nullptr); });
  a->start(QAbstractAnimation::DeleteWhenStopped);
  updateButtons();
}

void Wizard::showPage(int index) {
  stack->setCurrentIndex(index);
  updateButtons();
}

int Wizard::pageCount() const { return stack->count(); }

void Wizard::setTarget(const QString& dir) { pathEdit->setText(QDir::toNativeSeparators(dir)); }

void Wizard::toggleLanguage() {
  arabic = !arabic;
  retranslate();
}

void Wizard::browse() {
  const QString d = QFileDialog::getExistingDirectory(this, QString(), pathEdit->text());
  if(!d.isEmpty())
    pathEdit->setText(QDir::toNativeSeparators(d + QStringLiteral("/MANARA Messenger")));
}

void Wizard::back() {
  if(stack->currentIndex() == Location)
    fadeTo(Welcome);
}

void Wizard::next() {
  switch(stack->currentIndex()) {
  case Welcome:
    if(uninstallMode) startUninstall();
    else fadeTo(Location);
    break;
  case Location: startInstall(); break;
  case Done:
    if(succeeded && !uninstallMode && launchCk->isChecked()) {
      const QString exe = QDir(pathEdit->text()).filePath(QString::fromLatin1(kAppExe));
      QProcess::startDetached(exe, {}, pathEdit->text());
    }
    close();
    break;
  }
}

void Wizard::closeRunningApp() {
#ifdef Q_OS_WIN
  const QString exe = QDir(pathEdit->text()).filePath(QString::fromLatin1(kAppExe));
  if(QFileInfo::exists(exe))
    QProcess::execute(exe, {QStringLiteral("/silent"), QStringLiteral("/termwait")});
#endif
}

void Wizard::startInstall() {
  const QString target = QDir::fromNativeSeparators(pathEdit->text());
  const qint64 need = payloadSize(sourceDir), freeB = freeSpace(target);
  if(freeB >= 0 && freeB < need) {
    QMessageBox::warning(this, windowTitle(), tr2("Not enough free space.", QString::fromUtf8("المساحة الحرة غير كافية.")));
    return;
  }
  busy = true;
  ring->reset();
  fadeTo(Working);
  closeRunningApp();
  Options o;
  o.sourceDir = sourceDir;
  o.targetDir = target;
  o.desktopShortcut = desktopCk->isChecked();
  o.startMenu = menuCk->isChecked();
  o.firewallRules = firewallCk->isChecked();
  cancelRequested = false;
  QThread* t = QThread::create([this, o] {
    Result r = copyPayload(o, [this](int pct, const QString& f) {
      QMetaObject::invokeMethod(this, [this, pct, f] { ring->setValue(pct); workFile->setText(f); }, Qt::QueuedConnection);
    }, [this] { return cancelRequested; });
    QStringList n;
    if(r.ok) {
      QMetaObject::invokeMethod(this, [this] { workFile->setText(tr2("Registering...", QString::fromUtf8("جارٍ التسجيل في النظام..."))); }, Qt::QueuedConnection);
      n = registerWindows(o, version);
    }
    QMetaObject::invokeMethod(this, [this, r, n] {
      notes = r.notes + n;
      finish(r.ok, r.error);
    }, Qt::QueuedConnection);
  });
  connect(t, &QThread::finished, t, &QObject::deleteLater);
  t->start();
}

void Wizard::startUninstall() {
  busy = true;
  ring->reset();
  fadeTo(Working);
  const QString target = QDir::fromNativeSeparators(pathEdit->text());
#ifdef Q_OS_WIN
  const QString exe = QDir(target).filePath(QString::fromLatin1(kAppExe));
  if(QFileInfo::exists(exe)) {
    QStringList a{QStringLiteral("/silent"), QStringLiteral("/unsync")};
    if(keepHistoryCk->isChecked()) a << QStringLiteral("/nohistory") << QStringLiteral("/nofilehistory");
    if(keepConfigCk->isChecked()) a << QStringLiteral("/noconfig");
    a << QStringLiteral("/quit");
    closeRunningApp();
    QProcess p;   // bounded wait: a stuck program must never freeze the uninstaller
    p.start(exe, a);
    if(!p.waitForFinished(20000)) {
      p.kill();
      p.waitForFinished(3000);
    }
  }
#endif
  QThread* t = QThread::create([this, target] {
    Result r = uninstall(target, [this](int pct, const QString& f) {
      QMetaObject::invokeMethod(this, [this, pct, f] { ring->setValue(pct); workFile->setText(f); }, Qt::QueuedConnection);
    });
    QMetaObject::invokeMethod(this, [this, r, target] {
      notes = r.notes;
      finish(r.ok, r.ok ? QString()
                        : tr2("Some files could not be removed (still in use). Restart the computer, then delete the folder: %1",
                              QString::fromUtf8("تعذّرت إزالة بعض الملفات (ما زالت قيد الاستخدام). أعد تشغيل الجهاز ثم احذف المجلد: %1"))
                              .arg(QDir::toNativeSeparators(target)));
    }, Qt::QueuedConnection);
  });
  connect(t, &QThread::finished, t, &QObject::deleteLater);
  t->start();
}

void Wizard::finish(bool ok, const QString& message) {
  busy = false;
  succeeded = ok;
  ring->setDone(ok);
  const auto A = [](const char* s) { return QString::fromUtf8(s); };
  resultText = ok ? (uninstallMode ? tr2("MANARA Messenger was removed from this computer.", A("تمت إزالة منارة ماسنجر من هذا الجهاز."))
                                   : tr2("MANARA Messenger is installed. Open it on every device to start chatting.", A("تم تثبيت منارة ماسنجر. شغّلها على كل جهاز لتبدأ المحادثة.")))
                  : message;
  noteText->setText(notes.join(QLatin1Char('\n')));
  launchCk->setVisible(ok && !uninstallMode);
  retranslate();
  // let the ring finish its sweep and show the mark before moving on
  QTimer::singleShot(ok ? 1100 : 600, this, [this] { fadeTo(Done); });
}

void Wizard::closeEvent(QCloseEvent* e) {
  if(busy) {
    cancelRequested = true;
    e->ignore();
    return;
  }
  e->accept();
}
