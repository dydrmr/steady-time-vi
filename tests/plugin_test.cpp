// Runs the real SteadyTime.asi against fake_vicehook.cpp.
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
static int fails;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)
template <class T> T get(const char* n) { return (T)(void*)GetProcAddress(GetModuleHandleA("ViceHook.dll"), n); }
static std::string ini() { char b[4096] = {}; if (FILE* f = fopen("SteadyTime.ini", "rb")) { fread(b, 1, 4095, f); fclose(f); } return b; }
static void (*tick)(double);
static double (*gameMs)();
// Runs the game in real time for MS; the game minutes that passed.
static double runFor(DWORD ms) {
    double start = gameMs(), passed = 0;
    for (DWORD t0 = GetTickCount(), last = t0; last - t0 < ms;) {
        Sleep(4); DWORD t = GetTickCount(); tick(t - last); last = t;
        double d = gameMs() - start; if (d < -43200000) d += 86400000; passed = d; }
    return passed / 60000.0;
}
int main() {
    DeleteFileA("SteadyTime.ini");
    CHECK(LoadLibraryA("ViceHook.dll"));
    auto init = get<void (*)(uint32_t)>("fakeInit"); tick = get<void (*)(double)>("fakeTick"); gameMs = get<double (*)()>("fakeMs");
    auto setTime = get<void (*)(double)>("fakeSetTime"); auto log = get<const char* (*)()>("fakeLog");
    auto menu = get<void (*)(int, int)>("fakeMenu"); auto unload = get<void (*)()>("fakeUnload");
    auto tod = get<float (*)(float)>("fakeTod"); auto error = get<void (*)(double)>("fakeError");
    auto options = get<const char* (*)(int)>("fakeOptions"); auto value = get<int (*)(int)>("fakeValue");
    init(1794606036); float* scale = get<float* (*)()>("fakeScale")();
    auto step = [&] { Sleep(130); tick(0); };  // past the mod's next check
    HMODULE m = LoadLibraryA("SteadyTime.asi"); CHECK(m);

    step();
    CHECK(strstr(log(), "Steady Time: 1.0.0 started"));
    CHECK(ini().find("DaySecondsPerMinute=4") != std::string::npos && ini().find("; 06:00 to 20:00") != std::string::npos);
    // The scale follows the game's curve: 2000 ms / (tod * 4000 ms).
    for (double h : {6.0, 12.1, 12.3, 19.99, 20.0, 3.5}) {
        setTime(h); step(); float want = 2000.0f / (tod((float)(h / 24)) * 4000.0f);
        CHECK(std::fabs(*scale / want - 1) < 1e-3); }

    // Menu: choices of seconds; 4 s is chosen. Day 0.5 s, night 1 s.
    CHECK(strstr(options(1), "0.5 s\n1 s\n") && strstr(options(1), "60 s (real time)") && value(1) == 5);
    menu(1, 0); menu(2, 1); Sleep(1100); step();
    CHECK(ini().find("DaySecondsPerMinute=0.5\r\n") != std::string::npos && ini().find("NightSecondsPerMinute=1\r\n") != std::string::npos);

    // Real time: 0.5 s a game minute by day, so 12 a 6 s, all through the curve's swings (from 0.4 to 1.6).
    setTime(9); double minutes = runFor(6000);
    printf("6 s at 0.5 s per game minute: %.2f game minutes (12)\n", minutes); CHECK(std::fabs(minutes / 12 - 1) < 0.02);
    // The game 10% off its own sums: the mod corrects it.
    error(1.10); runFor(32000); minutes = runFor(6000);
    printf("game 10%% faster than its sums, after correcting: %.2f game minutes (12)\n", minutes); CHECK(std::fabs(minutes / 12 - 1) < 0.02);
    CHECK(strstr(log(), "correction now x0.9"));
    error(1);

    char* flag = get<char* (*)()>("fakeFlag")();
    *flag = 1; step(); CHECK(*scale == 1); *flag = 0; step(); CHECK(*scale != 1);  // a mission
    auto cutscene = get<void (*)(int)>("fakeCutscene");
    cutscene(1); step(); CHECK(*scale == 1); step(); CHECK(*scale == 1);
    cutscene(0); step(); CHECK(*scale != 1); CHECK(strstr(log(), "off during the cutscene"));
    menu(0, 0); step(); CHECK(*scale == 1); menu(0, 1); step(); CHECK(*scale != 1);
    unload(); CHECK(*scale == 1); CHECK(ini().find("Enabled=1") != std::string::npos);
    fputs(log(), stdout); FreeLibrary(m);

    // Reloaded, with the readout.
    init(1794606036); WritePrivateProfileStringA("SteadyTime", "Debug", "1", ".\\SteadyTime.ini");
    setTime(12); m = LoadLibraryA("SteadyTime.asi"); step();
    auto frame = get<const char* (*)()>("fakeFrame");
    CHECK(strstr(frame(), "|Set by the user: 0.5 s\n") && strstr(frame(), "|Measuring...") && strstr(frame(), "|7 min\n"));  // 840 x 0.5 s
    runFor(4000);
    { const char* p = strstr(frame(), "|Measured length of 1 minute\n"); double s = 0; if (p && (p = strchr(p, '\n'))) sscanf(p + 1, "T|%*f|%*f|%*f|%*x|%*d|%lf s", &s);
      printf("readout: 1 game minute = %.2f s (0.5)\n", s); CHECK(std::fabs(s - .5) < .05);
      CHECK(strstr(frame(), "8a96a4ff\n") && strstr(frame(), "ffb347ff\n")); fprintf(stderr, "%s", frame()); }
    { int h, m, s; const char* p = strstr(frame(), "|In-game time\n"); double at = gameMs() / 1000;  // the frame is a tick older
      CHECK(p && (p = strchr(p, '\n')) && sscanf(p + 1, "T|%*f|%*f|%*f|%*x|%*d|%d:%d:%d", &h, &m, &s) == 3 &&
            std::fabs(h * 3600 + m * 60 + s - at) < 30); }
    // Slower: seen long before the 8 s minute is over. Then the game holds the clock.
    auto readout = [&] { const char* p = strstr(frame(), "|Measured length of 1 minute\n"); double s = -1;
        if (p && (p = strchr(p, '\n'))) sscanf(p + 1, "T|%*f|%*f|%*f|%*x|%*d|%lf s", &s);
        return s; };
    menu(1, 8); runFor(1500); printf("readout 1.5 s after setting 8 s: %.2f s\n", readout()); CHECK(std::fabs(readout() - 8) < .4);
    CHECK(strstr(frame(), "|Set by the user: 8 s\n") && strstr(frame(), "|101418e6\n"));
    // The chart too, at its right edge, and it moves within a minute.
    auto chartEnd = [&](float* fromX) { const char* last = nullptr; for (const char* p = frame(); (p = strstr(p, "L|")); p++) last = p;
        float x = 0, y = 0, x2 = 0, y2 = 0; if (last) sscanf(last, "L|%f|%f|%f|%f", &x, &y, &x2, &y2); if (fromX) *fromX = x; return y2; };
    float x1 = 0, x2 = 0; const float level = chartEnd(&x1); fputs(frame(), stderr); fputs("END\n", stderr);
    runFor(500); CHECK(std::fabs(chartEnd(&x2) - level) < .002f && x2 != x1);
    menu(1, 3); runFor(900); CHECK(chartEnd(nullptr) > level + .02f);  // 2 s: lower, before the minute is over
    menu(1, 8); runFor(1500);
    auto freeze = get<void (*)(int)>("fakeFreeze");
    freeze(1); runFor(1000); CHECK(!strstr(frame(), "|Time frozen\n") && std::fabs(readout() - 8) < .4);
    runFor(1000); CHECK(strstr(frame(), "|Time frozen\n"));
    CHECK(strstr(frame(), "|Freeroam\n"));
    *flag = 1; runFor(500); CHECK(strstr(frame(), "|Time frozen\n") && strstr(frame(), "|Mission\n") && strstr(frame(), "|Set by the game\n"));
    cutscene(1); runFor(300); CHECK(strstr(frame(), "|Cutscene\n")); *flag = 0; runFor(300); CHECK(strstr(frame(), "|Cutscene\n") && strstr(frame(), "|Set by the game\n"));
    cutscene(0); menu(0, 0); *flag = 1; runFor(300); CHECK(strstr(frame(), "|Mission\n") && strstr(frame(), "|Set by the game\n")); *flag = 0; menu(0, 1);  // a mission starting doesn't hide it
    // At the game's pace: only the full day, from the measured minute, once a second.
    runFor(300); CHECK(strstr(frame(), "|Day (06:00 to 20:00)\n") && strstr(frame(), "|Night (20:00 to 06:00)\n"));
    auto fullDay = [&] { const char* p = strstr(frame(), "|Full day\n"); p = p ? strchr(p + 1, '\n') : nullptr;
        for (int i = 0; p && i < 6; i++) p = strchr(p + 1, '|');
        return p ? std::string(p + 1, strchr(p, '\n')) : std::string(); };
    *flag = 1; runFor(300); CHECK(fullDay() == "Time frozen" && !strstr(frame(), "|Day (06") && !strstr(frame(), "|Night (20"));
    freeze(0); runFor(1500); fputs(frame(), stderr); fputs("END\n", stderr);
    { DWORD changed = 0, shortest = 60000; int changes = 0, h = 0, m = 0; std::string last = fullDay(); double lo = 1e9, hi = 0;
      for (int i = 0; i < 40; i++) { runFor(100); const double s = readout() * 24; lo = std::fmin(lo, s); hi = std::fmax(hi, s);
          if (fullDay() != last) { const DWORD now = GetTickCount(); if (changes++) shortest = std::min(shortest, now - changed);
              changed = now; last = fullDay(); } }
      if (sscanf(last.c_str(), "%d h %d min", &h, &m) != 2) { h = 0; sscanf(last.c_str(), "%d min", &m); }
      printf("full day at the game's pace: %s, %d changes, at least %lu ms apart, measured %.1f to %.1f min\n", last.c_str(), changes, shortest, lo, hi);
      CHECK(changes >= 2 && shortest >= 850 && h * 60 + m >= lo - 1 && h * 60 + m <= hi + 1); }
    *flag = 0; runFor(300); CHECK(strstr(frame(), "|Day (06") && fullDay() == "2 h 2 min");
    runFor(1200); CHECK(!strstr(frame(), "|Time frozen\n") && std::fabs(readout() - 8) < .4);
    *scale = .9f; step(); step(); CHECK(*scale == .9f); CHECK(strstr(frame(), "|Set by another mod\n")); unload(); CHECK(*scale == .9f); FreeLibrary(m);  // another mod

    // An ini without the lengths in seconds: written again, keeping Debug.
    FILE* f = fopen("SteadyTime.ini", "wb"); fputs("[SteadyTime]\r\nEnabled=1\r\nDayLength=300\r\nNightLength=75\r\nDebug=1\r\n", f); fclose(f);
    init(1794606036); m = LoadLibraryA("SteadyTime.asi"); step();
    CHECK(ini().find("DayLength") == std::string::npos && ini().find("DaySecondsPerMinute=4") != std::string::npos);
    CHECK(ini().find("Debug=1") != std::string::npos && strstr(log(), "[notify] Steady Time: SteadyTime.ini now sets"));
    unload(); FreeLibrary(m);

    init(1234); m = LoadLibraryA("SteadyTime.asi"); tick(10); tick(10); CHECK(*scale == 1); fputs(log(), stdout); unload(); FreeLibrary(m);
    puts(fails ? "plugin: FAILED" : "plugin: ok"); return fails != 0;
}
