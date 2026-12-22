// SPDX-License-Identifier: GPL-3.0-or-later
#include "game_clock.h"

#include "vicehook_api.h"

namespace steadytime {
namespace {

constexpr uint32_t kSupportedBuild = 1794606036;  // the game's PE timestamp: Xbox Series 1.0.2.1

// All found by lagman (Dynamic Weather & Seasons). The game's clock lasts, for one game minute,
//     ms per game minute / (time-of-day scale * minute scale)
// The time-of-day scale follows a curve through the day; the minute scale is 1 from the start of a session, is not
// saved, and nothing else in the game writes it.
constexpr uintptr_t kMinuteScale = 0x7F028E0;      // float
constexpr uintptr_t kOnMission = 0x9E40E38;        // byte, not 0 while a mission is on
constexpr uintptr_t kClock = 0xAB5CDC0;            // DateTime
constexpr uintptr_t kGetMsPerGameMinute = 0x3639B0;   // int ()
constexpr uintptr_t kGetTimeScaleForTod = 0x4345340;  // float (float fraction of the day)

// BOOL (): a story cutscene is playing. Unnamed in ViceHook's list; VISE's research calls it
// ANIMSCENE::_IS_CUTSCENE_PLAYING and saw it true for the length of each cutscene (github.com/letilav0/VISE).
constexpr uint64_t kIsCutscenePlaying = 0x5729033625EDA6F2;

void* gameAddress(uintptr_t offset) { return static_cast<char*>(vh.getGameBase()) + offset; }

}  // namespace

bool ViceHookClock::buildSupported() { return vh.getGameVersion() == kSupportedBuild && vh.getGameBase(); }

bool ViceHookClock::attach() {
    float scale = 0.0f;
    unsigned char byte = 0;
    DateTime clock = {};
    unsigned char code[2] = {};
    // The scale is written back as it is, to check that it can be written.
    if (!vh.memRead(gameAddress(kMinuteScale), &scale, sizeof scale) ||
        !vh.memWrite(gameAddress(kMinuteScale), &scale, sizeof scale) ||
        !vh.memRead(gameAddress(kOnMission), &byte, sizeof byte) ||
        !vh.memRead(gameAddress(kClock), &clock, sizeof clock) ||
        !vh.memRead(gameAddress(kGetMsPerGameMinute), code, sizeof code) ||
        !vh.memRead(gameAddress(kGetTimeScaleForTod), code, sizeof code))
        return false;
    scale_ = static_cast<volatile float*>(gameAddress(kMinuteScale));
    onMission_ = static_cast<const volatile unsigned char*>(gameAddress(kOnMission));
    clock_ = static_cast<const volatile DateTime*>(gameAddress(kClock));
    msPerGameMinute_ = reinterpret_cast<int(__stdcall*)()>(gameAddress(kGetMsPerGameMinute));
    todScale_ = reinterpret_cast<float(__stdcall*)(float)>(gameAddress(kGetTimeScaleForTod));
    cutsceneNative_ = vh.nativeExists(kIsCutscenePlaying);
    return true;
}

bool ViceHookClock::valid() const {
    return clock_->year >= 1970 && clock_->year < 2600 && clock_->hour >= 0 && clock_->hour < 24 &&
           clock_->minute >= 0 && clock_->minute < 60 && clock_->second >= 0 && clock_->second < 60 &&
           clock_->ms >= 0 && clock_->ms < 1000;
}

int ViceHookClock::hour() { return valid() ? clock_->hour : -1; }
int ViceHookClock::minute() { return valid() ? clock_->minute : -1; }
int ViceHookClock::second() { return valid() ? clock_->second : -1; }

double ViceHookClock::msOfDay() {
    if (!valid()) return 0.0;
    return ((clock_->hour * 60.0 + clock_->minute) * 60.0 + clock_->second) * 1000.0 + clock_->ms;
}

double ViceHookClock::dayFraction() { return msOfDay() / 86400000.0; }
bool ViceHookClock::onMission() { return *onMission_ != 0; }

bool ViceHookClock::inCutscene() {
    if (!cutsceneNative_) return false;
    vh.nativeInit(kIsCutscenePlaying);
    return (vh.nativeCall()[0] & 0xFF) != 0;  // a BOOL: only the low byte counts
}

int ViceHookClock::msPerGameMinute() { return msPerGameMinute_(); }
float ViceHookClock::todScale(float fraction) { return todScale_(fraction); }

bool ViceHookClock::readScale(float& out) {
    out = *scale_;
    return true;
}

bool ViceHookClock::writeScale(float value) {
    *scale_ = value;
    return true;
}

}  // namespace steadytime
