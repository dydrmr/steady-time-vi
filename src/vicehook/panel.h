// The debug readout (Debug=1): a small panel in the upper right corner.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <array>
#include <string>

#include "../core/clock_rate.h"
#include "../core/rate_history.h"

namespace steadytime {

class DebugPanel {
public:
    // New contents; cheap when nothing changed.
    // GAME: how long the day lasts at the game's own pace.
    void set(State state, const Settings& settings, int hour, int minute, int second, const LiveRate& rate,
             const DayLength& game);
    void setHistory(const RateHistory& history);
    // Every frame.
    void draw() const;

private:
    struct Row {
        const char* label;
        std::string value;
        bool operator==(const Row&) const = default;
    };
    using Rows = std::array<Row, 6>;

    void measure();
    void drawChart(float left, float right, float top) const;

    Rows rows_ = {};
    float width_ = 0.0f;
    RateHistory::Values history_ = {};
    RateHistory::Values targets_ = {};
    float axisTop_ = 0.0f;  // 0: no history yet
    std::string topLabel_, middleLabel_;
    float axisWidth_ = 0.0f;  // of the two labels
};

}  // namespace steadytime
