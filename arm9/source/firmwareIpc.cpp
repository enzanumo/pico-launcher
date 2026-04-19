#include "common.h"
#include <cstring>
#include <nds/arm9/cache.h>
#include <nds/system.h>
#include <libtwl/rtos/rtosEvent.h>
#include <libtwl/rtos/rtosMutex.h>
#include <libtwl/ipc/ipcFifoSystem.h>
#include "ipcChannels.h"
#include "firmwareIpc.h"
#include "firmwareIpcClient.h"

namespace
{

rtos_mutex_t sMutex;
rtos_event_t sEvent;
bool sInitialized = false;
bool sCommandSucceeded = false;
u32 sWifiProfilesRevision = 1;

alignas(32) firmware_ipc_cmd_t sIpcCommand;
alignas(32) u8 sUserSettingsBuffer[FW_IPC_USER_SETTINGS_SIZE];

void ipcMessageHandler(u32 channel, u32 data, void* arg)
{
    (void)channel;
    (void)arg;

    sCommandSucceeded = data != 0;
    rtos_signalEvent(&sEvent);
}

}

void firmware_init(void)
{
    if (sInitialized)
        return;

    rtos_createMutex(&sMutex);
    rtos_createEvent(&sEvent);
    ipc_setChannelHandler(IPC_CHANNEL_FIRMWARE, ipcMessageHandler, nullptr);
    sInitialized = true;
}

bool firmware_writeUserSettings(const PERSONAL_DATA* personalData)
{
    if (!personalData)
        return false;

    if (!sInitialized)
        firmware_init();

    rtos_lockMutex(&sMutex);
    {
        std::memset(sUserSettingsBuffer, 0xFF, sizeof(sUserSettingsBuffer));
        std::memcpy(sUserSettingsBuffer, personalData, FW_IPC_USER_SETTINGS_DATA_SIZE);

        sIpcCommand.cmd = FW_IPC_CMD_WRITE_USER_SETTINGS;
        sIpcCommand.buffer = sUserSettingsBuffer;
        sIpcCommand.param0 = 0;

        sCommandSucceeded = false;
        rtos_clearEvent(&sEvent);
        DC_FlushRange(sUserSettingsBuffer, sizeof(sUserSettingsBuffer));
        DC_FlushRange(&sIpcCommand, sizeof(sIpcCommand));
        ipc_sendFifoMessage(IPC_CHANNEL_FIRMWARE, (u32)&sIpcCommand >> 2);
        rtos_waitEvent(&sEvent, false, true);
    }
    rtos_unlockMutex(&sMutex);

    return sCommandSucceeded;
}

bool firmware_readWifiProfile(u32 profileIndex, void* outBuffer, u32 outBufferSize)
{
    if (!outBuffer || profileIndex > 2 || outBufferSize < FW_IPC_WIFI_PROFILE_SIZE)
        return false;

    if (!sInitialized)
        firmware_init();

    bool succeeded = false;
    rtos_lockMutex(&sMutex);
    {
        sIpcCommand.cmd = FW_IPC_CMD_READ_WIFI_PROFILE;
        sIpcCommand.buffer = sUserSettingsBuffer;
        sIpcCommand.param0 = profileIndex;

        sCommandSucceeded = false;
        rtos_clearEvent(&sEvent);
        DC_FlushRange(&sIpcCommand, sizeof(sIpcCommand));
        ipc_sendFifoMessage(IPC_CHANNEL_FIRMWARE, (u32)&sIpcCommand >> 2);
        rtos_waitEvent(&sEvent, false, true);

        if (sCommandSucceeded)
        {
            DC_InvalidateRange(sUserSettingsBuffer, sizeof(sUserSettingsBuffer));
            std::memcpy(outBuffer, sUserSettingsBuffer, FW_IPC_WIFI_PROFILE_SIZE);
            succeeded = true;
        }
    }
    rtos_unlockMutex(&sMutex);

    return succeeded;
}

bool firmware_writeWifiProfile(u32 profileIndex, const void* buffer, u32 bufferSize)
{
    if (!buffer || profileIndex > 2 || bufferSize < FW_IPC_WIFI_PROFILE_SIZE)
        return false;

    if (!sInitialized)
        firmware_init();

    bool succeeded = false;
    rtos_lockMutex(&sMutex);
    {
        std::memcpy(sUserSettingsBuffer, buffer, FW_IPC_WIFI_PROFILE_SIZE);

        sIpcCommand.cmd = FW_IPC_CMD_WRITE_WIFI_PROFILE;
        sIpcCommand.buffer = sUserSettingsBuffer;
        sIpcCommand.param0 = profileIndex;

        sCommandSucceeded = false;
        rtos_clearEvent(&sEvent);
        DC_FlushRange(sUserSettingsBuffer, sizeof(sUserSettingsBuffer));
        DC_FlushRange(&sIpcCommand, sizeof(sIpcCommand));
        ipc_sendFifoMessage(IPC_CHANNEL_FIRMWARE, (u32)&sIpcCommand >> 2);
        rtos_waitEvent(&sEvent, false, true);

        succeeded = sCommandSucceeded;
    }
    rtos_unlockMutex(&sMutex);

    if (succeeded)
        sWifiProfilesRevision++;

    return succeeded;
}

u32 firmware_getWifiProfilesRevision(void)
{
    return sWifiProfilesRevision;
}
