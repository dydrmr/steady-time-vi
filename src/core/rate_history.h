// How long each of the last game minutes lasted in real time, for the chart.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>

namespace steadytime {

class RateHistory {
public:
    static constexpr int kMinutes = 120;
    using Values = std::array<float, kMinutes>;  // oldest first, real seconds; 0 = not known

    // Call often, with the pace the mod sets now (0: none). True when the history changed. Minutes the clock jumped
    // over (sleeping, loading) are left open.
    bool update(int hour, int minute, unsigned long long nowMs, float target);
    // Without lone peaks: a pause makes one minute look long.
    Values smoothed() const;
    // The pace set during each minute; 0: none.
    const Values& targets() const { return targets_; }

private:
    void push(float seconds, float target);

    Values values_ = {};
    Values targets_ = {};
    float target_ = 0.0f;  // during the minute now
    int last_ = -1;  // minute of the day
    unsigned long long changedAt_ = 0;
    bool timing_ = false;
};

// The round top of an axis from 0 that has room for VALUE.
float axisTop(float value);

}  // namespace steadytime
