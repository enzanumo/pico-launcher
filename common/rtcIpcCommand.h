#pragma once

#include <nds/ndstypes.h>

enum rtc_ipc_cmd_id_t : u32
{
    RTC_IPC_CMD_READ_DATETIME = 0,
    RTC_IPC_CMD_WRITE_DATETIME = 1
};

static constexpr u32 RTC_IPC_DATE_SIZE = 4;
static constexpr u32 RTC_IPC_TIME_SIZE = 3;
static constexpr u32 RTC_IPC_DATETIME_SIZE = 7;

struct rtc_ipc_cmd_t
{
    u32 cmd;
    u8 dateTime[RTC_IPC_DATETIME_SIZE];
};
