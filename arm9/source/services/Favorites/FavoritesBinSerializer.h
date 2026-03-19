#pragma once
#include <memory>
#include "common.h"

class FavoritesService;

/// @brief Binary serializer for favorites.bin (/_pico/extras/favorites.bin).
///
/// Binary format – version 1:
///   [0]      u8   version (1)
///   [1..4]   u32  numberOfFavorites
///   followed by numberOfFavorites entries, each:
///     u16  length  (character count, no null)
///     char[length]

class FavoritesBinSerializer
{
public:
    bool Deserialize(FavoritesService& service, const char* filePath) const;
    std::unique_ptr<u8[]> SerializeToBuffer(const FavoritesService& service, u32& outLength) const;
    void WriteBufferToFile(const u8* data, u32 length, const char* filePath) const;
};
