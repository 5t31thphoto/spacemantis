// The far world is a panorama sampled from (direction, distance walked); the near world is a small
// LCD push on core 0, everything else here on core 1.
#include <M5Unified.h>
#include "sim.h"
#include "universe.h"
#include "field.h"
#include "scene.h"
#include "render.h"
#include "../core/display.h"
#include "haptics.h"
#include "audio.h"
#include "audio_int.h"
#include "journey.h"
#include "fishing.h"
#include "trophy.h"
#include "storage.h"
#include "wall.h"
#include "bugs.h"
#include "jar.h"
#include "creatures.h"
#include "planet.h"
#include "../core/settings.h"
#include "../core/world.h"
#include "../core/logbook.h"
#include "../core/font.h"
#include "../core/noise.h"
#include "../core/haptics.h"
#include "../core/beams.h"
#ifndef HOST
#include <Preferences.h>
#endif

static float totalDistance = 0.0f;
static float currentYaw = 0.0f;
#ifdef HOST
static float s_hostWalk = -1.f;             // (films: the walking speed a pilot holds; -1: the controls')
#endif
static float currentSpeed = 0.0f;
static bool wasBumped = false;
static bool introBell = false;
static float stepPhase = 0.65f;
static int lastBeat = -1;

// Long press anywhere on the screen: sound off / on. The motor keeps going either way.
static uint32_t touchDown = 0;
static int touchX0 = 0, touchY0 = 0;
static bool longFired = false;
static uint32_t muteIconAt = 0;
static bool tapPending = false;
static bool aligning = false;
static int alignLastX = 0;
static int tapX = 0, tapY = 0;
static uint8_t prevFishState = 0;
static uint32_t landedAt = 0;
static bool trophySaved = false;
static bool showFps = false;
static float fpsAvg = 30.f;

// this world, from its start
static uint32_t s_t0 = 0;               // millis() when this world began: its clock starts at 0
static uint32_t s_prevUs = 0;
static bool s_prevInit = false;
#include "visit.inc"
#include "duo.inc"

static void saveMute(bool m) { core::settingMuteSave(m); }      // one sound switch for the whole game (core/settings.h)

static void serviceTouch() {
    auto td = M5.Touch.getDetail();
    uint32_t now = millis();
    if (td.wasPressed()) { touchDown = now; touchX0 = td.x; touchY0 = td.y; longFired = false; aligning = false; }
    if (td.isPressed() && aligning) {
        int dx = td.x - alignLastX;
        alignLastX = td.x;
        if (dx) mp::controlsAlign(-(dx * 0.5f) * mp::renderFov() / 160.f);
    }
    else if (td.isPressed() && touchDown) {
        bool canAlign = touchY0 < 240 && !mp::wallActive() && !mp::jarActive() && mp::fishingView().state != mp::FS_FIGHT && !longFired;
        if (canAlign && abs(td.x - touchX0) > 12 && abs(td.x - touchX0) > abs(td.y - touchY0)) {   // a sideways drag: aligning the world
            aligning = true; alignLastX = td.x; touchDown = 0;
            mp::controlsAlign(-((td.x - touchX0) * 0.5f) * mp::renderFov() / 160.f);
        }
        else if (abs(td.x - touchX0) + abs(td.y - touchY0) > 14) touchDown = 0;          // a drag, not a hold
        else if (!longFired && now - touchDown > 650) {
            longFired = true;
            if (duoHold(touchX0, touchY0)) { touchDown = 0; return; }   // held on the other pilot's card: an offer, not mute
            bool m = !mp::audioMuted();
            mp::audioSetMuted(m);
            saveMute(m);
            hx::confirmMute(m);
            muteIconAt = now;
        }
    }
    if (td.wasReleased()) {
        if (aligning) { aligning = false; mp::controlsAlignDone(); hx::fishTick(0.3f); }   // the correction teaches the drift tracker
        if (touchDown && !longFired && now - touchDown < 350 && touchY0 < 240) { tapPending = true; tapX = touchX0; tapY = touchY0; }   // a short tap on the screen
        touchDown = 0;
    }
}

