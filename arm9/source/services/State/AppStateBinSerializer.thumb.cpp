#include "common.h"
#include <memory>
#include <cstring>
#include "fat/File.h"
#include "AppStateBin.h"
#include "AppStateBinSerializer.h"

#pragma GCC optimize("Os")

#define STATE_BIN_VERSION         1
#define STATE_BIN_THEME_NAME_SIZE 64

// version(1) + themeName(64) + rgb(3) + dark(1) + slot(4) + debugLog(1) + backlight(1) = 75
#define STATE_BIN_HEADER_SIZE (1 + STATE_BIN_THEME_NAME_SIZE + 1 + 1 + 1 + 1 + 4 + 1 + 1)
#define STATE_BIN_HEADER_SIZE_V1_OLD 74

static u8* writeHeader(u8* p, const AppStateBin* state)
{
    *p++ = STATE_BIN_VERSION;

    const char* name = state->appliedThemeName.GetString();
    u32 nameLen = (u32)strlen(name);
    if (nameLen >= STATE_BIN_THEME_NAME_SIZE)
        nameLen = STATE_BIN_THEME_NAME_SIZE - 1;
    memcpy(p, name, nameLen);
    memset(p + nameLen, 0, STATE_BIN_THEME_NAME_SIZE - nameLen);
    p += STATE_BIN_THEME_NAME_SIZE;

    *p++ = state->primaryColorR;
    *p++ = state->primaryColorG;
    *p++ = state->primaryColorB;
    *p++ = state->darkTheme ? 1u : 0u;

    memcpy(p, &state->layoutSlot, 4); p += 4;
    *p++ = state->debugLogFileEnabled ? 1u : 0u;
    *p++ = state->backlightLevel;

    return p;
}

std::unique_ptr<u8[]> AppStateBinSerializer::SerializeToBuffer(
    const AppStateBin* state, u32& outLength) const
{
    auto buf = std::make_unique<u8[]>(STATE_BIN_HEADER_SIZE);
    writeHeader(buf.get(), state);
    outLength = STATE_BIN_HEADER_SIZE;
    return buf;
}

void AppStateBinSerializer::WriteBufferToFile(
    const u8* data, u32 length, const char* filePath) const
{
    const auto file = std::make_unique<File>();
    if (file->Open(filePath, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
    {
        return;
    }
    u32 bytesWritten = 0;
    file->Write(data, length, bytesWritten);
}

void AppStateBinSerializer::Serialize(const AppStateBin* state, const char* filePath) const
{
    u32 length = 0;
    auto buf = SerializeToBuffer(state, length);
    WriteBufferToFile(buf.get(), length, filePath);
}

bool AppStateBinSerializer::Deserialize(AppStateBin* state, const char* filePath) const
{
    const auto file = std::make_unique<File>();
    if (file->Open(filePath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
        return false;

    const u32 fileSize = file->GetSize();
    if (fileSize != STATE_BIN_HEADER_SIZE && fileSize != STATE_BIN_HEADER_SIZE_V1_OLD)
        return false;

    u8 version = 0;
    u32 bytesRead = 0;
    if (file->Read(&version, 1, bytesRead) != FR_OK || bytesRead != 1)
        return false;

    if (version != STATE_BIN_VERSION)
        return false;

    if (file->Rewind() != FR_OK)
        return false;

    auto buf = std::make_unique<u8[]>(fileSize);
    if (file->Read(buf.get(), fileSize, bytesRead) != FR_OK || bytesRead != fileSize)
        return false;

    const u8* p = buf.get();

    if (*p++ != STATE_BIN_VERSION)
        return false;

    char themeName[STATE_BIN_THEME_NAME_SIZE + 1];
    memcpy(themeName, p, STATE_BIN_THEME_NAME_SIZE);
    themeName[STATE_BIN_THEME_NAME_SIZE] = '\0';
    state->appliedThemeName = themeName;
    p += STATE_BIN_THEME_NAME_SIZE;

    state->primaryColorR = *p++;
    state->primaryColorG = *p++;
    state->primaryColorB = *p++;
    state->darkTheme     = *p++;

    memcpy(&state->layoutSlot, p, 4);
    p += 4;
    state->debugLogFileEnabled = *p++ ? 1u : 0u;

    if (fileSize >= STATE_BIN_HEADER_SIZE)
        state->backlightLevel = *p++;
    else
        state->backlightLevel = 0xFF;

    if (state->layoutSlot < 1) state->layoutSlot = 1;

    return true;
}
