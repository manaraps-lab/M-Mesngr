// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#pragma once

#include <QString>

//  Search-friendly Arabic text folding: a search for "احمد" must find "أحمد", and "مدرسه"
//  must find "مدرسة". Used only for matching; the text shown is never changed.
namespace ArabicText {

//  Lower-cases and folds: diacritics (tashkeel, dagger alef), tatweel and directional marks
//  removed; alef forms (أ إ آ ٱ) -> ا ; ى -> ي ; ة -> ه ; ؤ -> و ; ئ -> ي ;
//  Arabic-Indic and Persian digits -> ASCII digits.
QString fold(const QString& text);

//  True when the folded needle occurs in the folded haystack (an empty needle always matches).
bool contains(const QString& haystack, const QString& needle);

}  // namespace ArabicText