static uint8_t bumpKind() {
    const mp::FieldObj* o = mp::fieldObjects();
    float best = 1e9f;
    uint8_t k = mp::BUMP_WATER;
    for (int i = 0; i < mp::FIELD_N; i++) {
        if (!o[i].solid) continue;
        float d = sqrtf(o[i].x * o[i].x + o[i].y * o[i].y) - o[i].radius;
        if (d < best) { best = d; k = (o[i].type == mp::OBJ_BOULDER || o[i].type == mp::OBJ_OUTCROP) ? (uint8_t)mp::BUMP_ROCK : (uint8_t)mp::BUMP_TREE; }
    }
    return best < 1.0f ? k : (uint8_t)mp::BUMP_WATER;
}

static void step(uint8_t surf, float str) {
    hx::footstep(surf, str);
    mp::sfxFootstep(surf, str);
}

static void frame() {
    if (!s_prevInit) { s_prevUs = micros(); s_prevInit = true; }
    uint32_t now = micros();
    float dt = (now - s_prevUs) / 1e6f;
    if (dt > 0.05f) dt = 0.05f;
    if (dt < 0.001f) dt = 0.001f;
    s_prevUs = now;
    const float t = (millis() - s_t0) / 1000.0f;

    bool trying = false;
    mp::updateControls(dt, currentYaw, currentSpeed, trying);   // calls M5.update()
#ifdef HOST
    if (s_hostWalk >= 0.f) { currentSpeed = s_hostWalk; trying = s_hostWalk > 0.f; }   // (films: a pilot's walk, see hostWalk)
#endif
    if (mp::fishingActive() || mp::wallActive() || mp::jarActive() || s_leave != LV_NONE) { currentSpeed = 0.f; trying = false; }   // the rod is out / the wall or the jar is up: tilts don't walk
    serviceTouch();
    if (M5.BtnB.wasHold()) {                                  // middle button, held: the flashlight
        mp::renderSetFlashlight(!mp::renderFlashlight());
        mp::sfxFish(mp::FISH_LIGHT, 0.f); hx::fishTick(0.3f);
    } else if (M5.BtnB.wasClicked()) {                        // middle button, tapped: the bug jar
        if (mp::jarActive()) mp::jarClose();
        else if (!mp::wallActive()) mp::jarOpen();
    }
    if (M5.BtnC.wasPressed()) {                               // the right touch button: the catch wall
        if (mp::wallActive()) mp::wallClose();
        else if (!mp::fishingActive() && !mp::jarActive()) mp::wallOpen();
    }
    if (M5.BtnA.wasClicked()) {                               // the left touch button: a screenshot to SD (held: call the ship)
        if (mp::storageScreenshot()) { mp::sfxFish(mp::FISH_SHUTTER, 0.f); hx::fishTick(0.5f); }
    }
    fpsAvg += (1.f / dt - fpsAvg) * 0.05f;

    float want = currentSpeed > 0.02f ? currentSpeed * dt * 9.0f : 0.f;
    bool bumped = false;
    float moved = 0.f;
    for (float left = want; left > 1e-5f;) {                  // in steps of at most 10 cm: the same walk meets things the same way at any frame rate
        float st = fminf(left, 0.1f);
        bool b = false;
        float m = mp::fieldStep(currentYaw, st, totalDistance + moved, &b);
        moved += m; bumped |= b; left -= st;
        if (b && m < st * 0.35f) break;                       // stopped dead against something: no further this frame
    }
    totalDistance += moved;
    mp::journeyUpdate(totalDistance, currentYaw, moved);
    duoStep(dt);                                              // the other pilot (signals): their dream may be ours
    bool stopped = bumped && moved < want * 0.35f;
    if (stopped && !wasBumped) { hx::bump(); mp::sfxBump(bumpKind()); }
    wasBumped = stopped;

    float walkSpeed = moved / (dt * 9.0f);
    mp::sceneUpdate(t, dt, currentYaw, totalDistance, walkSpeed, trying);
    const mp::Scene& sc = mp::g_scene;
    if (tapPending) {
        tapPending = false;
        if (s_leave != LV_NONE) {}                                          // the ship is coming: nothing else now
        else if (mp::jarActive()) mp::jarTap(tapX, tapY);
        else if (mp::wallActive()) mp::wallTap(tapX, tapY);
        else if (duoTap(tapX, tapY)) {}                                     // the other pilot: a wave, or taking their offer
        else if (mp::bugsTryCatch(tapX, tapY)) {                           // a bug first
            int k = mp::bugsLastCaught();
            logCatch(0xB06000u + (uint32_t)(k < 0 ? 0 : k), 25, "SPECIMEN JARRED", false, true);
        }
        else if (scanTryTap(tapX, tapY)) {}                                 // then a creature to scan
        else if (!mp::fishingActive() && mp::g_scene.stillFor > 3.f && mp::fieldTryPet()) { hx::fishTick(0.25f); hx::fishTick(0.15f); }
        else mp::fishingTap(currentYaw, totalDistance);                   // then the water
    }
    if (!mp::jarActive()) mp::fishingUpdate(dt, currentYaw, totalDistance, mp::controlsPitchDeg(), mp::controlsFlickDps(), sc);   // fishing waits while the jar is open
    mp::bugsUpdate(dt, currentYaw, totalDistance, walkSpeed, sc);
    {   // landed: hold it up on the trophy card; a moment later it's saved to the card
        uint8_t fs = mp::fishingView().state;
        if (fs == mp::FS_LANDED && prevFishState != mp::FS_LANDED) {
            if (s_ovDirty) { core::overlayClear(); s_ovDirty = false; }
            mp::trophyBuild(mp::fishingSpec()); core::overlayEnable(true); s_ovClean = false; landedAt = millis(); trophySaved = false;
            const mp::FishSpec& f = mp::fishingSpec();
            logCatch(0xF15400u + f.family * 8u + f.tier, (uint16_t)(30 + 15 * f.tier), "SPECIMEN LANDED", true, false);
        }
        if (fs == mp::FS_LANDED && !trophySaved && millis() - landedAt > 700) { mp::storageSaveTrophy(mp::fishingSpec()); trophySaved = true; }
        if (fs != mp::FS_LANDED && prevFishState == mp::FS_LANDED) core::overlayEnable(false);
        prevFishState = fs;
    }

    int bolts = duoMirroring() ? 0 : mp::fieldTick(currentYaw, totalDistance, t, dt, walkSpeed, sc.stillFor);   // (their creatures, when mirroring)
    for (int i = 0; i < bolts; i++) {
        uint8_t kind; float d;
        mp::fieldBolt(i, kind, d);
        if (kind & 0x80) { mp::sfxCritter(mp::CRIT_SPLASH, d); continue; }
        static const uint8_t MAP[7] = {mp::CRIT_DEER, mp::CRIT_RABBIT, mp::CRIT_BIRDS, mp::CRIT_BUTTERFLY,
                                       mp::CRIT_DUCK, mp::CRIT_BEAVER, mp::CRIT_SQUIRREL};
        uint8_t variant = kind >> 4;
        kind &= 15;
        mp::sfxCritter(kind == mp::CR_DUCK && variant == 1 ? (uint8_t)mp::CRIT_HERON : MAP[kind < 7 ? kind : 0], d);
        if (kind == mp::CR_DEER) hx::hooves(d);
    }

    if (walkSpeed > 0.05f) {
        float cadence = 1.3f + 0.9f * fminf(1.f, walkSpeed / 0.8f);
        stepPhase += dt * cadence;
        if (stepPhase >= 1.f) { stepPhase -= 1.f; step(sc.surface, walkSpeed); }
    } else stepPhase = 0.65f;
    float beats = mp::audioBeats();
    // The kick is felt, not heard.
    int beat = (int)floorf(beats);
    if (beat != lastBeat) { lastBeat = beat; float k = mp::audioKick(); if (k > 0.1f) hx::kick(k); }

    if (mp::g_thunder.pending && t >= mp::g_thunder.at) { hx::thunder(mp::g_thunder.power, mp::g_thunder.close); mp::g_thunder.pending = false; }
    hx::rain(sc.rain);
    hx::wind(sc.storm, sc.gust);
    if (!introBell && t > 0.8f) { introBell = true; mp::sfxMoment(mp::MOMENT_INTRO); hx::heartbeat(); }
    static float lastAwe = 0.f;
    if (sc.awe > 0.6f && lastAwe <= 0.6f) hx::swell();
    static float lastTodH = 0.f;
    if (sc.japan > 0.5f && lastTodH < 0.715f && sc.tod >= 0.715f) hx::swell();
    lastTodH = sc.tod;
    lastAwe = sc.awe;
    hx::update(dt);

    mp::renderSetAlign(aligning, mp::controlsDragSum());
    if (mp::jarActive()) mp::jarUpdate(dt);                 // the jar covers the screen: the world isn't redrawn behind it
    else mp::renderFrame(currentYaw, totalDistance, walkSpeed, t);
    if (muteIconAt) {                                       // the icon shows for a moment, then fades
        float age = (millis() - muteIconAt) / 1000.f;
        float a = age < 1.2f ? 1.f : 1.f - (age - 1.2f) / 0.8f;
        if (a <= 0.f) muteIconAt = 0;
        else mp::renderMuteIcon(mp::audioMuted(), a);
    }
    if (showFps) mp::renderFps((int)(fpsAvg + 0.5f));
    if (!mp::jarActive()) duoHud();                         // the compass (and the other pilot on it)
    visitFrame(dt);
    core::displayPresent();
}

