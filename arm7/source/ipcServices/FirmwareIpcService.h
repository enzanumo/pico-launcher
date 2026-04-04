#pragma once
#include "ipc/ThreadIpcService.h"
#include "ipcChannels.h"
#include "firmwareIpc.h"

class FirmwareIpcService : public ThreadIpcService
{
    u32 _threadStack[512];

    void WriteUserSettings(const firmware_ipc_cmd_t* cmd);
    void ReadWifiProfile(const firmware_ipc_cmd_t* cmd);
    void WriteWifiProfile(const firmware_ipc_cmd_t* cmd);

public:
    FirmwareIpcService()
        : ThreadIpcService(IPC_CHANNEL_FIRMWARE, 10, _threadStack, sizeof(_threadStack)) { }

    void HandleMessage(u32 data) override;
};
