#include "settings.h"
#include <stdio.h>
#ifndef HOST
#include <Preferences.h>
#endif

namespace core {

#ifdef HOST
static bool s_mute = false;
bool settingMuteLoad() { return s_mute; }
void settingMuteSave(bool m) { s_mute = m; }
static uint8_t s_view[4];
static int viewSlot(const char* c) { return c && c[0] == 's' && c[1] == 'u' ? 0 : 1; }
uint8_t settingViewLoad(const char* c) { return s_view[viewSlot(c)]; }
void settingViewSave(const char* c, uint8_t v) { s_view[viewSlot(c)] = v; }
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
uint8_t settingViewLoad(const char* craft) {
    char k[16]; snprintf(k, sizeof k, "view.%.10s", craft);
    Preferences p; uint8_t v = 0;
    if (p.begin("mantis", true)) { v = p.getUChar(k, 0); p.end(); }
    return v;
}
void settingViewSave(const char* craft, uint8_t view) {
    char k[16]; snprintf(k, sizeof k, "view.%.10s", craft);
    Preferences p;
    if (p.begin("mantis", false)) { p.putUChar(k, view); p.end(); }
}
#endif

}
