#pragma once
#include <../../libtwl7/include/libtwl/sio/sioRtc.h>

void rtc_init();
void rtc_readDateTime(rtc_datetime_t* dateTime);
bool rtc_writeDate(const rtc_date_t* date);
bool rtc_writeTime(const rtc_time_t* time);
