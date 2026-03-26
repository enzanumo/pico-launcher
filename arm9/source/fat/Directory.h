#pragma once
#include <cstring>
#include "ff.h"

class Directory
{
    DIR _directory {};
    bool _isOpen = false;

public:
    FRESULT Open(const TCHAR* path)
    {
        Close();
        FRESULT result = f_opendir(&_directory, path);
        _isOpen = result == FR_OK;
        if (!_isOpen)
            memset(&_directory, 0, sizeof(_directory));
        return result;
    }

    FRESULT Close()
    {
        if (!_isOpen)
            return FR_OK;

        FRESULT result = f_closedir(&_directory);
        _isOpen = false;
        memset(&_directory, 0, sizeof(_directory));
        return result;
    }

    FRESULT Read(FILINFO* fileInfo) { return f_readdir(&_directory, fileInfo); }
    FRESULT Rewind() { return f_rewinddir(&_directory); }

    ~Directory()
    {
        Close();
    }

    DIR* GetFatFsDirectory() { return &_directory; }
};