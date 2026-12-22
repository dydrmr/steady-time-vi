// SPDX-License-Identifier: GPL-3.0-or-later
#include "clock_rate.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace steadytime {

float cleanSeconds(float seconds) {
    if (!(seconds > 0.0f)) return kDefaultSeconds;  // NaN too
    return std::clamp(seconds, kMinSeconds, kMaxSeconds);
}

bool parseSeconds(const std::string& text, float& out) {
    size_t i = text.find_first_not_of(" \t");
    if (i == std::string::npos) return false;
    double value = 0.0, unit = 0.0;  // unit: 0 before the point
    bool digits = false;
    for (; i < text.size(); i++) {
        const char c = text[i];
        if (c >= '0' && c <= '9') {
            digits = true;
            if (unit == 0.0) value = value * 10 + (c - '0');
            else value += (c - '0') * (unit /= 10);
        } else if ((c == '.' || c == ',') && unit == 0.0) {
            unit = 1.0;
        } else if (c == ' ' || c == '\t' || c == ';' || c == '\r') {
            break;
        } else {
            return false;
        }
    }
    if (!digits) return false;
    out = static_cast<float>(value);
    return true;
}

std::string secondsText(float seconds) {
    char text[32];
    snprintf(text, sizeof text, "%.2f", static_cast<double>(seconds));
    std::string s = text;
    std::replace(s.begin(), s.end(), ',', '.');
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
    return s;
}

bool isDay(int hour) { return hour >= kDayStartHour && hour < kNightStartHour; }

float targetSeconds(const Settings& s, int hour) { return cleanSeconds(isDay(hour) ? s.daySeconds : s.nightSeconds); }

float scaleFor(float seconds, int msPerGameMinute, float todScale) {
    return static_cast<float>(msPerGameMinute) / (todScale * seconds * 1000.0f);
}

State ClockRate::update(GameClock& game, const Settings& settings) {
    const int hour = game.hour();
    if (hour < 0 || hour > 23) return State::Waiting;

    float current = 0.0f;
    if (!game.readScale(current)) return State::Failed;

    // The game puts its own 1.0 back when a session starts. Any value that is neither that nor ours belongs to
    // another mod.
    const bool oursNow = ours_ && current == written_;
    if (!oursNow && current != kGameScale) {
        ours_ = false;
        return State::OtherMod;
    }

    const bool mission = settings.enabled && game.onMission();
    const bool cutscene = settings.enabled && !mission && game.inCutscene();
    float wanted = kGameScale;
    if (settings.enabled && !mission && !cutscene) {
        const int ms = game.msPerGameMinute();
        const float tod = game.todScale(static_cast<float>(game.dayFraction()));
        wanted = scaleFor(targetSeconds(settings, hour), ms, tod) * trim_;
        if (ms <= 0 || !std::isfinite(wanted) || !(wanted > 0.0f)) {
            release(game);
            return State::Failed;
        }
    }
    if (current != wanted) {
        if (!game.writeScale(wanted)) return State::Failed;
        written_ = wanted;
    }
    ours_ = wanted != kGameScale;
    if (!settings.enabled) return State::AsGame;
    if (mission) return State::OnMission;
    return cutscene ? State::InCutscene : State::Applied;
}

void ClockRate::release(GameClock& game) {
    float current = 0.0f;
    if (ours_ && game.readScale(current) && current == written_) game.writeScale(kGameScale);
    ours_ = false;
}

void ClockRate::correct(double measured, double wanted) {
    if (!(measured > 0.0) || !(wanted > 0.0)) return;
    const double ratio = measured / wanted;  // over 1: the clock is too slow
    if (std::fabs(ratio - 1.0) < 0.003) return;
    // Half the way at a time, so one odd measurement can't throw it.
    trim_ = std::clamp(static_cast<float>(trim_ * std::sqrt(ratio)), 0.5f, 2.0f);
}

bool PaceMeter::update(unsigned long long realMs, double gameMs) {
    constexpr double kDayMs = 86400000.0;
    if (!started_) {
        started_ = true;
        lastReal_ = realMs;
        lastGame_ = gameMs;
        spanReal_ = spanGame_ = 0.0;
        return false;
    }
    const double real = static_cast<double>(realMs - lastReal_);
    double game = gameMs - lastGame_;
    if (game < -kDayMs / 2) game += kDayMs;  // midnight
    lastReal_ = realMs;
    lastGame_ = gameMs;
    // Not called for half a second (paused, loading), a stopped clock, the clock set back or forward.
    if (real > 500.0 || !(game > 0.0) || game > 3600000.0) {
        spanReal_ = spanGame_ = 0.0;
        return false;
    }
    spanReal_ += real;
    spanGame_ += game;
    if (spanGame_ < 60000.0 || spanReal_ < 5000.0) return false;
    result_ = spanReal_ / 1000.0 / (spanGame_ / 60000.0);
    spanReal_ = spanGame_ = 0.0;
    return true;
}

void MinuteTimer::restart() {
    lastMinute_ = -1;
    timing_ = false;
    count_ = 0;
}

bool MinuteTimer::update(int minute, unsigned long long nowMs) {
    if (minute == lastMinute_) return false;
    const bool next = lastMinute_ >= 0 && minute == (lastMinute_ + 1) % 60;
    // The first minute seen had already begun, and a jump (sleeping, loading) says nothing.
    const bool timed = next && timing_;
    if (timed) samples_[count_++ % kMaxSamples] = static_cast<double>(nowMs - changedAt_);
    timing_ = next;
    lastMinute_ = minute;
    changedAt_ = nowMs;
    return timed;
}

double MinuteTimer::secondsPerMinute(int minutes) const {
    const int n = std::min({minutes, count_, kMaxSamples});
    if (n <= 0) return 0.0;
    double last[kMaxSamples];
    for (int i = 0; i < n; i++) last[i] = samples_[(count_ - 1 - i) % kMaxSamples];
    std::sort(last, last + n);
    return last[(n - 1) / 2] / 1000.0;
}

DayLength settingsDay(const Settings& s) {
    return {cleanSeconds(s.daySeconds) * kDayMinutes, cleanSeconds(s.nightSeconds) * static_cast<double>(kNightMinutes)};
}

DayLength gameDay(GameClock& game) {
    const int ms = game.msPerGameMinute();
    DayLength d = {0.0, 0.0};
    if (ms <= 0) return d;
    for (int m = 0; m < 24 * 60; m++) {
        const float tod = game.todScale((static_cast<float>(m) + 0.5f) / (24 * 60));
        if (!(tod > 0.0f)) return {0.0, 0.0};
        (isDay(m / 60) ? d.daySeconds : d.nightSeconds) += ms / 1000.0 / tod;
    }
    return d;
}

std::string durationText(double seconds) {
    if (seconds < 59.5) return std::to_string(std::lround(seconds)) + " s";
    const long minutes = std::lround(seconds / 60.0);
    if (minutes < 60) return std::to_string(minutes) + " min";
    return std::to_string(minutes / 60) + " h " + std::to_string(minutes % 60) + " min";
}

}  // namespace steadytime
