// Steady Time: keeps the game's clock at a pace of its own. Knows nothing about GTA VI or ViceHook.
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Based on the day and night length option of Dynamic Weather & Seasons by lagman (kGierek).
#pragma once
#include <string>

namespace steadytime {

constexpr int kDayStartHour = 6;     // day: 06:00 to 20:00
constexpr int kNightStartHour = 20;  // night: 20:00 to 06:00
constexpr int kDayMinutes = (kNightStartHour - kDayStartHour) * 60;
constexpr int kNightMinutes = 24 * 60 - kDayMinutes;

constexpr float kMinSeconds = 0.1f;  // real seconds per game minute
constexpr float kMaxSeconds = 3600.0f;
constexpr float kDefaultSeconds = 4.0f;

constexpr float kGameScale = 1.0f;  // the clock scale the game itself uses

struct Settings {
    bool enabled = true;
    float daySeconds = kDefaultSeconds;  // real seconds one game minute lasts; 60 = real time
    float nightSeconds = kDefaultSeconds;
    bool debug = false;
};

// A value from the ini or the menu, made safe: not a number, 0 and less are the default.
float cleanSeconds(float seconds);
// "4", "0.5", "1.25": a point, whatever the language settings. False: not a number.
bool parseSeconds(const std::string& text, float& out);
std::string secondsText(float seconds);

bool isDay(int hour);
float targetSeconds(const Settings& settings, int hour);
// The game's clock lasts msPerGameMinute / (todScale * scale) ms for a game minute; the scale that makes it SECONDS.
float scaleFor(float seconds, int msPerGameMinute, float todScale);

// What the mod needs from the game. The only part that has to change for another build or platform.
class GameClock {
public:
    virtual ~GameClock() = default;
    virtual int hour() = 0;              // 0 to 23; anything else: no clock yet
    virtual double dayFraction() = 0;    // 0 at 00:00, to 1 at 24:00
    virtual bool onMission() = 0;
    virtual bool inCutscene() = 0;
    virtual int msPerGameMinute() = 0;   // the game's base length of a game minute
    virtual float todScale(float dayFraction) = 0;  // the game's own pace at that time of day: 2 = twice as fast
    virtual bool readScale(float& out) = 0;
    virtual bool writeScale(float value) = 0;
};

enum class State {
    Waiting,    // no clock yet
    AsGame,     // switched off: the clock runs at the game's own pace
    OnMission,  // a mission is active: the game's own pace until it ends
    InCutscene, // a cutscene is playing outside a mission: the same
    Applied,    // the clock runs at our pace
    OtherMod,   // something else set the clock's speed: left alone
    Failed,     // the clock can't be read or changed
};

class ClockRate {
public:
    // Call often: the game's pace changes all through the day, so the scale is set again each time.
    State update(GameClock& game, const Settings& settings);
    // Gives the clock back to the game, if it is ours.
    void release(GameClock& game);
    // A measured pace against the wanted one. Moves a small correction so the two meet; for any difference between
    // the game's sums and ours.
    void correct(double measuredSeconds, double wantedSeconds);
    float correction() const { return trim_; }

private:
    bool ours_ = false;
    float written_ = kGameScale;
    float trim_ = 1.0f;
};

// Times the game's clock as it runs, to millisecond precision: real seconds per game minute.
class PaceMeter {
public:
    void reset() { started_ = false; }
    // Call often. True when a new value is ready (at least one game minute and 5 real seconds measured).
    // A pause, a time skip or a stopped clock starts it over.
    bool update(unsigned long long realMs, double gameMsOfDay);
    double secondsPerMinute() const { return result_; }

private:
    bool started_ = false;
    unsigned long long lastReal_ = 0;
    double lastGame_ = 0.0;
    double spanReal_ = 0.0, spanGame_ = 0.0;
    double result_ = 0.0;
};

// The pace right now, for the readout: real seconds per game minute over the last second, and whether the clock stands
// still. PaceMeter is slower and steadier, for the correction.
class LiveRate {
public:
    void reset() { *this = LiveRate(); }
    // Measures afresh, after a change of pace. The last value stays until there is a new one.
    void restart() { count_ = 0; }
    // Call every frame.
    void update(double realMs, double gameMsOfDay);
    // The clock is held at one time (some missions do that).
    bool frozen() const { return frozen_; }
    // 0 before the first value.
    double secondsPerMinute() const { return result_; }

private:
    struct Sample {
        double real, game;
    };
    void begin(double realMs, double gameMs);

    static constexpr int kMaxSamples = 32;
    Sample samples_[kMaxSamples] = {};  // oldest first; the clock had moved on at each
    int count_ = 0;                     // 0: start over at the next update
    Sample moved_ = {};                 // when the clock last moved on, and to where
    double game_ = 0.0;                 // the clock then, counted on past midnight
    double lastReal_ = 0.0;             // the last update
    double resultAt_ = 0.0;
    double result_ = 0.0;
    bool running_ = false;  // the clock has moved on since the start; timed from the first move
    bool frozen_ = false;
};

// Measures how long a game minute lasts in real time, over the last few minutes.
class MinuteTimer {
public:
    static constexpr int kMaxSamples = 9;

    void restart();
    // Call often. True when a whole game minute has just been timed.
    bool update(int minute, unsigned long long nowMs);
    // Whole minutes timed since restart().
    int count() const { return count_; }
    // Real seconds per game minute: the median of the last `minutes` (at most kMaxSamples), so a pause during one of
    // them doesn't count. 0 before the first.
    double secondsPerMinute(int minutes) const;

private:
    int lastMinute_ = -1;
    unsigned long long changedAt_ = 0;
    bool timing_ = false;
    int count_ = 0;
    double samples_[kMaxSamples] = {};  // a ring, in ms
};

// How long the day and the night last in real time.
struct DayLength {
    double daySeconds, nightSeconds;
};
DayLength settingsDay(const Settings& settings);
// At the game's own pace: its curve, minute by minute.
DayLength gameDay(GameClock& game);
// "45 s", "56 min", "1 h 36 min"
std::string durationText(double seconds);

}  // namespace steadytime
