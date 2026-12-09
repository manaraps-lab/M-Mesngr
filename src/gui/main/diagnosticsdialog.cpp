// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "diagnosticsdialog.h"

#include <QApplication>
#include <QClipboard>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include "core/diagnostics.h"
#include "gui/widgets/modalframe.h"

lmcDiagnosticsDialog::lmcDiagnosticsDialog(QWidget* parent) : QDialog(parent) {
  setWindowTitle(tr("Network diagnostics report"));
  setObjectName("DiagnosticsDialog");
  setMinimumSize(620, 460);
  QVBoxLayout* l = new QVBoxLayout(this);
  l->setContentsMargins(18, 8, 18, 16);
  l->setSpacing(10);
  QLabel* note = new QLabel(tr("This report contains no messages or file names, but it lists your network addresses: read it before you send it."), this);
  note->setObjectName("diagNote");
  note->setWordWrap(true);
  l->addWidget(note);
  view = new QPlainTextEdit(this);
  view->setObjectName("diagView");
  view->setReadOnly(true);
  view->setLineWrapMode(QPlainTextEdit::NoWrap);
  view->setLayoutDirection(Qt::LeftToRight);
  QFont mono(QStringLiteral("Consolas"));
  mono.setStyleHint(QFont::Monospace);
  mono.setPointSize(9);
  view->setFont(mono);
  l->addWidget(view, 1);
  QHBoxLayout* row = new QHBoxLayout();
  row->setSpacing(8);
  QPushButton* find = new QPushButton(tr("Find a device..."), this);
  QPushButton* refresh = new QPushButton(tr("Refresh"), this);
  QPushButton* copy = new QPushButton(tr("Copy"), this);
  QPushButton* save = new QPushButton(tr("Save..."), this);
  QPushButton* close = new QPushButton(tr("Close"), this);
  close->setObjectName("btnModalPrimary");
  close->setDefault(true);
  row->addWidget(find);
  row->addStretch(1);
  row->addWidget(refresh);
  row->addWidget(copy);
  row->addWidget(save);
  row->addWidget(close);
  l->addLayout(row);
  connect(find, &QPushButton::clicked, this, &lmcDiagnosticsDialog::findDeviceRequested);
  connect(refresh, &QPushButton::clicked, this, &lmcDiagnosticsDialog::refresh);
  connect(copy, &QPushButton::clicked, this, &lmcDiagnosticsDialog::copyAll);
  connect(save, &QPushButton::clicked, this, &lmcDiagnosticsDialog::saveToFile);
  connect(close, &QPushButton::clicked, this, &QDialog::accept);
  this->refresh();
  ModalFrame::apply(this, windowTitle());
}

QString lmcDiagnosticsDialog::reportText() const {
  return view->toPlainText();
}

void lmcDiagnosticsDialog::refresh() {
  view->setPlainText(Diagnostics::report());
}

void lmcDiagnosticsDialog::copyAll() {
  QApplication::clipboard()->setText(view->toPlainText());
}

void lmcDiagnosticsDialog::saveToFile() {
  const QString path = QFileDialog::getSaveFileName(this, tr("Save Diagnostics Report..."),
                                                    QStringLiteral("MANARA-diagnostics.txt"), tr("Text files (*.txt)"));
  if(path.isEmpty())
    return;
  if(Diagnostics::save(path))
    QMessageBox::information(this, windowTitle(), tr("The report was saved."));
  else
    QMessageBox::warning(this, windowTitle(), tr("The file could not be written."));
}
