#pragma once
#include <stdint.h>
// Settings every world shares, kept in flash: sound on / off (long-press the screen anywhere), the views.
namespace core {
bool settingMuteLoad();
void settingMuteSave(bool muted);
// Which view a craft is flown from (0 the classic view, 1 the cockpit), per craft ("sub"; ships later).
uint8_t settingViewLoad(const char* craft);
void settingViewSave(const char* craft, uint8_t view);
}
