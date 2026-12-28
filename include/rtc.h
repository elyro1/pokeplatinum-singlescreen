#ifndef POKEPLATINUM_RTC_H
#define POKEPLATINUM_RTC_H

#include <nitro/rtc.h>

#include "constants/rtc.h"

static inline BOOL IsLeapYear(u32 year)
{
    if (((year % 4 == 0) && (year % 100 != 0)) || (year % 400 == 0)) {
        return TRUE;
    } else {
        return FALSE;
    }
}

void InitRTC(void);
void UpdateRTC(void);
void GetCurrentDateTime(RTCDate *date, RTCTime *time);
void RTC_GetCurrentTime(RTCTime *time);
void GetCurrentDate(RTCDate *date);
int GetSecondsSinceMidnight(void);
s64 GetTimestamp(void);
int DayNumberForDate(const RTCDate *date);
BOOL IsNight(void);
enum TimeOfDay GetTimeOfDay(void);
enum TimeOfDay TimeOfDayForHour(int hour);
s64 TimeElapsed(s64 since, s64 until);

#ifdef SDK_PORT
// The developer menu's game clock, until the game quits. It runs on from the given time unless it is stopped.
// All of this takes effect at the next clock read, within a few frames.
void GameClock_Set(const RTCDate *date, const RTCTime *time);
void GameClock_Stop(BOOL stop);
void GameClock_UseReal(void);
BOOL GameClock_IsReal(void);
BOOL GameClock_IsStopped(void);
#endif

#endif // POKEPLATINUM_RTC_H
