// SPDX-License-Identifier: GPL-3.0-or-later
#include "panel.h"

#include <algorithm>
#include <cstdio>

#include "vicehook_api.h"

namespace steadytime {
namespace {

// Heights are fractions of the screen's height, widths of its width. Colours are 0xRRGGBBAA.
constexpr float kMarginX = 0.012f;
constexpr float kMarginY = 0.02f;
constexpr float kPadX = 0.005f;
constexpr float kPadY = 0.007f;
constexpr float kGapX = 0.010f;  // between the labels and the values
constexpr float kTitleHeight = 0.021f;
constexpr float kRowHeight = 0.020f;
constexpr float kTitleSize = 0.012f;
constexpr float kTextSize = 0.0108f;
constexpr float kSmallSize = 0.0092f;    // the chart's axes
constexpr float kFallbackWidth = 0.10f;  // until ViceHook can measure text
constexpr float kChartGap = 0.008f;      // above the chart
constexpr float kChartTitleHeight = 0.027f;
constexpr float kPlotHeight = 0.060f;
constexpr float kAxisHeight = 0.015f;  // the line of text under the plot
constexpr float kAxisGap = 0.003f;     // between the numbers and the plot
constexpr float kLineWidth = 0.0016f;
constexpr float kDividerHeight = 0.011f;  // the line between two sections, with its space
constexpr float kChartHeight = kChartGap + kChartTitleHeight + kPlotHeight + kAxisHeight;
constexpr uint32_t kBackground = 0x101418E6;  // 90%
constexpr uint32_t kAccent = 0xFFB347FF;
constexpr uint32_t kLine = 0xFFFFFF30;
constexpr uint32_t kLabel = 0xB8C0C8FF;
constexpr uint32_t kValue = 0xFFFFFFFF;
constexpr uint32_t kTarget = 0x8A96A4FF;  // the pace set, in the chart

constexpr char kTitle[] = "Steady Time";
// The rows: data read from the game, then the pace with the chart under it, then the lengths, the full day last.
constexpr size_t kPaceRow = 3, kLengthRow = 4;
constexpr unsigned long long kMeasuredDayEveryMs = 1000;

// ViceHook's font: the middle of the capitals is 0.71 x size below the y that drawText takes.
void textAt(const char* text, float x, float middle, float size, uint32_t colour, int align) {
    vh.drawText(text, x, middle - 0.71f * size, size, colour, align);
}

std::string paceText(State state, const Settings& s, int hour) {
    switch (state) {
        case State::Waiting: return "-";
        case State::OtherMod: return "Set by another mod";
        case State::Failed: return "Can't be changed";
        case State::OnMission:
        case State::InCutscene:
        case State::AsGame: return "Set by the game";
        case State::Applied: break;
    }
    return "Set by the user: " + secondsText(targetSeconds(s, hour)) + " s";
}

const char* phaseText(Phase phase) {
    switch (phase) {
        case Phase::Mission: return "Mission";
        case Phase::Cutscene: return "Cutscene";
        case Phase::Freeroam: break;
    }
    return "Freeroam";
}

}  // namespace

void DebugPanel::set(State state, Phase phase, const Settings& settings, int hour, int minute, int second,
                     const LiveRate& live, unsigned long long nowMs) {
    char clock[16] = "--:--:--", rate[32] = "Measuring...";
    if (state != State::Waiting) snprintf(clock, sizeof clock, "%02d:%02d:%02d", hour, minute, second);
    if (state != State::Waiting) {
        if (live.frozen()) snprintf(rate, sizeof rate, "Time frozen");
        else if (live.secondsPerMinute() > 0.0) snprintf(rate, sizeof rate, "%.2f s", live.secondsPerMinute());
    }
    Rows rows = {{"In-game time", clock},
                 {"Measured length of 1 minute", rate},
                 {"Game phase", state != State::Waiting ? phaseText(phase) : "-"},
                 {"Pace", paceText(state, settings, hour)}};
    if (state == State::Applied) {
        const DayLength d = settingsDay(settings);
        rows.push_back({"Day (06:00 to 20:00)", durationText(d.daySeconds)});
        rows.push_back({"Night (20:00 to 06:00)", durationText(d.nightSeconds)});
        rows.push_back({"Full day", durationText(d.daySeconds + d.nightSeconds)});
        measuredDayAt_ = 0;
    } else {  // the game's pace changes through the day, so only what it comes to now
        rows.push_back({"Full day", measuredDay(state, live, nowMs)});
    }
    if (rows == rows_ && width_ > 0.0f) return;
    rows_ = std::move(rows);
    measure();
}

// The full day at the pace measured now, once a second so that it can be read; at once when it starts or stops.
std::string DebugPanel::measuredDay(State state, const LiveRate& live, unsigned long long nowMs) {
    if (state == State::Waiting) return "-";
    if (live.frozen() || live.secondsPerMinute() <= 0.0) {
        measuredDayAt_ = 0;
        return live.frozen() ? "Time frozen" : "Measuring...";
    }
    if (measuredDayAt_ == 0 || nowMs - measuredDayAt_ >= kMeasuredDayEveryMs) {
        measuredDay_ = durationText(live.secondsPerMinute() * (kDayMinutes + kNightMinutes));
        measuredDayAt_ = nowMs;
    }
    return measuredDay_;
}

void DebugPanel::measure() {
    float label = 0.0f, value = 0.0f;
    for (const Row& r : rows_) {
        label = std::max(label, vh.getTextWidth(r.label, kTextSize));
        value = std::max(value, vh.getTextWidth(r.value.c_str(), kTextSize));
    }
    width_ = label > 0.0f ? label + kGapX + value + 2 * kPadX : 0.0f;
}

void DebugPanel::draw() const {
    const float w = width_ > 0.0f ? width_ : kFallbackWidth;
    const float h = kPadY * 2 + kTitleHeight + kRowHeight * static_cast<float>(rows_.size()) + kChartHeight +
                    kDividerHeight * 2;
    const float x = 1.0f - kMarginX - w;
    const float left = x + kPadX, right = x + w - kPadX;
    vh.drawRect(x, kMarginY, w, h, kBackground);
    vh.drawRect(x, kMarginY, w, 0.002f, kAccent);

    float y = kMarginY + kPadY;
    textAt(kTitle, left, y + kTitleHeight / 2, kTitleSize, kAccent, 0);
    y += kTitleHeight;
    for (size_t i = 0; i < rows_.size(); i++, y += kRowHeight) {
        if (i == kLengthRow) {
            drawChart(left, right, y + kChartGap);
            y += kChartHeight;
        }
        if (i == kPaceRow || i == kLengthRow) {
            vh.drawRect(left, y + kDividerHeight / 2, right - left, 0.001f, kLine);
            y += kDividerHeight;
        }
        const bool total = i + 1 == rows_.size();
        textAt(rows_[i].label, left, y + kRowHeight / 2, kTextSize, total ? kValue : kLabel, 0);
        textAt(rows_[i].value.c_str(), right, y + kRowHeight / 2, kTextSize, total ? kAccent : kValue, 2);
    }
}

void DebugPanel::setHistory(const RateHistory& history) {
    history_ = history.values();
    targets_ = history.targets();
    const float most = std::max({*std::max_element(history_.begin(), history_.end()),
                                 *std::max_element(targets_.begin(), targets_.end()), nowSeconds_, nowTarget_});
    setAxis(most > 0.0f ? axisTop(most) : 0.0f);
}

void DebugPanel::setNow(double minuteFraction, float seconds, float target) {
    fraction_ = static_cast<float>(minuteFraction);
    nowSeconds_ = seconds;
    nowTarget_ = target;
    // Only up; down again when a minute ends. So the axis doesn't flicker between two sizes.
    const float most = std::max(seconds, target);
    if (most > 0.0f && axisTop(most) > axisTop_) setAxis(axisTop(most));
}

void DebugPanel::setAxis(float top) {
    if (top == axisTop_) return;
    axisTop_ = top;
    char text[16];
    snprintf(text, sizeof text, "%g s", axisTop_);
    topLabel_ = text;
    snprintf(text, sizeof text, "%g s", axisTop_ / 2);
    middleLabel_ = text;
    axisWidth_ = std::max(vh.getTextWidth(topLabel_.c_str(), kSmallSize), vh.getTextWidth(middleLabel_.c_str(), kSmallSize));
}

// Real seconds per game minute over the last 120 game minutes. Now is at the right edge: the minutes that ended move
// left as this one passes.
void DebugPanel::drawChart(float left, float right, float top) const {
    textAt("Seconds per game minute", left, top + kRowHeight / 2, kTextSize, kLabel, 0);
    // Key, at the right: the measured line, and the pace set.
    const float keyY = top + kRowHeight / 2, keyLine = 0.008f, keyGap = 0.003f;
    const float setX = right - vh.getTextWidth("set", kSmallSize);
    textAt("set", right, keyY, kSmallSize, kLabel, 2);
    vh.drawLine(setX - keyGap - keyLine, keyY, setX - keyGap, keyY, kLineWidth, kTarget);
    const float plotTop = top + kChartTitleHeight, bottom = plotTop + kPlotHeight, middle = plotTop + kPlotHeight / 2;
    if (axisTop_ <= 0.0f) return textAt("Measuring...", (left + right) / 2, middle, kTextSize, kLabel, 1);

    const float plotLeft = left + axisWidth_ + kAxisGap, width = right - plotLeft;
    for (float y : {plotTop, middle, bottom}) vh.drawRect(plotLeft, y, width, 0.001f, kLine);
    textAt(topLabel_.c_str(), plotLeft - kAxisGap, plotTop, kSmallSize, kLabel, 2);
    textAt(middleLabel_.c_str(), plotLeft - kAxisGap, middle, kSmallSize, kLabel, 2);
    textAt("0", plotLeft - kAxisGap, bottom, kSmallSize, kLabel, 2);
    textAt("120 min ago", plotLeft, bottom + kAxisHeight / 2 + 0.002f, kSmallSize, kLabel, 0);
    textAt("now", right, bottom + kAxisHeight / 2 + 0.002f, kSmallSize, kLabel, 2);

    constexpr int kLast = RateHistory::kMinutes - 1;
    const float step = width / kLast;
    const auto xOf = [&](int i) { return right - step * (static_cast<float>(kLast - i) + fraction_); };  // its end
    const auto yOf = [&](float v) { return bottom - v / axisTop_ * kPlotHeight; };
    // A line that ends at the plot's left edge.
    const auto line = [&](float x1, float y1, float x2, float y2, uint32_t colour) {
        if (x2 < plotLeft) return;
        if (x1 < plotLeft) {
            y1 += (y2 - y1) * (plotLeft - x1) / (x2 - x1);
            x1 = plotLeft;
        }
        vh.drawLine(x1, y1, x2, y2, kLineWidth, colour);
    };
    // After the last minute that ended (kLast) comes the one now.
    for (int i = 0; i <= kLast + 1; i++) {  // the pace set, as steps under the measured line
        const float set = i > kLast ? nowTarget_ : targets_[i], before = i > 0 ? targets_[i - 1] : 0.0f;
        if (set <= 0.0f) continue;
        const float from = xOf(i - 1), to = i > kLast ? right : xOf(i);
        if (before > 0.0f && before != set) line(from, yOf(before), from, yOf(set), kTarget);
        line(from, yOf(set), to, yOf(set), kTarget);
    }
    for (int i = 0; i <= kLast + 1; i++) {
        const float value = i > kLast ? nowSeconds_ : history_[i], before = i > 0 ? history_[i - 1] : 0.0f;
        if (value <= 0.0f) continue;
        // After a gap: level, through the minute it was measured in.
        line(xOf(i - 1), yOf(before > 0.0f ? before : value), i > kLast ? right : xOf(i), yOf(value), kAccent);
    }
}

}  // namespace steadytime
