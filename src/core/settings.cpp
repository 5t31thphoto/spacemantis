#include "settings.h"
#ifndef HOST
#include <Preferences.h>
#endif

namespace core {

#ifdef HOST
static bool s_mute = false;
bool settingMuteLoad() { return s_mute; }
void settingMuteSave(bool m) { s_mute = m; }
#else
bool settingMuteLoad() {
    Preferences p;
    bool m = false;
    if (p.begin("mantis", true)) { m = p.getBool("mute", false); p.end(); }
    return m;
}
void settingMuteSave(bool m) {
    Preferences p;
    if (p.begin("mantis", false)) { p.putBool("mute", m); p.end(); }
}
#endif

}
