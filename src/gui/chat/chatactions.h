// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

//  Pure helpers for reply / reaction / edit / delete (no GUI, no network).
//  Messages are identified by a "mid" the sender puts in the message; a reaction set is
//  stored as "key:uid,uid;key:uid" with at most one reaction per user.
namespace ChatActions {

constexpr int kMaxEditChars = 8000;
constexpr int kSnippetChars = 120;

QString newMid();
bool validMid(const QString& mid);
QStringList reactionKeys();            // "ok", "like", "heart", "question"
bool validReactionKey(const QString& key);   // reaction keys and poll vote keys
QStringList pollKeys();                // "v0".."v3"
bool isPollKey(const QString& key);
constexpr int kMaxPollOptions = 4;
//  Builds the visible body of a poll message ("question\n1) a\n2) b"). Returns false when the
//  input does not have a question and 2..4 non-empty options; options is filled with the clean list.
bool parsePoll(const QString& input, QString* question, QStringList* options);
QString pollBody(const QString& question, const QStringList& options);
QString glyph(const QString& key);     // short text symbol shown in the bubble
QString toggleReaction(const QString& stored, const QString& key, const QString& userId);
QList<QPair<QString, int>> reactionCounts(const QString& stored);
bool userReacted(const QString& stored, const QString& key, const QString& userId);
QString snippet(const QString& text, int maxChars = kSnippetChars);

}  // namespace ChatActions
