#include <cmath>
#include <cstdio>
#include "../src/core/clock_rate.h"
#include "../src/core/rate_history.h"
using namespace steadytime;
static int fails;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); fails++; } } while (0)
struct Fake : GameClock {
    int h = 12, writes = 0, ms = 2000; float s = 1, tod = 1.25f; bool ok = true, mission = false, cutscene = false;
    int hour() override { return h; }
    double dayFraction() override { return h / 24.0; }
    bool onMission() override { return mission; }
    bool inCutscene() override { return cutscene; }
    int msPerGameMinute() override { return ms; }
    float todScale(float) override { return tod; }
    bool readScale(float& o) override { o = s; return ok; }
    bool writeScale(float v) override { writes++; s = v; return ok; }
};
int main() {
    CHECK(cleanSeconds(0) == 4 && cleanSeconds(-5) == 4 && cleanSeconds(NAN) == 4 && cleanSeconds(.01f) == .1f);
    CHECK(cleanSeconds(9999) == 3600 && cleanSeconds(2.5f) == 2.5f);
    float v = 0;
    CHECK(parseSeconds("4", v) && v == 4 && parseSeconds(" 0.5 ; half", v) && v == .5f && parseSeconds("1,25", v) && v == 1.25f);
    CHECK(parseSeconds("60", v) && v == 60 && !parseSeconds("", v) && !parseSeconds("fast", v) && !parseSeconds("1.2.3", v) && !parseSeconds(".", v));
    CHECK(secondsText(4) == "4" && secondsText(.5f) == "0.5" && secondsText(1.25f) == "1.25" && secondsText(60) == "60");
    CHECK(!isDay(5) && isDay(6) && isDay(19) && !isDay(20) && !isDay(0));
    CHECK(std::fabs(scaleFor(4, 2000, 1.25f) - 0.4f) < 1e-6);  // 2000 / (1.25 * 4000)
    Settings st; st.daySeconds = 4; st.nightSeconds = 1;
    { Fake g; ClockRate r;
      CHECK(r.update(g, st) == State::Applied && std::fabs(g.s - .4f) < 1e-6);
      r.update(g, st); CHECK(g.writes == 1);                        // writes only when it changes
      g.tod = .5f; r.update(g, st); CHECK(std::fabs(g.s - 1) < 1e-6);  // follows the game's curve
      g.h = 20; r.update(g, st); CHECK(std::fabs(g.s - 4) < 1e-6);     // night: 2000 / (0.5 * 1000)
      g.s = 1; r.update(g, st); CHECK(std::fabs(g.s - 4) < 1e-6);      // new session
      g.mission = true; CHECK(r.update(g, st) == State::OnMission && g.s == 1);
      g.cutscene = true; CHECK(r.update(g, st) == State::OnMission && g.s == 1);     // a mission's own cutscene
      g.mission = false; CHECK(r.update(g, st) == State::InCutscene && g.s == 1);
      g.cutscene = false; CHECK(r.update(g, st) == State::Applied && std::fabs(g.s - 4) < 1e-6);
      Settings off = st; off.enabled = false;
      CHECK(r.update(g, off) == State::AsGame && g.s == 1);
      r.update(g, st); g.s = 0.7f;                                    // another mod takes over
      CHECK(r.update(g, st) == State::OtherMod && g.s == 0.7f);
      r.release(g); CHECK(g.s == 0.7f);
      g.s = 1; CHECK(r.update(g, st) == State::Applied);             // and lets go
      r.release(g); CHECK(g.s == 1); }
    { Fake g; ClockRate r; g.h = -1; CHECK(r.update(g, st) == State::Waiting && g.writes == 0);
      g.h = 12; g.s = NAN; CHECK(r.update(g, st) == State::OtherMod && g.writes == 0);
      g.s = 1; g.tod = 0; CHECK(r.update(g, st) == State::Failed && g.s == 1);
      g.tod = 1; g.ms = 0; CHECK(r.update(g, st) == State::Failed && g.s == 1);
      g.ms = 2000; g.ok = false; CHECK(r.update(g, st) == State::Failed); }
    { Fake g; ClockRate r; g.tod = 1; r.update(g, st); CHECK(std::fabs(g.s - .5f) < 1e-6);
      double real = 4.4;  // the game is 10% slower than its sums: the correction meets it
      for (int i = 0; i < 12; i++) { r.correct(real, 4); r.update(g, st); real = 4.4 / r.correction(); }
      CHECK(std::fabs(real / 4 - 1) < .004 && std::fabs(g.s - .55f) < .003);
      r.correct(400, 4); CHECK(r.correction() <= 2); r.correct(0, 4); r.correct(4, 0); CHECK(r.correction() <= 2); }
    { PaceMeter p; unsigned long long t = 1000; double g = 86400000.0 - 30000;  // over midnight
      int got = 0; double last = 0;
      for (int i = 0; i < 200; i++) { if (p.update(t, g)) { got++; last = p.secondsPerMinute(); } t += 100; g += 1500; if (g >= 86400000.0) g -= 86400000.0; }
      CHECK(got >= 3 && std::fabs(last - 4) < 1e-6);  // 100 ms for 1.5 game s: 4 s a game minute
      p.reset(); got = 0;
      for (int i = 0; i < 49; i++) { got += p.update(t, g); t += 100; g += 1500; }
      t += 3000; got += p.update(t, g);              // a pause
      for (int i = 0; i < 30; i++) { got += p.update(t, g); t += 100; g += 1500; }
      CHECK(got == 0);                               // started over: not 5 s yet
      for (int i = 0; i < 30; i++) { got += p.update(t, g); t += 100; }  // a stopped clock
      CHECK(got == 0); g += 7200000; CHECK(!p.update(t, g));  // a time skip
    }
    { LiveRate r; double t = 1000, g = 86400000.0 - 20000;  // over midnight
      // MS of frames of 16 ms, at SECONDS per game minute (0: stopped).
      auto run = [&](double ms, double seconds) {
          for (double end = t + ms; t < end;) { t += 16; if (seconds > 0) g = std::fmod(g + 16 * 60 / seconds, 86400000.0); r.update(t, std::floor(g)); } };
      auto near = [&](double s) { return !r.frozen() && std::fabs(r.secondsPerMinute() / s - 1) < .005; };
      r.update(t, g); run(300, 8); CHECK(r.secondsPerMinute() == 0 && !r.frozen());
      run(300, 8); CHECK(near(8)); run(4000, 8); CHECK(near(8));
      run(1300, 2); CHECK(near(2));                          // a new pace within its window
      r.restart(); CHECK(near(2)); run(600, 8); CHECK(near(8));  // or sooner, when told
      run(1400, 0); CHECK(near(8));                          // the last value until it is surely frozen
      run(200, 0); CHECK(r.frozen()); r.restart(); run(200, 0); CHECK(r.frozen());
      t += 5000; run(200, 0); CHECK(r.frozen());             // paused meanwhile
      g += 7200000; run(200, 0); CHECK(r.frozen());          // held at another time
      run(600, 8); CHECK(near(8));
      t += 5000; run(100, 8); CHECK(near(8)); run(1000, 8); CHECK(near(8));  // a pause
      g = 36000000; run(100, 8); CHECK(near(8)); run(1000, 8); CHECK(near(8));  // the clock set
      for (int i = 0; i < 200; i++) { t += 16; r.update(t, g + (i % 2) * 120); }  // held by setting it back each time
      CHECK(r.frozen());
      g += 120; run(4000, 3600); CHECK(!r.frozen() && std::fabs(r.secondsPerMinute() / 3600 - 1) < .1);  // the slowest: 17 ms a second
      run(2000, .1); CHECK(near(.1)); }                      // the fastest
    { LiveRate r; double g = 0;                              // a clock that moves in whole seconds, one a second
      for (double t = 0; t < 10000; t += 16) { r.update(t, std::floor(t / 1000) * 1000 + g); CHECK(!r.frozen()); }
      CHECK(std::fabs(r.secondsPerMinute() / 60 - 1) < .03); }
    { Fake g; g.tod = 2; DayLength d = gameDay(g); CHECK(std::fabs(d.daySeconds - 840) < 1e-6 && std::fabs(d.nightSeconds - 600) < 1e-6);
      d = settingsDay(st); CHECK(d.daySeconds == 3360 && d.nightSeconds == 600);
      g.tod = 0; d = gameDay(g); CHECK(d.daySeconds == 0); }
    CHECK(durationText(45) == "45 s" && durationText(59.7) == "1 min" && durationText(3360) == "56 min");
    CHECK(durationText(3599) == "1 h 0 min" && durationText(5760) == "1 h 36 min");
    { MinuteTimer t; unsigned long long now = 0; int m = 55;
      auto minute = [&](int ms) { now += ms; m = (m + 1) % 60; return t.update(m, now); };
      t.update(m, now); CHECK(!minute(900) && t.count() == 0 && t.secondsPerMinute(3) == 0);
      CHECK(minute(4000) && t.secondsPerMinute(3) == 4);
      minute(60000); CHECK(t.secondsPerMinute(3) == 4); minute(4000); CHECK(t.secondsPerMinute(3) == 4); }
    { RateHistory h; unsigned long long now = 0; int m = 23 * 60 + 50; float target = 4;
      auto pass = [&](int ms, int by = 1) { now += ms; m = (m + by) % 1440; return h.update(m / 60, m % 60, now, target); };
      h.update(m / 60, m % 60, now, target); CHECK(!h.update(m / 60, m % 60, now + 5, target));
      pass(500); CHECK(h.smoothed()[119] == 0 && h.targets()[119] == 4);
      for (int i = 0; i < 20; i++) pass(i == 10 ? 60000 : 4000);
      auto v = h.smoothed(); CHECK(v[119] == 4 && v[100] == 4 && v[99] == 0);
      target = 0; pass(2000); CHECK(h.targets()[119] == 4);  // the minute that ended had 4 set
      pass(2000); CHECK(h.targets()[119] == 0);
      pass(100, 30); CHECK(h.smoothed()[119] == 0 && h.targets()[100] == 0);
      pass(100, 600); for (float x : h.smoothed()) CHECK(x == 0); }
    CHECK(axisTop(4) == 6 && axisTop(2) == 3 && axisTop(1.5f) == 2 && axisTop(9.9f) == 20 && axisTop(30) == 40);
    puts(fails ? "core: FAILED" : "core: ok"); return fails != 0;
}
