#include "common.h"
#include <libtwl/sio/sioRtc.h>
#include "rtcIpcCommand.h"
#include "RtcIpcService.h"

void RtcIpcService::HandleMessage(u32 data)
{
    auto* cmd = reinterpret_cast<rtc_ipc_cmd_t*>(data << 2);
    if (!cmd)
    {
        SendResponseMessage(0);
        return;
    }

    switch (cmd->cmd)
    {
        case RTC_IPC_CMD_READ_DATETIME:
            rtc_readDateTime(reinterpret_cast<rtc_datetime_t*>(cmd->dateTime));
            SendResponseMessage(1);
            return;

        case RTC_IPC_CMD_WRITE_DATETIME:
            rtc_writeRegister(RTC_REG_DATA1, cmd->dateTime, sizeof(cmd->dateTime));
            SendResponseMessage(1);
            return;

        default:
            SendResponseMessage(0);
            return;
    }
}
