#include "common.h"
#include <cstring>
#include <memory>
#include <libtwl/rtos/rtosMutex.h>
#include "core/mini-printf.h"
#include "fat/ff.h"
#include "fat/File.h"
#include "rtcIpc.h"
#include "DebugLogFile.h"

namespace
{
constexpr int kMaxLogFileNameLength = 31;
constexpr int kMaxLogFilePathLength = 95;

rtos_mutex_t sMutex;
bool sInitialized = false;
bool sEnabled = false;
char sCurrentFileName[kMaxLogFileNameLength + 1] = {};
char sCurrentFilePath[kMaxLogFilePathLength + 1] = {};
std::unique_ptr<File> sOpenFile;

static u8 bcdToDecimal(u8 bcd)
{
    return (bcd >> 4) * 10 + (bcd & 0x0F);
}

const char* GetLevelPrefix(LogLevel level)
{
    switch (level)
    {
        case LogLevel::Fatal:   return "[FATAL] ";
        case LogLevel::Error:   return "[ERROR] ";
        case LogLevel::Warning: return "[WARN] ";
        case LogLevel::Info:    return "[INFO] ";
        case LogLevel::Debug:   return "[DEBUG] ";
        case LogLevel::Trace:   return "[TRACE] ";
        case LogLevel::All:
        case LogLevel::Off:
        default:
            return "[LOG] ";
    }
}

void WriteChunk(File& file, const char* text)
{
    if (!text || text[0] == 0)
        return;

    const u32 length = (u32)strlen(text);
    u32 bytesWritten = 0;
    file.Write(text, length, bytesWritten);
}

void EnsureLogDirectories()
{
    FRESULT result = f_mkdir("/_pico");
    if (result != FR_OK && result != FR_EXIST)
        return;

    result = f_mkdir("/_pico/extras");
    if (result != FR_OK && result != FR_EXIST)
        return;

    f_mkdir(DebugLogFile::kDirectoryPath);
}

void BuildLogFilePath(const char* fileName, char* outPath, u32 outPathLength)
{
    mini_snprintf(outPath, outPathLength, "%s/%s", DebugLogFile::kDirectoryPath, fileName);
}

void CloseFileLocked()
{
    sOpenFile.reset();
}

bool OpenFileLocked()
{
    if (sOpenFile)
        return true;

    if (sCurrentFilePath[0] == 0)
        return false;

    sOpenFile = std::make_unique<File>();
    if (sOpenFile->Open(sCurrentFilePath, FA_WRITE | FA_OPEN_APPEND) == FR_OK)
        return true;

    sOpenFile.reset();
    return false;
}

void StartNewSessionLocked()
{
    CloseFileLocked();
    EnsureLogDirectories();

    sCurrentFileName[0] = 0;
    sCurrentFilePath[0] = 0;

    rtc_datetime_t dt;
    rtc_readDateTime(&dt);
    u32 year     = 2000 + bcdToDecimal(dt.date.year);
    u32 month    = bcdToDecimal(dt.date.month);
    u32 monthDay = bcdToDecimal(dt.date.monthDay);
    u32 hour     = bcdToDecimal(dt.time.hour);
    u32 minute   = bcdToDecimal(dt.time.minute);
    u32 second   = bcdToDecimal(dt.time.second);

    if (month   < 1 || month   > 12) month   = 1;
    if (monthDay < 1 || monthDay > 31) monthDay = 1;
    if (hour   > 23) hour   = 0;
    if (minute > 59) minute = 0;
    if (second > 59) second = 0;

    for (int attempt = -1; attempt < 26; attempt++)
    {
        if (attempt < 0)
        {
            mini_snprintf(sCurrentFileName, sizeof(sCurrentFileName),
                "LOG_%02lu.%02lu.%04lu - %02lu.%02lu.%02lu.txt",
                monthDay, month, year, hour, minute, second);
        }
        else
        {
            mini_snprintf(sCurrentFileName, sizeof(sCurrentFileName),
                "LOG_%02lu.%02lu.%04lu - %02lu.%02lu.%02lu%c.txt",
                monthDay, month, year, hour, minute, second, 'a' + attempt);
        }

        BuildLogFilePath(sCurrentFileName, sCurrentFilePath, sizeof(sCurrentFilePath));

        auto file = std::make_unique<File>();
        FRESULT result = file->Open(sCurrentFilePath, FA_WRITE | FA_CREATE_NEW);
        if (result == FR_OK)
        {
            sOpenFile = std::move(file);
            return;
        }

        if (result != FR_EXIST)
            break;
    }

    sCurrentFileName[0] = 0;
    sCurrentFilePath[0] = 0;
}
}

void DebugLogFile::Initialize()
{
    if (sInitialized)
        return;

    rtos_createMutex(&sMutex);
    sInitialized = true;
}

void DebugLogFile::SetEnabled(bool enabled)
{
    if (!sInitialized)
        return;

    rtos_lockMutex(&sMutex);
    {
        const bool wasEnabled = sEnabled;
        sEnabled = enabled;

        if (sEnabled && (!wasEnabled || sCurrentFilePath[0] == 0))
            StartNewSessionLocked();

        if (!sEnabled)
            CloseFileLocked();
    }
    rtos_unlockMutex(&sMutex);
}

bool DebugLogFile::IsEnabled()
{
    if (!sInitialized)
        return false;

    rtos_lockMutex(&sMutex);
    const bool enabled = sEnabled;
    rtos_unlockMutex(&sMutex);
    return enabled;
}

void DebugLogFile::GetCurrentFileName(char* outBuffer, u32 bufferSize)
{
    if (!outBuffer || bufferSize == 0)
        return;

    rtos_lockMutex(&sMutex);
    strncpy(outBuffer, sCurrentFileName, bufferSize - 1);
    outBuffer[bufferSize - 1] = '\0';
    rtos_unlockMutex(&sMutex);
}

void DebugLogFile::Write(LogLevel level, const char* message)
{
    if (!sInitialized || !message || message[0] == 0)
        return;

    rtos_lockMutex(&sMutex);
    {
        if (sEnabled)
        {
            if (sCurrentFilePath[0] == 0)
                StartNewSessionLocked();

            if (OpenFileLocked())
            {
                WriteChunk(*sOpenFile, GetLevelPrefix(level));
                WriteChunk(*sOpenFile, message);

                const size_t messageLength = strlen(message);
                if (messageLength == 0 || message[messageLength - 1] != '\n')
                {
                    u32 bytesWritten = 0;
                    sOpenFile->Write("\n", 1, bytesWritten);
                }

                sOpenFile->Sync();
            }
        }
    }
    rtos_unlockMutex(&sMutex);
}
