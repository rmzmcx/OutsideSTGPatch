#pragma once

#include <windows.h>
#include <string>

struct Hotkey {
    UINT key = 'O';
    UINT modifiers = MOD_CONTROL | MOD_SHIFT;
    bool operator==(const Hotkey&) const = default;
    std::string text() const;
};

enum class RateMode { Off, Display, Whole, Multiple, Fixed };

struct Settings {
    bool overlay = true;
    bool hint = true;
    bool showRate = false;
    bool showInterpolation = false;
    bool playerBody = true;
    bool playerShots = true;
    bool enemyBullets = true;
    bool flipDiscard = true;
    RateMode rateMode = RateMode::Display;
    int multiple = 2;
    int fixedRate = 120;
    int language = 0;
    Hotkey hotkey;
};

namespace Config {
    const Settings& startup();
    extern Settings current;
    extern bool saveFailed;
    void save();
}
