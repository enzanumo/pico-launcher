#pragma once
#include "common.h"
#include "logger/ILogger.h"

namespace DebugLogFile
{
constexpr const char* kDirectoryPath = "/_pico/extras/log";

void Initialize();
void SetEnabled(bool enabled);
bool IsEnabled();
void GetCurrentFileName(char* outBuffer, u32 bufferSize);
void Write(LogLevel level, const char* message);
}
