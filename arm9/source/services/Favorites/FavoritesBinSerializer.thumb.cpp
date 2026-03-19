#include "common.h"
#include <memory>
#include <cstring>
#include "fat/File.h"
#include "FavoritesService.h"
#include "FavoritesBinSerializer.h"

#pragma GCC optimize("Os")

#define FAVORITES_BIN_VERSION     1
#define FAVORITES_BIN_HEADER_SIZE 5  // version(1) + count(4)

static const char* favStoredStr(const char* full)
{
    const char* colon = strchr(full, ':');
    return colon ? colon : full;
}

std::unique_ptr<u8[]> FavoritesBinSerializer::SerializeToBuffer(
    const FavoritesService& service, u32& outLength) const
{
    u32 favDataSize = 0;
    for (u32 i = 0; i < service.GetCount(); i++)
    {
        const char* s = favStoredStr(service.GetPath(i).GetString());
        u32 len = strlen(s);
        if (len > 255) len = 255;
        favDataSize += 2 + len;
    }

    const u32 totalSize = FAVORITES_BIN_HEADER_SIZE + favDataSize;
    auto buf = std::make_unique<u8[]>(totalSize);
    u8* p = buf.get();

    *p++ = FAVORITES_BIN_VERSION;

    u32 count = service.GetCount();
    memcpy(p, &count, 4); p += 4;

    for (u32 i = 0; i < count; i++)
    {
        const char* s = favStoredStr(service.GetPath(i).GetString());
        u16 len = (u16)strlen(s);
        if (len > 255) len = 255;
        memcpy(p, &len, 2); p += 2;
        memcpy(p, s, len);  p += len;
    }

    outLength = totalSize;
    return buf;
}

void FavoritesBinSerializer::WriteBufferToFile(
    const u8* data, u32 length, const char* filePath) const
{
    const auto file = std::make_unique<File>();
    if (file->Open(filePath, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK)
        return;
    u32 bytesWritten = 0;
    file->Write(data, length, bytesWritten);
}

bool FavoritesBinSerializer::Deserialize(FavoritesService& service, const char* filePath) const
{
    const auto file = std::make_unique<File>();
    if (file->Open(filePath, FA_READ | FA_OPEN_EXISTING) != FR_OK)
        return false;

    const u32 fileSize = file->GetSize();
    if (fileSize < FAVORITES_BIN_HEADER_SIZE)
        return false;

    auto buf = std::make_unique<u8[]>(fileSize);
    u32 bytesRead = 0;
    if (file->Read(buf.get(), fileSize, bytesRead) != FR_OK || bytesRead != fileSize)
        return false;

    const u8* p   = buf.get();
    const u8* end = p + fileSize;

    if (*p++ != FAVORITES_BIN_VERSION)
        return false;

    u32 numberOfFavorites = 0;
    memcpy(&numberOfFavorites, p, 4); p += 4;

    if (numberOfFavorites == 0)
        return true;

    auto paths = std::make_unique_for_overwrite<String<char, 256>[]>(numberOfFavorites);
    u32 validCount = 0;

    for (u32 i = 0; i < numberOfFavorites; i++)
    {
        if (p + 2 > end)
            break;
        u16 len = 0;
        memcpy(&len, p, 2); p += 2;
        if (p + len > end)
            break;
        if (len < 256)
        {
            char tmp[256];
            memcpy(tmp, p, len);
            tmp[len] = '\0';

            if (tmp[0] == ':')
            {
                char full[256];
                full[0] = 'f'; full[1] = 'a'; full[2] = 't';
                u32 tlen = (u32)len;
                if (tlen > 252) tlen = 252;
                memcpy(full + 3, tmp, tlen);
                full[3 + tlen] = '\0';
                paths[validCount++] = full;
            }
            else if (strchr(tmp, ':') == nullptr)
            {
                char full[256];
                full[0] = 'f'; full[1] = 'a'; full[2] = 't'; full[3] = ':';
                u32 tlen = (u32)len;
                if (tlen > 251) tlen = 251;
                memcpy(full + 4, tmp, tlen);
                full[4 + tlen] = '\0';
                paths[validCount++] = full;
            }
            else
            {
                paths[validCount++] = tmp;
            }
        }
        p += len;
    }

    service.SetPaths(std::move(paths), validCount);
    return true;
}
