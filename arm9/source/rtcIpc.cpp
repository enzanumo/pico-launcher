#include "common.h"
#include <string.h>
#include <nds/arm9/cache.h>
#include <libtwl/rtos/rtosEvent.h>
#include <libtwl/rtos/rtosMutex.h>
#include <libtwl/ipc/ipcFifoSystem.h>
#include "ipcChannels.h"
#include "rtcIpcCommand.h"
#include "rtcIpc.h"

static rtos_mutex_t sMutex;
static rtos_event_t sEvent;
static bool sInitialized = false;
static bool sRtcCommandSucceeded = false;

alignas(32) static union
{
    rtc_ipc_cmd_t cmd;
    u8 cacheAlign[32]; // ensure the size is cache aligned to not corrupt nearby memory when invalidating
} sRtcCommandBuf;

static rtc_ipc_cmd_t& sRtcCommand = sRtcCommandBuf.cmd;

static void ipcMessageHandler(u32 channel, u32 data, void* arg)
{
    (void)channel;
    (void)arg;

    sRtcCommandSucceeded = data != 0;
    rtos_signalEvent(&sEvent);
}

void rtc_init()
{
    if (sInitialized)
        return;

    rtos_createMutex(&sMutex);
    rtos_createEvent(&sEvent);
    ipc_setChannelHandler(IPC_CHANNEL_RTC, ipcMessageHandler, nullptr);
    sInitialized = true;
}

static bool sendRtcCommand()
{
    sRtcCommandSucceeded = false;
    rtos_clearEvent(&sEvent);
    DC_FlushRange(&sRtcCommandBuf, sizeof(sRtcCommandBuf));
    ipc_sendFifoMessage(IPC_CHANNEL_RTC, (u32)&sRtcCommand >> 2);
    rtos_waitEvent(&sEvent, false, true);
    return sRtcCommandSucceeded;
}

static bool writeRtcDateTimeInternal(const rtc_datetime_t* dateTime)
{
    if (!dateTime)
        return false;

    sRtcCommand.cmd = RTC_IPC_CMD_WRITE_DATETIME;
    memset(sRtcCommand.dateTime, 0, sizeof(sRtcCommand.dateTime));
    memcpy(sRtcCommand.dateTime, dateTime, RTC_IPC_DATETIME_SIZE);
    return sendRtcCommand();
}

void rtc_readDateTime(rtc_datetime_t* dateTime)
{
    if (!dateTime)
        return;

    if (!sInitialized)
        rtc_init();

    rtos_lockMutex(&sMutex);
    {
        sRtcCommand.cmd = RTC_IPC_CMD_READ_DATETIME;
        if (sendRtcCommand())
        {
            DC_InvalidateRange(&sRtcCommandBuf, sizeof(sRtcCommandBuf));
            memset(dateTime, 0, sizeof(*dateTime));
            memcpy(dateTime, sRtcCommand.dateTime, RTC_IPC_DATETIME_SIZE);
        }
    }
    rtos_unlockMutex(&sMutex);
}

bool rtc_writeDate(const rtc_date_t* date)
{
    if (!date)
        return false;

    if (!sInitialized)
        rtc_init();

    bool writeSucceeded = false;
    rtos_lockMutex(&sMutex);
    {
        rtc_datetime_t dateTime = {};
        sRtcCommand.cmd = RTC_IPC_CMD_READ_DATETIME;
        if (sendRtcCommand())
        {
            DC_InvalidateRange(&sRtcCommandBuf, sizeof(sRtcCommandBuf));
            memset(&dateTime, 0, sizeof(dateTime));
            memcpy(&dateTime, sRtcCommand.dateTime, RTC_IPC_DATETIME_SIZE);
            memcpy(&dateTime.date, date, RTC_IPC_DATE_SIZE);
            writeSucceeded = writeRtcDateTimeInternal(&dateTime);
        }
    }
    rtos_unlockMutex(&sMutex);

    return writeSucceeded;
}

bool rtc_writeTime(const rtc_time_t* time)
{
    if (!time)
        return false;

    if (!sInitialized)
        rtc_init();

    bool writeSucceeded = false;
    rtos_lockMutex(&sMutex);
    {
        rtc_datetime_t dateTime = {};
        sRtcCommand.cmd = RTC_IPC_CMD_READ_DATETIME;
        if (sendRtcCommand())
        {
            DC_InvalidateRange(&sRtcCommandBuf, sizeof(sRtcCommandBuf));
            memset(&dateTime, 0, sizeof(dateTime));
            memcpy(&dateTime, sRtcCommand.dateTime, RTC_IPC_DATETIME_SIZE);
            memcpy(&dateTime.time, time, RTC_IPC_TIME_SIZE);
            writeSucceeded = writeRtcDateTimeInternal(&dateTime);
        }
    }
    rtos_unlockMutex(&sMutex);

    return writeSucceeded;
}
