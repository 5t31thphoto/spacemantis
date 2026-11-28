#pragma once
// The ESP32 Xtensa SDK (specreg.h) #defines these register names. Defining them here
// makes the desktop build fail on the same name collisions the real toolchain does.
#define LBEG 100
#define LEND 101
#define LCOUNT 102
#define SAR 103
#define BR 104
#define LITBASE 105
#define SCOMPARE1 106
#define ACCLO 107
#define ACCHI 108
#define MR 109
#define WINDOWBASE 110
#define WINDOWSTART 111
#define PTEVADDR 112
#define RASID 113
#define ITLBCFG 114
#define DTLBCFG 115
#define IBREAKENABLE 116
#define MEMCTL 117
#define ATOMCTL 118
#define DDR 119
#define IBREAKA 120
#define DBREAKA 121
#define DBREAKC 122
#define EPC 123
#define DEPC 124
#define EPS 125
#define EXCSAVE 126
#define CPENABLE 127
#define INTERRUPT 128
#define INTSET 129
#define INTCLEAR 130
#define INTENABLE 131
#define PS 132
#define VECBASE 133
#define EXCCAUSE 134
#define DEBUGCAUSE 135
#define CCOUNT 136
#define PRID 137
#define ICOUNT 138
#define ICOUNTLEVEL 139
#define EXCVADDR 140
#define CCOMPARE 141
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_SPIRAM 2
#define MALLOC_CAP_8BIT 4
#define MALLOC_CAP_DMA 8
inline void* heap_caps_malloc(size_t n, int) { return malloc(n); }
inline void* heap_caps_calloc(size_t n, size_t sz, int) { return calloc(n, sz); }
inline void heap_caps_free(void* p) { free(p); }
inline size_t heap_caps_get_free_size(int) { return 4u << 20; }
inline size_t heap_caps_get_largest_free_block(int) { return 4u << 20; }
// FreeRTOS surface used by display.cpp and audio.cpp. On the host the tasks never run; the harness drives them.
typedef void* TaskHandle_t;
typedef void* SemaphoreHandle_t;
typedef int BaseType_t;
#define pdTRUE 1
#define pdPASS 1
#define portMAX_DELAY 0xffffffffu
inline SemaphoreHandle_t xSemaphoreCreateBinary() { static int s; return &s; }
inline BaseType_t xSemaphoreGive(SemaphoreHandle_t) { return pdTRUE; }
inline BaseType_t xSemaphoreTake(SemaphoreHandle_t, uint32_t) { return pdTRUE; }
inline uint32_t ulTaskNotifyTake(BaseType_t, uint32_t) { return 1; }
inline void xTaskNotifyGive(TaskHandle_t) {}
inline void vTaskDelay(uint32_t) {}
inline BaseType_t xTaskCreatePinnedToCore(void (*)(void*), const char*, uint32_t, void*, int, TaskHandle_t* h, int) { static int t; if (h) *h = &t; return pdTRUE; }
// the serial port (telemetry on the device; quiet here)
struct HostSerial { void begin(unsigned long) {} template <class... A> int printf(const char*, A...) { return 0; } };
static HostSerial Serial;
