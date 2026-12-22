// The debug readout (Debug=1): a small panel in the upper right corner.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <string>
#include <vector>

#include "../core/clock_rate.h"
#include "../core/rate_history.h"

namespace steadytime {

enum class Phase { Freeroam, Mission, Cutscene };

class DebugPanel {
public:
    // New contents; cheap when nothing changed.
    // PHASE: what the game is doing, also when the mod is off. NOWMS: the real time.
    void set(State state, Phase phase, const Settings& settings, int hour, int minute, int second, const LiveRate& rate,
             unsigned long long nowMs);
    void setHistory(const RateHistory& history);
    // The right end of the chart, every frame: how much of the game minute has passed (0 to 1), and the pace measured
    // and set now, 0 for none.
    void setNow(double minuteFraction, float seconds, float target);
    // Every frame.
    void draw() const;

private:
    struct Row {
        const char* label;
        std::string value;
        bool operator==(const Row&) const = default;
    };
    using Rows = std::vector<Row>;

    std::string measuredDay(State state, const LiveRate& live, unsigned long long nowMs);
    void measure();
    void setAxis(float top);
    void drawChart(float left, float right, float top) const;

    Rows rows_ = {};
    std::string measuredDay_;
    unsigned long long measuredDayAt_ = 0;
    float width_ = 0.0f;
    RateHistory::Values history_ = {};
    RateHistory::Values targets_ = {};
    float fraction_ = 0.0f, nowSeconds_ = 0.0f, nowTarget_ = 0.0f;
    float axisTop_ = 0.0f;  // 0: no history yet
    std::string topLabel_, middleLabel_;
    float axisWidth_ = 0.0f;  // of the two labels
};

}  // namespace steadytime
