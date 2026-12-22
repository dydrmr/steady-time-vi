// The game's clock on GTA VI 1.0.2.1 (Xbox Series). Everything tied to that build is here.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

#include "../core/clock_rate.h"

namespace steadytime {

class ViceHookClock final : public GameClock {
public:
    static bool buildSupported();
    // Checks once that the addresses can be used. Call before the rest; false: they can't.
    bool attach();
    int hour() override;
    int minute();
    int second();
    double dayFraction() override;
    double msOfDay();
    bool onMission() override;
    bool inCutscene() override;  // calls a native: from the script only
    bool knowsCutscenes() const { return cutsceneNative_; }
    int msPerGameMinute() override;
    float todScale(float dayFraction) override;
    bool readScale(float& out) override;
    bool writeScale(float value) override;

private:
    struct DateTime {  // the game's clock
        int32_t weekday, day, month, year, hour, minute, second, ms;
    };
    bool valid() const;

    // In the game's own image, which stays mapped: checked once, then used directly. ViceHook's memRead and memWrite
    // ask Windows about the memory each time, which is too much for something used many times a second.
    volatile float* scale_ = nullptr;
    const volatile unsigned char* onMission_ = nullptr;
    const volatile DateTime* clock_ = nullptr;
    bool cutsceneNative_ = false;
    int(__stdcall* msPerGameMinute_)() = nullptr;
    float(__stdcall* todScale_)(float) = nullptr;
};

}  // namespace steadytime
