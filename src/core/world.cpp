#include "world.h"
#include "audio.h"
#include "display.h"
#include "frame.h"
#include "haptics.h"
#include "card.h"
#include "settings.h"
#include <M5Unified.h>

namespace core {

Ticket g_ticket;
static uint8_t s_pending = W_NONE;
void worldGo(uint8_t to) { s_pending = to; }
uint8_t worldPending() { return s_pending; }
void worldClearPending() { s_pending = W_NONE; }
static bool s_director = false;
void worldDirectorOn() { s_director = true; }
bool worldDirector() { return s_director; }

void boot() {
    auto cfg = M5.config();
    cfg.output_power = true;
    cfg.internal_imu = true;
    cfg.internal_spk = true;
    cfg.internal_mic = false;                 // the Core2 shares one I2S port: the speaker keeps it
    M5.begin(cfg);
    audioSpeakerBegin();                      // claim the speaker's DMA buffers before anything else allocates
    M5.Display.setRotation(1);
    M5.Display.setBrightness(110);
    if (M5.Imu.isEnabled()) {
        M5.Imu.loadOffsetFromNVS();
        for (int i = 0; i < 15; i++) { M5.Imu.update(); delay(4); }
    }
    M5.BtnA.setHoldThresh(600);
    M5.BtnB.setHoldThresh(600);
    M5.BtnC.setHoldThresh(600);
    hx::begin();
    cardBegin();
    frameInit();
    displayInit();
    audioSetMuted(settingMuteLoad());
}

}
