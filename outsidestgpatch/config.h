#pragma once

#include <windows.h>
#include <string>

struct Hotkey {
    UINT key = 'O';
    UINT modifiers = MOD_CONTROL | MOD_SHIFT;
    bool operator==(const Hotkey&) const = default;
    std::string text() const;
};

struct Settings {
    bool overlay = true;
    bool hint = true;
    bool flipDiscard = true;
    int language = 0;
    Hotkey hotkey;
};

namespace Config {
    const Settings& startup();
    extern Settings current;
    extern bool saveFailed;
    void save();
}
