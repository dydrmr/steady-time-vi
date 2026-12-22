// SPDX-License-Identifier: GPL-3.0-or-later
#include "rate_history.h"

#include <algorithm>
#include <cmath>

namespace slowerdays {

void RateHistory::push(float seconds, float target) {
    std::copy(values_.begin() + 1, values_.end(), values_.begin());
    std::copy(targets_.begin() + 1, targets_.end(), targets_.begin());
    values_.back() = seconds;
    targets_.back() = target;
}

bool RateHistory::update(int hour, int minute, unsigned long long nowMs, float target) {
    constexpr int kDay = 24 * 60;
    const int now = hour * 60 + minute;
    if (now == last_) {
        target_ = target;
        return false;
    }
    const int passed = last_ < 0 ? 0 : (now - last_ + kDay) % kDay;
    const bool next = passed == 1;
    // The first minute after the start or a jump had already begun when it was first seen.
    if (next) push(timing_ ? static_cast<float>(nowMs - changedAt_) / 1000.0f : 0.0f, target_);
    else
        for (int i = 0; i < std::min(passed, kMinutes); i++) push(0.0f, 0.0f);
    target_ = target;
    timing_ = next;
    last_ = now;
    changedAt_ = nowMs;
    return passed > 0;
}

RateHistory::Values RateHistory::smoothed() const {
    Values out = {};
    for (int i = 0; i < kMinutes; i++) {
        if (values_[i] <= 0.0f) continue;
        // The median of a minute and its neighbours; for the newest, of the last three. Of two, the shorter.
        const int from = i == kMinutes - 1 ? i - 2 : i - 1;
        float near[3];
        int n = 0;
        for (int k = from; k < from + 3; k++)
            if (k >= 0 && k < kMinutes && values_[k] > 0.0f) near[n++] = values_[k];
        std::sort(near, near + n);
        out[i] = near[(n - 1) / 2];
    }
    return out;
}

float axisTop(float value) {
    if (!(value > 0.0f)) return 1.0f;
    const float unit = std::pow(10.0f, std::floor(std::log10(value)));
    for (float step : {1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f})
        if (value * 1.05f <= step * unit) return step * unit;
    return 10.0f * unit * (value * 1.05f <= 10.0f * unit ? 1.0f : 2.0f);
}

}  // namespace slowerdays
