#pragma once
#include <memory>
#include "common.h"
#include "core/String.h"

class FavoritesService
{
public:
    bool IsFavorite(const char* fullPath) const;
    void Add(const char* fullPath);
    void Remove(const char* fullPath);

    u32 GetCount() const { return _count; }
    const String<char, 256>& GetPath(u32 index) const { return _paths[index]; }

    void SetPaths(std::unique_ptr<String<char, 256>[]> paths, u32 count);

private:
    std::unique_ptr<String<char, 256>[]> _paths;
    u32 _count = 0;
};
