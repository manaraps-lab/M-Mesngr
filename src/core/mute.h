//  Per-contact notification mute (sound, toast, taskbar flash). Stored in the settings file.
#ifndef MUTE_H
#define MUTE_H

#include <QStringList>
#include "settings.h"

namespace Mute {
inline bool isMuted(const QString& userId) {
  lmcSettings s;
  return s.value("Mute/Users").toStringList().contains(userId);
}
inline void setMuted(const QString& userId, bool muted) {
  lmcSettings s;
  QStringList l = s.value("Mute/Users").toStringList();
  l.removeAll(userId);
  if(muted)
    l.append(userId);
  s.setValue("Mute/Users", l);
  s.sync();
}
}  // namespace Mute

#endif
