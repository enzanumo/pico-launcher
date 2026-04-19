#include "common.h"
#include <cstring>
#include <nds/bios.h>
#include <nds/system.h>
#include "FirmwareIpcService.h"

namespace
{

constexpr u32 kFirmwareHeaderUserSettingsOffset = 0x20;
constexpr u32 kDefaultUserSettingsBaseAddress = 0x3FE00;
constexpr u32 kUserSettingsCrcOffset = 0x72;
constexpr u32 kUserSettingsCounterOffset = 0x70;

bool readFirmwareBuffer(u32 address, void* buffer, u32 size)
{
    return readFirmware(address, buffer, size) == 0;
}

bool writeFirmwareBuffer(u32 address, void* buffer, u32 size)
{
    return writeFirmware(address, buffer, size) == 0;
}

u32 getUserSettingsBaseAddress()
{
    u16 userSettingsOffsetDiv8 = 0;
    if (!readFirmwareBuffer(kFirmwareHeaderUserSettingsOffset,
                            &userSettingsOffsetDiv8,
                            sizeof(userSettingsOffsetDiv8)))
    {
        return kDefaultUserSettingsBaseAddress;
    }

    const u32 address = (u32)userSettingsOffsetDiv8 << 3;
    return address != 0 ? address : kDefaultUserSettingsBaseAddress;
}

u8 getUpdateCounter(const u8* settingsArea)
{
    return settingsArea[kUserSettingsCounterOffset] & 0x7F;
}

bool hasValidSettingsCrc(const u8* settingsArea)
{
    const u16 expectedCrc =
        (u16)settingsArea[kUserSettingsCrcOffset]
        | ((u16)settingsArea[kUserSettingsCrcOffset + 1] << 8);
    const u16 actualCrc = swiCRC16(0xFFFF, settingsArea, FW_IPC_USER_SETTINGS_DATA_SIZE);
    return expectedCrc == actualCrc;
}

bool isSecondSettingsAreaNewer(const u8* firstSettingsArea, const u8* secondSettingsArea)
{
    return getUpdateCounter(secondSettingsArea)
        == ((getUpdateCounter(firstSettingsArea) + 1) & 0x7F);
}

}

void FirmwareIpcService::HandleMessage(u32 data)
{
    auto cmd = reinterpret_cast<const firmware_ipc_cmd_t*>(data << 2);
    if (!cmd)
    {
        SendResponseMessage(0);
        return;
    }

    switch (cmd->cmd)
    {
        case FW_IPC_CMD_WRITE_USER_SETTINGS:
            WriteUserSettings(cmd);
            break;

        case FW_IPC_CMD_READ_WIFI_PROFILE:
            ReadWifiProfile(cmd);
            break;

        case FW_IPC_CMD_WRITE_WIFI_PROFILE:
            WriteWifiProfile(cmd);
            break;

        default:
            SendResponseMessage(0);
            break;
    }
}

