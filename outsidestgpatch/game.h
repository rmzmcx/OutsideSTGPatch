#pragma once

#include <cstdint>

enum class GameId { CosmoDreamer, LikeDreamer };

struct Game {
    GameId id;
    const wchar_t* executable;
    const wchar_t* appId;
    const char* title;
    uint32_t timestamp, imageSize;
};

inline constexpr Game supportedGames[] = {
    {GameId::CosmoDreamer, L"CosmoDreamer.exe", L"1424630", "CosmoDreamer v2.40", 0x6B11392B, 0xE7C000},
    {GameId::LikeDreamer, L"LikeDreamer.exe", L"1867740", "Like Dreamer v2.20", 0x6B13CADD, 0xEF7000},
};

extern const Game* const currentGame;
