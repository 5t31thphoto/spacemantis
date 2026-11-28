#pragma once
// Settings every world shares, kept in flash: sound on / off (long-press the screen anywhere).
namespace core {
bool settingMuteLoad();
void settingMuteSave(bool muted);
}
