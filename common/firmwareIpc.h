#pragma once
#include <nds/ndstypes.h>

#define FW_IPC_CMD_WRITE_USER_SETTINGS  0
#define FW_IPC_CMD_READ_WIFI_PROFILE    1
#define FW_IPC_CMD_WRITE_WIFI_PROFILE   2

#define FW_IPC_USER_SETTINGS_DATA_SIZE   0x70
#define FW_IPC_USER_SETTINGS_SIZE        0x100
#define FW_IPC_WIFI_PROFILE_SIZE         0x100

typedef struct alignas(32)
{
    u32 cmd;
    void* buffer;
    u32 param0;
    u8 sizeAlign[16];
} firmware_ipc_cmd_t;