void FirmwareIpcService::WriteUserSettings(const firmware_ipc_cmd_t* cmd)
{
    if (!cmd || !cmd->buffer)
    {
        readUserSettings();
        SendResponseMessage(0);
        return;
    }

    const u32 userSettingsBaseAddress = getUserSettingsBaseAddress();

    u8 settingsArea0[FW_IPC_USER_SETTINGS_SIZE];
    u8 settingsArea1[FW_IPC_USER_SETTINGS_SIZE];
    u8 nextSettingsArea[FW_IPC_USER_SETTINGS_SIZE];

    if (!readFirmwareBuffer(userSettingsBaseAddress, settingsArea0, sizeof(settingsArea0))
        || !readFirmwareBuffer(userSettingsBaseAddress + FW_IPC_USER_SETTINGS_SIZE,
                               settingsArea1,
                               sizeof(settingsArea1)))
    {
        readUserSettings();
        SendResponseMessage(0);
        return;
    }

    const bool area0Valid = hasValidSettingsCrc(settingsArea0);
    const bool area1Valid = hasValidSettingsCrc(settingsArea1);

    const u8* latestSettingsArea = settingsArea0;
    u32 targetAddress = userSettingsBaseAddress;

    if (area0Valid && !area1Valid)
    {
        latestSettingsArea = settingsArea0;
        targetAddress = userSettingsBaseAddress + FW_IPC_USER_SETTINGS_SIZE;
    }
    else if (!area0Valid && area1Valid)
    {
        latestSettingsArea = settingsArea1;
        targetAddress = userSettingsBaseAddress;
    }
    else if (area0Valid && area1Valid)
    {
        if (isSecondSettingsAreaNewer(settingsArea0, settingsArea1))
        {
            latestSettingsArea = settingsArea1;
            targetAddress = userSettingsBaseAddress;
        }
        else
        {
            latestSettingsArea = settingsArea0;
            targetAddress = userSettingsBaseAddress + FW_IPC_USER_SETTINGS_SIZE;
        }
    }

    std::memcpy(nextSettingsArea, latestSettingsArea, sizeof(nextSettingsArea));
    std::memcpy(nextSettingsArea, cmd->buffer, FW_IPC_USER_SETTINGS_DATA_SIZE);

    const u8 nextCounter = area0Valid || area1Valid
        ? (u8)((getUpdateCounter(latestSettingsArea) + 1) & 0x7F)
        : 0;
    nextSettingsArea[kUserSettingsCounterOffset] =
        (nextSettingsArea[kUserSettingsCounterOffset] & 0x80) | nextCounter;

    const u16 crc = swiCRC16(0xFFFF, nextSettingsArea, FW_IPC_USER_SETTINGS_DATA_SIZE);
    nextSettingsArea[kUserSettingsCrcOffset] = (u8)(crc & 0xFF);
    nextSettingsArea[kUserSettingsCrcOffset + 1] = (u8)(crc >> 8);

    const bool writeSucceeded =
        writeFirmwareBuffer(targetAddress, nextSettingsArea, sizeof(nextSettingsArea));
    const bool reloadSucceeded = readUserSettings();
    const bool settingsMatch = reloadSucceeded
        && std::memcmp(PersonalData, nextSettingsArea, FW_IPC_USER_SETTINGS_DATA_SIZE) == 0;

    SendResponseMessage(writeSucceeded && settingsMatch ? 1 : 0);
}

void FirmwareIpcService::ReadWifiProfile(const firmware_ipc_cmd_t* cmd)
{
    if (!cmd || !cmd->buffer || cmd->param0 > 2)
    {
        SendResponseMessage(0);
        return;
    }

    const u32 userSettingsBase = getUserSettingsBaseAddress();
    const u32 profileAddress = userSettingsBase - 0x400 + cmd->param0 * FW_IPC_WIFI_PROFILE_SIZE;

    if (!readFirmwareBuffer(profileAddress, cmd->buffer, FW_IPC_WIFI_PROFILE_SIZE))
    {
        SendResponseMessage(0);
        return;
    }

    SendResponseMessage(1);
}

void FirmwareIpcService::WriteWifiProfile(const firmware_ipc_cmd_t* cmd)
{
    if (!cmd || !cmd->buffer || cmd->param0 > 2)
    {
        SendResponseMessage(0);
        return;
    }

    const u32 userSettingsBase = getUserSettingsBaseAddress();
    const u32 profileAddress = userSettingsBase - 0x400 + cmd->param0 * FW_IPC_WIFI_PROFILE_SIZE;

    u8 verifyBuffer[FW_IPC_WIFI_PROFILE_SIZE];
    const bool writeSucceeded = writeFirmwareBuffer(
        profileAddress,
        const_cast<void*>(cmd->buffer),
        FW_IPC_WIFI_PROFILE_SIZE);
    const bool verifySucceeded = writeSucceeded
        && readFirmwareBuffer(profileAddress, verifyBuffer, sizeof(verifyBuffer))
        && std::memcmp(verifyBuffer, cmd->buffer, sizeof(verifyBuffer)) == 0;

    SendResponseMessage(verifySucceeded ? 1 : 0);
}
