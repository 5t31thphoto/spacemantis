#pragma once
// The SD card, mounted once for every world. On the Core2 it shares the SPI bus with the LCD, so every access
// holds the bus (the screen core finishes its frame first). With no card everything carries on unsaved.
namespace core {
bool cardBegin();          // mount (once; later calls report the first result)
bool cardReady();
void cardLock();           // hold the shared bus around card I/O
void cardUnlock();
}
