// SteadyTime.ini, beside ViceHook.dll.
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../core/clock_rate.h"

namespace steadytime {

// Writes the file with the defaults when there is none, or REPLACED one without the lengths in seconds.
Settings loadSettings(bool& replaced);
bool saveSettings(const Settings& settings);

}  // namespace steadytime
