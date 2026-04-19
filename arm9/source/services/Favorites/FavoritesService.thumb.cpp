#include "common.h"
#include <cstring>
#include "FavoritesService.h"

#pragma GCC optimize("Os")

static bool PathsMatch(const char* a, const char* b)
{
    const char* aSuffix = strchr(a, ':');
    const char* bSuffix = strchr(b, ':');
    return !strcasecmp(aSuffix ? aSuffix : a, bSuffix ? bSuffix : b);
}

bool FavoritesService::IsFavorite(const char* fullPath) const
{
    for (u32 i = 0; i < _count; i++)
    {
        if (PathsMatch(_paths[i].GetString(), fullPath))
            return true;
    }
    return false;
}

void FavoritesService::Add(const char* fullPath)
{
    if (IsFavorite(fullPath))
        return;

    u32 newCount = _count + 1;
    auto newPaths = std::make_unique_for_overwrite<String<char, 256>[]>(newCount);
    for (u32 i = 0; i < _count; i++)
        newPaths[i] = _paths[i];
    newPaths[_count] = fullPath;
    _paths = std::move(newPaths);
    _count = newCount;
}

void FavoritesService::Remove(const char* fullPath)
{
    if (_count == 0)
        return;

    bool found = false;
    for (u32 i = 0; i < _count; i++)
    {
        if (PathsMatch(_paths[i].GetString(), fullPath))
        {
            found = true;
            break;
        }
    }
    if (!found)
        return;

    u32 newCount = _count - 1;
    if (newCount == 0)
    {
        _paths.reset();
        _count = 0;
        return;
    }

    auto newPaths = std::make_unique_for_overwrite<String<char, 256>[]>(newCount);
    u32 writeIndex = 0;
    for (u32 i = 0; i < _count; i++)
    {
        if (PathsMatch(_paths[i].GetString(), fullPath))
            continue;
        if (writeIndex < newCount)
            newPaths[writeIndex++] = _paths[i];
    }
    _paths = std::move(newPaths);
    _count = writeIndex;
}

void FavoritesService::SetPaths(std::unique_ptr<String<char, 256>[]> paths, u32 count)
{
    _paths = std::move(paths);
    _count = count;
}
