// A stand-in ViceHook.dll and game, for tests/plugin_test.cpp. Its clock works as the game's: a game minute lasts
// ms per game minute / (time-of-day scale * minute scale), with a time-of-day curve that swings a lot.
#define VICEHOOK_BUILDING
#include "../sdk/main.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#define E extern "C" __declspec(dllexport)
struct DateTime { int32_t weekday, day, month, year, hour, minute, second, ms; };
static char* g_mem; static double g_ms; static uint32_t g_build = 1794606036; static double g_error = 1;
static void (*g_main)(); static void (*g_unload)(); static void *g_fiber, *g_host;
static VhMenuItem g_items[8]; static char g_options[8][512]; static int g_n;
static char g_log[1 << 20];
static float* scale() { return (float*)(g_mem + 0x7F028E0); }
static DateTime* clock() { return (DateTime*)(g_mem + 0xAB5CDC0); }
static int __stdcall msPerMinute() { return 2000; }
static float __stdcall tod(float f) { return 1.0f + 0.6f * sinf(f * 1440 / 30 * 6.2831853f); }  // a 30-minute wave
static void setClock() {
    g_ms = fmod(g_ms + 86400000.0, 86400000.0);
    long long t = (long long)g_ms;
    *clock() = {3, 17, 11, 2026, (int)(t / 3600000), (int)(t / 60000 % 60), (int)(t / 1000 % 60), (int)(t % 1000)};
}
static void stub(uintptr_t at, void* to) {  // mov rax, to; jmp rax
    unsigned char* p = (unsigned char*)g_mem + at;
    p[0] = 0x48; p[1] = 0xB8; memcpy(p + 2, &to, 8); p[10] = 0xFF; p[11] = 0xE0;
}
E void scriptRegister(HMODULE, void (*m)()) { g_main = m; }
E void scriptUnregister(HMODULE) { g_main = nullptr; }
E void scriptWait(DWORD) { SwitchToFiber(g_host); }
// The last frame's draw calls, one a line.
static char g_frame[1 << 16];
E const char* fakeFrame() { return g_frame; }
E void drawText(const char* t, float x, float y, float s, uint32_t c, int a) { sprintf(g_frame + strlen(g_frame), "T|%f|%f|%f|%08x|%d|%s\n", x, y, s, c, a, t); }
E void drawRect(float x, float y, float w, float h, uint32_t c) { sprintf(g_frame + strlen(g_frame), "R|%f|%f|%f|%f|%08x\n", x, y, w, h, c); }
E void drawLine(float x, float y, float x2, float y2, float w, uint32_t c) { sprintf(g_frame + strlen(g_frame), "L|%f|%f|%f|%f|%f|%08x\n", x, y, x2, y2, w, c); }
E float getTextWidth(const char* t, float s) { return strlen(t) * s * 0.5f * 9 / 16; }
E void showNotification(const char* t) { strcat(g_log, "[notify] "); strcat(g_log, t); strcat(g_log, "\n"); }
E void logLine(const char* t) { strcat(g_log, t); strcat(g_log, "\n"); }
E uint32_t getGameVersion() { return g_build; }
// The only native the mod calls: is a cutscene playing. As in the game, only the low byte of the answer counts.
static uint64_t g_native; static int g_cutscene;
E void nativeInit(uint64_t id) { g_native = id; }
E uint64_t* nativeCall() {
    static uint64_t ret[16]; ret[0] = 0xAB00 | (g_native == 0x5729033625EDA6F2 && g_cutscene); return ret; }
E BOOL nativeExists(uint64_t id) { return id == 0x5729033625EDA6F2; }
E void fakeCutscene(int on) { g_cutscene = on; }
E void* getGameBase() { return g_mem; }
E void unloadHandlerRegister(HMODULE, void (*h)()) { g_unload = h; }
static int g_frozen;
E void fakeFreeze(int on) { g_frozen = on; }  // the game holds its clock, as in some missions
static int g_reads;
E int fakeReads() { return g_reads; }
E BOOL memRead(const void* a, void* o, size_t n) { g_reads++; memcpy(o, a, n); return TRUE; }
E BOOL memWrite(void* a, const void* i, size_t n) { memcpy(a, i, n); return TRUE; }
E char* fakeFlag() { return g_mem + 0x9E40E38; }
E int menuPageAdd(HMODULE, const char*) { return 1; }
E int menuItemAdd(int, const VhMenuItem* i) {
    g_items[g_n] = *i; snprintf(g_options[g_n], 512, "%s", i->options ? i->options : ""); g_items[g_n].options = g_options[g_n];
    return g_n++; }
// Controls for the test:
E void fakeInit(uint32_t build) {
    if (!g_mem) g_mem = (char*)VirtualAlloc(nullptr, 0xAC00000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE);
    stub(0x3639B0, (void*)msPerMinute); stub(0x4345340, (void*)tod); FlushInstructionCache(GetCurrentProcess(), g_mem, 0xAC00000);
    *scale() = 1; g_build = build; g_error = 1; setClock();
    g_host = IsThreadAFiber() ? GetCurrentFiber() : ConvertThreadToFiber(nullptr); g_fiber = nullptr; g_n = 0; g_log[0] = 0; g_unload = nullptr; }
static void WINAPI fiber(void*) { g_main(); }
// Runs the script once, then moves the clock on by MS real milliseconds. ERROR: the game runs that much faster than its
// own sums say (to test the mod's correction).
E void fakeTick(double ms) {
    if (!g_fiber) g_fiber = CreateFiber(0, fiber, nullptr);
    g_frame[0] = 0; SwitchToFiber(g_fiber);
    for (double left = g_frozen ? 0 : ms; left > 0; left -= 1) {
        double step = left < 1 ? left : 1;
        g_ms += step * 60000.0 * tod((float)(g_ms / 86400000.0)) * *scale() * g_error / msPerMinute();
    }
    setClock(); }
E void fakeSetTime(double hours) { g_ms = hours * 3600000.0; setClock(); }
E double fakeMs() { return g_ms; }
E float fakeTod(float f) { return tod(f); }
E void fakeError(double e) { g_error = e; }
E float* fakeScale() { return scale(); }
E const char* fakeLog() { return g_log; }
E const char* fakeOptions(int i) { return g_items[i].options; }
E int fakeValue(int i) { return g_items[i].value; }
E void fakeMenu(int i, int v) { g_items[i].callback(1, i, v, g_items[i].ctx); }
E void fakeUnload() { if (g_unload) g_unload(); DeleteFiber(g_fiber); g_fiber = nullptr; }
BOOL APIENTRY DllMain(HMODULE, DWORD, LPVOID) { return TRUE; }
