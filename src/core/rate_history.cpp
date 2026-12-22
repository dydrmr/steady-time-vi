// SPDX-License-Identifier: GPL-3.0-or-later
#include "rate_history.h"

#include <algorithm>
#include <cmath>

namespace steadytime {

void RateHistory::push(float seconds, float target) {
    std::copy(values_.begin() + 1, values_.end(), values_.begin());
    std::copy(targets_.begin() + 1, targets_.end(), targets_.begin());
    values_.back() = seconds;
    targets_.back() = target;
}

bool RateHistory::update(int hour, int minute, float seconds, float target) {
    constexpr int kDay = 24 * 60;
    const int now = hour * 60 + minute;
    const int passed = last_ < 0 ? 0 : (now - last_ + kDay) % kDay;
    if (passed == 1) push(seconds, target_);
    else
        for (int i = 0; i < std::min(passed, kMinutes); i++) push(0.0f, 0.0f);
    target_ = target;
    last_ = now;
    return passed > 0;
}

float axisTop(float value) {
    if (!(value > 0.0f)) return 1.0f;
    const float unit = std::pow(10.0f, std::floor(std::log10(value)));
    for (float step : {1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f})
        if (value * 1.05f <= step * unit) return step * unit;
    return 10.0f * unit * (value * 1.05f <= 10.0f * unit ? 1.0f : 2.0f);
}

}  // namespace steadytime
