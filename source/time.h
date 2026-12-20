/*
    time.h - Time-related functions.

    Copyright (C) 2025  Retro Rewind Team

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/

#ifndef RRC_TIME_H
#define RRC_TIME_H

#include <gctypes.h>
// gettime() (the time in ticks) and diff_msec(start, end): functions of the library in libogc 2, inline ones of this header in libogc 3
#include <ogc/lwp_watchdog.h>

typedef s64 rrc_time_tick;

/**
 * Sleeps for a given amount of microseconds.
 * This is a wrapper around usleep() that also periodically checks for shutdown requests.
 */
void rrc_usleep(u32 usec);

#endif