// ---------------- this world, from its start ----------------

static void resetState() {
    totalDistance = 0.f; currentYaw = 0.f; currentSpeed = 0.f; wasBumped = false; introBell = false;
    stepPhase = 0.65f; lastBeat = -1; touchDown = 0; touchX0 = touchY0 = 0; longFired = false; muteIconAt = 0;
    tapPending = false; aligning = false; alignLastX = 0; tapX = tapY = 0; prevFishState = 0; landedAt = 0;
    trophySaved = false; showFps = false; fpsAvg = 30.f; s_prevInit = false;
}

static void worldInit(uint32_t seed, const core::Recipe* recipe) {
    mp::fieldRam(); mp::journeyRam(); mp::renderRam(); mp::snd::natureRam();   // the planet's buffers (core::worldAlloc)
    mp::initControls();
    for (int tries = 0; tries < 24; tries++) {
        mp::universeInit(seed ? seed + (uint32_t)tries * 0x9E3779B9u : esp_random() | 1u);   // the world's own seed (or, standalone, a new one)
        mp::journeyInit(mp::worldSeed(), 0.f);
        int wet = 0, n = 0;
        bool underfoot = mp::lakeField(0.f, 0.f) > mp::LAKE_T - 0.05f;
        for (int k = 0; k < 16; k++)
            for (float z = 2.f; z < 30.f; z += 4.f, n++)
                if (mp::lakeField(k * 0.3927f, z) > mp::LAKE_T) wet++;
        if (!underfoot && wet * 4 < n) break;                   // dry feet, mostly open land around
    }
    mp::renderInit();
    mp::storageBegin();                       // the SD card, if there is one
    if (recipe) mp::planetApplyRecipe(*recipe);   // an alien world's colours, land and day (core/recipe.h)
    else mp::planetLoad();                    // a planet's colours, if the card has one
    mp::creaturesLoadMods();                  // creature art from the card (/mp-sprites/), if any
    mp::bugsInit();
    mp::fieldInit(currentYaw, totalDistance);
    mp::sceneInit();
    mp::audioBegin();
    if (mp::audioMuted()) muteIconAt = millis();
}

