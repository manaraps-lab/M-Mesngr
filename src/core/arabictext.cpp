// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (c) 2026 LAN Messenger.
#include "arabictext.h"

namespace ArabicText {

QString fold(const QString& text) {
  QString out;
  out.reserve(text.size());
  for(QChar ch : text) {
    const ushort u = ch.unicode();
    //  tashkeel, Quranic marks, dagger alef, tatweel, zero-width and directional marks
    if((u >= 0x064B && u <= 0x065F) || u == 0x0670 || (u >= 0x06D6 && u <= 0x06ED) || u == 0x0640 ||
       (u >= 0x200B && u <= 0x200F) || (u >= 0x202A && u <= 0x202E) || u == 0x061C)
      continue;
    switch(u) {
    case 0x0623: case 0x0625: case 0x0622: case 0x0671: out.append(QChar(0x0627)); break;  // alef forms
    case 0x0649: out.append(QChar(0x064A)); break;                                          // alef maqsura
    case 0x06CC: out.append(QChar(0x064A)); break;                                          // Persian yeh
    case 0x0629: out.append(QChar(0x0647)); break;                                          // teh marbuta
    case 0x0624: out.append(QChar(0x0648)); break;                                          // hamza on waw
    case 0x0626: out.append(QChar(0x064A)); break;                                          // hamza on yeh
    case 0x06A9: out.append(QChar(0x0643)); break;                                          // Persian kaf
    default:
      if(u >= 0x0660 && u <= 0x0669)
        out.append(QChar(u - 0x0660 + u'0'));
      else if(u >= 0x06F0 && u <= 0x06F9)
        out.append(QChar(u - 0x06F0 + u'0'));
      else
        out.append(ch.toCaseFolded());
    }
  }
  return out;
}

bool contains(const QString& haystack, const QString& needle) {
  if(needle.isEmpty())
    return true;
  return fold(haystack).contains(fold(needle));
}

}  // namespace ArabicText
