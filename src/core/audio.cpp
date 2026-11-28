#include "audio.h"
#include "music.h"
#include "mem.h"
#include <string.h>
#ifndef HOST
#include <M5Unified.h>
#endif

namespace core {
namespace snd {
dsp::Rng rng;
uint32_t samples = 0;
#ifdef HOST
int g_solo = -1;
#endif
}
using namespace snd;

// ---------------- game -> audio events: single producer, single consumer ----------------
static Ev s_q[32];
static volatile uint32_t s_head = 0, s_tail = 0;

void audioPost(uint8_t type, uint8_t a, float x, float y, float z) {
    uint32_t h = __atomic_load_n(&s_head, __ATOMIC_RELAXED);
    uint32_t n = (h + 1) & 31u;
    if (n == __atomic_load_n(&s_tail, __ATOMIC_ACQUIRE)) return;    // full: drop, never block the game
    s_q[h] = Ev{type, a, x, y, z};
    __atomic_store_n(&s_head, n, __ATOMIC_RELEASE);
}

// ---------------- the program ----------------
static const Program* s_prog = nullptr;
static const Program* volatile s_want = nullptr;   // a switch the audio core hasn't made yet
static bool s_begun = false;

static void drain() {
    uint32_t t = __atomic_load_n(&s_tail, __ATOMIC_RELAXED);
    while (t != __atomic_load_n(&s_head, __ATOMIC_ACQUIRE)) {
        if (s_prog && s_prog->event) s_prog->event(s_q[t]);
        t = (t + 1) & 31u;
        __atomic_store_n(&s_tail, t, __ATOMIC_RELEASE);
    }
}

// ---------------- master bus ----------------
static dsp::Reverb s_rev;
static dsp::DubDelay s_dly;
static Bus* s_bus = nullptr;                    // internal RAM, made at start
static float s_env = 0.f, s_gain = 1.f;
static dsp::SVF s_hp;
static volatile float s_kick = 0.f, s_groove = 0.f;
static volatile bool s_muted = false;
static float s_out = 1.f;          // speaker gain, ramped so muting (and switching) never clicks
static float s_bpm = 96.f;
static float s_revDamp0 = 0.f;
static bool s_running = false;
static const int LATENCY = BLOCK * 2 + 2600;    // queued block + the speaker driver's (deeper) DMA buffers

float audioBeats() {
    int32_t heard = (int32_t)samples - LATENCY;
    if (heard < 0) heard = 0;
    return heard * (s_bpm / 60.f) / AUDIO_SR;
}
float audioKick() { return s_kick; }
float audioGroove() { return s_groove; }
void audioSetMuted(bool m) { s_muted = m; }
bool audioMuted() { return s_muted; }
bool audioRunning() { return s_running; }
const Program* audioProgram() { return s_want ? s_want : s_prog; }

// Start a program on the audio core: fresh voices, a fresh conductor, the echo retuned to its tempo.
static void enter(const Program* p) {
    s_prog = p;
    samples = 0;
    rng.s = 0x2545F491u;
    s_bpm = p->bpm;
    s_rev.clear();
    s_rev.damp = p->reverbDamp >= 0.f ? p->reverbDamp : s_revDamp0;
    s_dly.reset(p->delaySamples);
    s_env = 0.f; s_gain = 1.f; s_kick = 0.f; s_groove = 0.f;
    s_tail = s_head;                                    // events meant for the last world are dropped
    if (p->init) p->init();
    musicInit(p->bpm);
}

void audioRender(int16_t* out, int n) {
    if (n > BLOCK) n = BLOCK;
    if (s_want && s_want != s_prog) {                   // a switch: fade the old world out, then start the new
        if (s_out > 0.004f && s_prog) {
            for (int i = 0; i < n; i++) { s_out *= 0.992f; out[i] = 0; }
            return;
        }
        enter(s_want);
    }
    if (!s_prog) { memset(out, 0, n * sizeof(int16_t)); return; }
    drain();
    memset(s_bus, 0, sizeof(Bus));
    const float outTarget = s_muted ? 0.f : 1.f;
    s_prog->block(*s_bus, n);
    s_kick = musicKick();
    s_groove = musicGroove();
    s_dly.target = musicDelaySamples();
    s_rev.fb = s_prog->reverbFb();
    if (s_prog->reverbDamp >= 0.f) s_rev.damp = s_prog->reverbDamp;
    s_hp.set(165.f, 0.72f);    // the Core2 speaker can't move air down there: spend the headroom where it sings
    for (int i = 0; i < n; i++) {
        float d = s_dly.tick(s_bus->dly[i]);
        float r = s_rev.tick(s_bus->rev[i] + d * 0.3f);
        float x = s_bus->dry[i] + d * 0.85f + r * 0.9f;
        x = s_hp.hp(x) * 1.25f;
        float a = fabsf(x);
        s_env = a > s_env ? s_env + (a - s_env) * 0.25f : s_env * 0.99985f;
        float g = s_env > 0.62f ? 0.62f / s_env : 1.f;
        s_gain += (g - s_gain) * (g < s_gain ? 0.2f : 0.0004f);
        x = dsp::softclip(x * s_gain * 1.05f);
        s_out += (outTarget - s_out) * 0.002f;          // ~20 ms fade
        out[i] = (int16_t)(x * s_out * 29000.f);
    }
    samples += n;
}

#ifndef HOST
static void audioTask(void*) {
    static int16_t bufs[3][BLOCK];
    int k = 0;
    const int CH = 0;
    for (;;) {
        if (M5.Speaker.isPlaying(CH) < 2) {
            audioRender(bufs[k], BLOCK);
            M5.Speaker.playRaw(bufs[k], BLOCK, AUDIO_SR, false, 1, CH, false);
            k = (k + 1) % 3;
        } else {
            vTaskDelay(1);
        }
    }
}
#endif

// Call right after M5.begin(), before anything else allocates: the speaker driver's DMA buffers must come
// from internal RAM. The driver runs its own task that feeds the I2S DMA. By default it shares a priority
// with the LCD push (which keeps core 0 busy for most of each frame) and its DMA cushion is short, so it can
// run dry: a stutter even when the frame rate is fine. Top priority and ~85 ms of DMA ride out any hiccup.
void audioSpeakerBegin() {
#ifndef HOST
    if (M5.Speaker.isEnabled()) M5.Speaker.end();
    auto sc = M5.Speaker.config();
    sc.task_priority = 5;
    sc.dma_buf_len = 256;
    sc.dma_buf_count = 16;
    M5.Speaker.config(sc);
    M5.Speaker.begin();
    M5.Speaker.setVolume(165);
#endif
}

static constexpr int MAX_DELAY = 14000;    // the longest echo any world asks for (the sea's dotted eighth at 84 bpm)

void audioStart(const Program* p) {
    if (s_begun) { s_want = p; return; }               // the audio core makes the switch between blocks
    s_begun = true;
#ifndef HOST
    if (!M5.Speaker.isEnabled()) audioSpeakerBegin();
#endif
    dsp::init();
    s_bus = (Bus*)memFast(sizeof(Bus));
    s_rev.begin();
    s_revDamp0 = s_rev.damp;
    s_dly.begin(MAX_DELAY);
    enter(p);
    s_want = p;
#ifndef HOST
    s_running = xTaskCreatePinnedToCore(audioTask, "audio", 6144, nullptr, 4, nullptr, 0) == pdPASS;   // above the LCD push (2), below the driver (5)
#else
    s_running = true;
#endif
}

}
