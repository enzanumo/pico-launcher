#pragma once
#include <nds/ndstypes.h>

#define FW_IPC_CMD_WRITE_USER_SETTINGS  0
#define FW_IPC_USER_SETTINGS_DATA_SIZE   0x70
#define FW_IPC_USER_SETTINGS_SIZE        0x100

typedef struct alignas(32)
{
    u32 cmd;
    void* buffer;   // pointer to FW_IPC_USER_SETTINGS_SIZE-byte user settings block
    u32 reserved0;
    u32 reserved1;
    u8 sizeAlign[16];
} firmware_ipc_cmd_t;
