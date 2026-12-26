<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (c) 2026 M17Forge contributors -->

# The clock

`CONFIG_CLOCK` (core/clock, core/ui/ui_clock.c): the time of day, in local time as seconds since 1970. It is shown on
the status strip where there is room, set in Tools > Clock, and sends the OOK remotes' timers ([ook.md](ook.md) 5).
Which radios have it: [feature-matrix.md](../feature-matrix.md). Records (messages, calls, the crash log) keep using
the time since power-on ([radio-features.md](radio-features.md) 5.6).

## 1. What sets it

| Source | When |
| --- | --- |
| By hand | Tools > Clock: the time as four digits (the seconds start at 0), the date as `yymmdd`. A time typed with no date known counts from 2026-01-01 |
| RDS | Tools > FM radio on a station that sends its time (group 4A, once a minute). It is taken once two times are as far apart as they came, 3 s at most of difference: nothing says whether a group's last two blocks came right, and a wrong group isn't followed by one that agrees |
| Pager | Tools > Pager: the paging network's local time, or its UTC with the pager's own time zone. Its UTC alone isn't taken |
| The board | At power-on, where the board has a real-time clock that kept it (`board_t.rtc`) |

The last one heard wins. Times before 2026 or after 2099 are refused, whatever says them. There is no time zone and no
daylight saving rule: when the hour changes the clock is an hour off until a source is heard or it is set by hand.

## 2. Keeping it

`core/clock/wallclock.c` carries one second and the `hal_millis()` it began at, so the count's wrap at 49 days doesn't
matter. `hal_rtc_t` (`hal/hal_rtc.h`) reads and writes a real-time clock in local time, as the radios' own firmware
keeps it. It is read once, and written when a source moves the clock by more than a second. Without one the clock is
not set after each power-on.

`core/clock/calendar.c` has the dates. The debug link shows `clock` (seconds since 1970, local; 0 not set), `clock.src`
(1 the board, 2 by hand, 3 RDS, 4 pager), and the remotes' `ook` and `ook.timed`.