namespace mp {
void planetEnter(const core::Ticket& tk) {
    resetState();
    s_t0 = millis();
    worldInit(tk.recipe.seed | 1u, &tk.recipe);
    leaveReset();
    duoReset();
}
void planetFrame() { frame(); }
void planetLeave() {
    core::overlayClear();
    core::overlayEnable(false);
    mp::renderSetCritterScale(1.f);
    s_visit = false;
    hx::hold(hx::HUM_RUMBLE, 0.f); hx::hold(hx::HUM_LINE, 0.f);
}
}

#ifdef HOST
namespace mp {
void hostCallShip() { callShip(); }
// films: where both astronauts are (x, y, -, yaw), a pilot's walk (turning at the controls' own pace, a speed held),
// the time of day, the flashlight
void hostPoses(float* me, float* them) {
    float x, y; mp::fieldWorldPos(x, y);
    me[0] = x; me[1] = y; me[2] = 0.f; me[3] = currentYaw;
    them[0] = S.them.x; them[1] = S.them.y; them[2] = 0.f; them[3] = S.them.yaw;
}
void hostWalk(float yaw, float speed, float dt) {
    static float r = 0.f;
    r += (fmaxf(-1.6f, fminf(1.6f, core::wrapPi(yaw - currentYaw) * 2.f)) - r) * (1.f - expf(-dt / 0.2f));
    currentYaw = core::wrapPi(currentYaw + r * dt); mp::setYaw(currentYaw);
    s_hostWalk = speed;
}
void hostWalkRelease() { s_hostWalk = -1.f; }
void hostTimeOfDay(float tod) { core::setTimeOfDay(tod, (millis() - s_t0) / 1000.f, totalDistance); }
void hostFlashlight(bool on) { mp::renderSetFlashlight(on); }
// the surface duo (tools/host/game/duoland)
const char* hostDuoState() {
    static char b[200];
    float x, y; mp::fieldWorldPos(x, y);
    snprintf(b, sizeof b, "duo=%d here=%d leader=%d together=%d live=%d dist=%.1f have=%d confirmed=%d theirScans=%d fish=%d bugs=%d waves=%d card=%d t=%.1f D=%.1f",
             S.on, S.here, S.leader, s_duo.together, s_duo.live, S.here ? duoDist() : -1.f, s_duo.haveN, S.confirmedN, S.theirScanN,
             core::g_ticket.haul.fish, core::g_ticket.haul.bugs, S.seenGesture, s_duo.cardX1 > s_duo.cardX0, (millis() - s_t0) / 1000.f, totalDistance);
    return b;
}
void hostDuoNudge(float dx, float dy) { float x, y; mp::fieldWorldPos(x, y); mp::fieldSetWorldPos(x + dx, y + dy); }
void hostDuoNear(int& n, uint32_t& x) {   // the things within 9 m of the follower (in world coordinates), on either device
    float cx, cy; mp::fieldWorldPos(cx, cy);
    if (S.leader == 1) { cx = S.them.x; cy = S.them.y; }
    float mx, my; mp::fieldWorldPos(mx, my);
    const mp::FieldObj* o = mp::fieldObjects(); n = 0; x = 0;
    for (int i = 0; i < mp::FIELD_N; i++) {
        if (o[i].type == mp::OBJ_NONE) continue;
        float wx = o[i].x + mx - cx, wy = o[i].y + my - cy;
        if (wx * wx + wy * wy < 81.f) { n++; x ^= o[i].seed * 2654435761u + o[i].type; }
    }
}
void hostDuoScan(uint32_t key) { logCatch(key, 35, "TEST CREATURE", false, false); duoScanned(key, "TEST CREATURE"); }
void hostDuoGiveFish() { core::g_ticket.haul.fish = 1; duoOffer(); }
bool hostDuoTake() { if (S.offerT <= 0.f) return false; duoTake(); return true; }
void hostDuoWave() { duoWave(); }
void hostDuoFace() { float x, y; mp::fieldWorldPos(x, y); float a = atan2f(S.them.y - y, S.them.x - x); mp::setYaw(a); currentYaw = a; }
const char* hostDuoCredit(uint32_t key) {
    static char b[80]; const core::Credit* c = core::logCreditFor(core::g_ticket.worldKey, key);
    snprintf(b, sizeof b, "%s found=%s confirmed=%s", c ? c->name : "-", c ? c->found : "-", c ? c->confirmed : "-");
    return b;
}
const char* hostScanState() { static char b[80]; snprintf(b, sizeof b, "scanI=%d t=%.2f toast=%s/%s", s_scanI, s_scanT, s_toast[0], s_toast[1]); return b; }
bool hostScanAny() {   // read the first creature in view, as a tap on it would
    int best = -1, bx = 0, by = 0, bd = 1 << 30;
    for (int i = 0; i < mp::CRIT_N; i++) { int px, py, tall; if (mp::renderCritterAt(i, px, py, tall) && abs(px - 160) < bd) { bd = abs(px - 160); best = i; bx = px; by = py - tall / 2; } }
    return best >= 0 && bd < 90 && scanTryTap(bx, by);
}
}
#endif

#ifdef PLANET_STANDALONE
// MantisPlanet on its own (the desktop harnesses, the golden frames): a new Earth every time you wake it.
void setup() {
    core::boot();
    worldInit(0, nullptr);
}
void loop() { frame(); }
#endif
