# Steady Time 1.0.0

A ViceHook plugin for GTA VI (build 1.0.2.1) that runs the game's clock at a steady pace of your choosing: how many real
seconds one game minute lasts, by day and by night. The game's own pace speeds up and slows down through the day;
Steady Time keeps it even. By default a game minute lasts 4 real seconds. During missions and cutscenes it steps aside
and the game sets the pace.

![Before: the game sets the pace, and a game minute shrinks from over 5 to 2.5 real seconds. After: Steady Time sets the pace, and every game minute lasts 2 seconds.](images/before-after.png)

> **Disclaimer:** This mod was created with [Claude Code](https://claude.com/claude-code), Anthropic's AI coding tool.

## Install

1. You need ViceHook 0.12.0 or newer.
2. Copy `SteadyTime.asi` and `SteadyTime.ini` into your mods folder, beside `ViceHook.dll`.

To remove it, delete both files. Nothing is written to your saves.

## Settings

In game: ViceMenu > Plugins > Steady Time. Changes work at once and are kept in `SteadyTime.ini`.

| Setting | Default | |
|---|---|---|
| Enabled | 1 | 0: the game's own pace |
| DaySecondsPerMinute | 4 | 06:00 to 20:00: real seconds per game minute. 60 = real time |
| NightSecondsPerMinute | 4 | 20:00 to 06:00, the same |
| Debug | 0 | 1: a readout in the upper right corner (below) |

From 0.1 to 3600, with a point for decimals (`2.5`). In the ini any value works; the menu offers a list
(0.5 to 60 s) plus the value from the ini.

| Seconds per game minute | Day (14 h) | Night (10 h) | Full day |
|---|---|---|---|
| 1 | 14 min | 10 min | 24 min |
| 4 | 56 min | 40 min | 1 h 36 min |
| 10 | 2 h 20 min | 1 h 40 min | 4 h |
| 60 | 14 h | 10 h | 24 h (real time) |

After editing `SteadyTime.ini` while the game runs, press Insert to reload plugins.

## Readout (Debug=1)

A small window in the upper right corner, in three sections.

Read from the game:

- **In-game time**, with seconds.
- **Measured length of 1 minute**: the real seconds a game minute takes now, measured over the last second. "Time
  frozen" while the game holds its clock, as some missions do.
- **Game phase**: Freeroam, Mission or Cutscene (also for a cutscene in a mission).

The pace:

- **Pace**: "Set by the user" with the seconds set, "Set by the game" (in a mission or cutscene, or with the mod off),
  "Set by another mod", or "Can't be changed" when the clock can't be read or written.
- A chart of the measured seconds per game minute over the last 120 game minutes, live at its right edge. The gray line
  is the pace set.

The lengths in real time:

- **Day**, **Night** and **Full day** at your settings.
- While the mod isn't setting the pace, only **Full day**: how long 24 hours would last at the pace measured now,
  updated once a second ("Time frozen" while the clock is held).

## Good to know

- Only the clock changes. The game itself, traffic and people run at normal speed.
- During a mission or a cutscene the mod is not active: the clock runs at the game's own pace until it ends.
- Anything that goes by the game's clock follows it: opening hours, waiting for a time of day, weather.
- With Dynamic Weather & Seasons, leave its own day and night length at 100%. Both mods set the same value. When
  Steady Time finds another mod's value there, it says so and leaves it alone.
- On another game version it does nothing and says so.
- `ViceHook.log` has lines starting with `Steady Time:`. If the game's clock doesn't run exactly as its own sums say,
  Steady Time measures the difference and corrects it: lines `correction now x...`.

## Source

`src/core` decides the speed and knows nothing about the game. `src/vicehook` is the link to ViceHook and the game;
everything tied to build 1.0.2.1 is in `game_clock.cpp`. `./build.sh` builds it with zig, `./build.sh test` also
runs the tests.

## Credits and licence

Based on the day and night length option of
[Dynamic Weather & Seasons](https://github.com/kGierek/dynamic-weather-seasons) by lagman (kGierek), which found where
the game keeps the clock's speed, its time and its pace through the day. Rewritten in C++ as a mod of its own, December 2026.

GPL-3.0-or-later, as the original: see `LICENSE.txt`. If you share the mod, share its source too.
`sdk/` is from [ViceHook](https://github.com/0x000NULL/vicehook) by Ethan Aldrich (MIT).
