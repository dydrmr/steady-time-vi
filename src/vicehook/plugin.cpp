// Steady Time, a ViceHook plugin for GTA VI: the game's clock at a steady pace of your choosing.
// SPDX-License-Identifier: GPL-3.0-or-later
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "../core/clock_rate.h"
#include "../core/rate_history.h"
#include "game_clock.h"
#include "ini.h"
#include "panel.h"
#include "vicehook_api.h"

namespace steadytime {
namespace {

constexpr char kVersion[] = "1.0.0";
constexpr DWORD kPollMs = 100;
constexpr ULONGLONG kSaveDelayMs = 1000;  // after the last change in the menu
constexpr ULONGLONG kGameDayEveryMs = 10000;  // the day at the game's own pace, worked out again
// The menu's choices of seconds per game minute; a value from the ini that isn't one of them is added.
constexpr float kChoices[] = {0.5f, 1, 1.5f, 2, 3, 4, 5, 6, 8, 10, 12, 15, 20, 30, 45, 60};

HMODULE g_module = nullptr;
// All of this is used on the script thread only (script, menu callbacks and unload handler run there).
Settings g_settings;
ViceHookClock g_clock;
ClockRate g_rate;
ULONGLONG g_saveAt = 0;  // 0: nothing to save

// In ms. GetTickCount64 moves in steps of about 16 ms, too coarse to time a second with.
double preciseMs() {
    LARGE_INTEGER count, frequency;
    QueryPerformanceCounter(&count);
    QueryPerformanceFrequency(&frequency);
    return static_cast<double>(count.QuadPart) * 1000.0 / static_cast<double>(frequency.QuadPart);
}

void log(const std::string& text) { vh.logLine(("Steady Time: " + text).c_str()); }

void problem(const std::string& text) {
    log(text);
    vh.showNotification(("Steady Time: " + text).c_str());
}

// ---- Menu page (ViceMenu > Plugins > Steady Time) ----

struct SecondsChoice {
    float* setting;
    std::vector<float> values;
};
SecondsChoice g_dayChoice{&g_settings.daySeconds, {}}, g_nightChoice{&g_settings.nightSeconds, {}};

void onEnabled(int, int, int value, void*) {
    g_settings.enabled = value != 0;
    g_saveAt = GetTickCount64() + kSaveDelayMs;
}

void onSeconds(int, int, int value, void* ctx) {
    const auto* choice = static_cast<SecondsChoice*>(ctx);
    if (value < 0 || value >= static_cast<int>(choice->values.size())) return;
    *choice->setting = choice->values[value];
    g_saveAt = GetTickCount64() + kSaveDelayMs;
}

void addSecondsItem(int page, const char* label, SecondsChoice& choice) {
    choice.values.assign(std::begin(kChoices), std::end(kChoices));
    const float now = *choice.setting;
    if (std::find(choice.values.begin(), choice.values.end(), now) == choice.values.end())
        choice.values.insert(std::upper_bound(choice.values.begin(), choice.values.end(), now), now);
    std::string options;
    for (float v : choice.values) {
        if (!options.empty()) options += '\n';
        options += secondsText(v) + (v == 60.0f ? " s (real time)" : " s");
    }
    VhMenuItem item = {};
    item.size = sizeof item;
    item.kind = VH_ITEM_CHOICE;
    item.label = label;
    item.options = options.c_str();
    item.value = static_cast<int>(std::find(choice.values.begin(), choice.values.end(), now) - choice.values.begin());
    item.callback = onSeconds;
    item.ctx = &choice;
    vh.menuItemAdd(page, &item);
}

void addMenuPage() {
    const int page = vh.menuPageAdd(g_module, "Steady Time");
    if (!page) return;
    VhMenuItem item = {};
    item.size = sizeof item;
    item.kind = VH_ITEM_TOGGLE;
    item.label = "Enabled";
    item.value = g_settings.enabled;
    item.max = 1;
    item.callback = onEnabled;
    vh.menuItemAdd(page, &item);
    addSecondsItem(page, "Day (06:00 to 20:00): seconds per game minute", g_dayChoice);
    addSecondsItem(page, "Night (20:00 to 06:00): seconds per game minute", g_nightChoice);
}

void saveIfDue(bool now) {
    if (!g_saveAt || (!now && GetTickCount64() < g_saveAt)) return;
    g_saveAt = 0;
    if (!saveSettings(g_settings)) log("couldn't save SteadyTime.ini");
}

// ---- Script ----

void onUnload() {
    saveIfDue(true);
    g_rate.release(g_clock);
}

std::string describe(State state, int hour) {
    switch (state) {
        case State::Waiting: return "waiting for the game's clock";
        case State::AsGame: return "off, the clock runs at the game's own pace";
        case State::OnMission: return "off during the mission, the clock runs at the game's own pace";
        case State::InCutscene: return "off during the cutscene, the clock runs at the game's own pace";
        case State::OtherMod: return "another mod has set the clock's speed, so this one leaves it alone";
        case State::Failed: return "can't read or change the clock's pace";
        case State::Applied: break;
    }
    return std::string(isDay(hour) ? "day" : "night") + ", 1 game minute = " +
           secondsText(targetSeconds(g_settings, hour)) + " s";
}

void run() {
    log(std::string(kVersion) + " started");
    if (!vh.recentEnough()) return problem("needs ViceHook 0.12.0 or newer");
    if (!ViceHookClock::buildSupported()) return problem("doesn't know this game version (made for 1.0.2.1)");
    if (!g_clock.attach()) return problem("can't reach the game's clock");
    if (!g_clock.knowsCutscenes()) log("can't tell when a cutscene plays, so it stays on during cutscenes outside missions");

    bool replaced = false;
    g_settings = loadSettings(replaced);
    if (replaced) problem("SteadyTime.ini now sets seconds per game minute: it was written again with 4 s");
    vh.unloadHandlerRegister(g_module, onUnload);
    addMenuPage();

    MinuteTimer timer;
    PaceMeter pace;
    LiveRate live;
    RateHistory history;  // of every pace, so it goes on when the timer starts over
    DebugPanel panel;
    DayLength gameLength = {0.0, 0.0};
    ULONGLONG gameLengthAt = 0;
    State state = State::Waiting;
    std::string status;
    float loggedCorrection = 1.0f;
    ULONGLONG checkAt = 0;
    for (;;) {
        const ULONGLONG now = GetTickCount64();
        if (now >= checkAt) {  // with the readout the loop runs every frame, but this doesn't have to
            checkAt = now + kPollMs;
            state = g_rate.update(g_clock, g_settings);
            const std::string newStatus = describe(state, g_clock.hour());
            if (newStatus != status) {
                status = newStatus;
                if (state == State::OtherMod || state == State::Failed) problem(status);
                else log(status);
                timer.restart();
                pace.reset();
                live.restart();
            }
            // Keeps it to the pace set: whatever the game's sums leave over is corrected, half at a time.
            if (state == State::Applied && pace.update(now, g_clock.msOfDay())) {
                g_rate.correct(pace.secondsPerMinute(), targetSeconds(g_settings, g_clock.hour()));
                const float c = g_rate.correction();
                if (std::fabs(c / loggedCorrection - 1.0f) > 0.01f) {
                    char text[96];
                    snprintf(text, sizeof text, "measured %.3f s per game minute, correction now x%.3f",
                             pace.secondsPerMinute(), c);
                    log(text);
                    loggedCorrection = c;
                }
            }
            saveIfDue(false);
        }
        if (state != State::Waiting && timer.update(g_clock.minute(), now) &&
            timer.count() == MinuteTimer::kMaxSamples) {  // once after each change of pace
            char text[64];
            snprintf(text, sizeof text, "measured: 1 game minute = %.2f s", timer.secondsPerMinute(MinuteTimer::kMaxSamples));
            log(text);
        }
        if (g_settings.debug) {
            const int hour = g_clock.hour();
            if (state == State::Waiting || hour < 0) live.reset();
            else live.update(preciseMs(), g_clock.msOfDay());
            const float measured = live.frozen() ? 0.0f : static_cast<float>(live.secondsPerMinute());
            const float target = state == State::Applied ? targetSeconds(g_settings, hour) : 0.0f;
            if (state != State::Waiting && history.update(hour, g_clock.minute(), measured, target))
                panel.setHistory(history);
            panel.setNow(std::fmod(g_clock.msOfDay(), 60000.0) / 60000.0, measured, target);
            if (now + kPollMs == checkAt) {
                if (state != State::Waiting && state != State::Applied && now >= gameLengthAt) {
                    gameLength = gameDay(g_clock);
                    gameLengthAt = now + kGameDayEveryMs;
                }
                const Phase phase = g_clock.inCutscene()  ? Phase::Cutscene
                                    : g_clock.onMission() ? Phase::Mission
                                                          : Phase::Freeroam;
                panel.set(state, phase, g_settings, hour, g_clock.minute(), g_clock.second(), live, gameLength);
            }
            panel.draw();
        }
        vh.scriptWait(g_settings.debug ? 0 : kPollMs);
    }
}

void scriptMain() {
    run();
    for (;;) vh.scriptWait(1000);  // couldn't start: a script must not return
}

}  // namespace
}  // namespace steadytime

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID reserved) {
    using namespace steadytime;
    if (reason == DLL_PROCESS_ATTACH) {
        if (!vh.load()) return FALSE;
        g_module = module;
        vh.scriptRegister(module, scriptMain);
    } else if (reason == DLL_PROCESS_DETACH && !reserved) {  // not when the game exits
        vh.scriptUnregister(module);
    }
    return TRUE;
}
