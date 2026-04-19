#pragma once
#include "core/mini-printf.h"
#include "logger/ILogger.h"
#include "DebugLogFile.h"

class DebugLoggerWrapper : public ILogger
{
    ILogger* _inner;

public:
    DebugLoggerWrapper(ILogger* inner)
        : _inner(inner)
    { }

    void LogV(LogLevel level, const char* fmt, va_list vlist) override
    {
        if (!DebugLogFile::IsEnabled())
        {
            _inner->LogV(level, fmt, vlist);
            return;
        }

        va_list copy;
        va_copy(copy, vlist);
        _inner->LogV(level, fmt, vlist);
        char fmtBuf[256];
        mini_vsnprintf(fmtBuf, sizeof(fmtBuf), fmt, copy);
        va_end(copy);
        DebugLogFile::Write(level, fmtBuf);
    }
};
