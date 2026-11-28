#include "card.h"
#include "display.h"
#ifndef HOST
#include <M5Unified.h>
#include <SD.h>
#include <SPI.h>
#endif

namespace core {

static bool s_tried = false, s_ok = false;

bool cardBegin() {
    if (s_tried) return s_ok;
    s_tried = true;
#ifdef HOST
    s_ok = true;                                   // the desktop's card is a folder (each harness picks it)
#else
    displayHoldBus();
    SPI.begin(GPIO_NUM_18, GPIO_NUM_38, GPIO_NUM_23, GPIO_NUM_4);       // Core2: the SD card shares the LCD's bus
    s_ok = SD.begin(GPIO_NUM_4, SPI, 25000000);
    displayReleaseBus();
#endif
    return s_ok;
}
bool cardReady() { return s_ok; }
void cardLock() { displayHoldBus(); }
void cardUnlock() { displayReleaseBus(); }

}
