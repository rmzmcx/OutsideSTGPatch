#include "config.h"

#include <filesystem>
#include <string_view>

namespace {
std::string keyName(UINT vk) {
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9'))
        return std::string(1, static_cast<char>(vk));
    if (vk >= VK_F1 && vk <= VK_F24)
        return "F" + std::to_string(vk - VK_F1 + 1);
    switch (vk) {
    case VK_INSERT: return "Insert";
    case VK_DELETE: return "Delete";
    case VK_HOME: return "Home";
    case VK_END: return "End";
    case VK_SPACE: return "Space";
    default: return {};
    }
}

Hotkey parseHotkey(std::wstring_view text) {
    UINT mods = 0;
    for (auto pos = text.find(L'+'); pos != text.npos; pos = text.find(L'+')) {
        const auto part = text.substr(0, pos);
        if (part == L"CTRL") mods |= MOD_CONTROL;
        else if (part == L"SHIFT") mods |= MOD_SHIFT;
        else if (part == L"ALT") mods |= MOD_ALT;
        else return {};
        text.remove_prefix(pos + 1);
    }
    for (UINT vk = VK_SPACE; vk <= VK_F24; ++vk) {
        const auto name = keyName(vk);
        if (!name.empty() && CompareStringOrdinal(text.data(), static_cast<int>(text.size()),
                std::wstring(name.begin(), name.end()).c_str(), -1, TRUE) == CSTR_EQUAL)
            return {vk, mods};
    }
    return {};
}

std::filesystem::path ini;
constexpr struct {
    const wchar_t* section;
    const wchar_t* key;
    bool Settings::*field;
} options[] = {
    {L"Imgui", L"UseInGameImguiOverlay", &Settings::overlay},
    {L"Imgui", L"ShowPatchAppliedMessage", &Settings::hint},
    {L"Rendering", L"ForceFlipDiscard", &Settings::flipDiscard},
};
}

std::string Hotkey::text() const {
    std::string name = keyName(key);
    if (name.empty()) return {};
    if (modifiers & MOD_ALT) name = "Alt+" + name;
    if (modifiers & MOD_SHIFT) name = "Shift+" + name;
    if (modifiers & MOD_CONTROL) name = "Ctrl+" + name;
    return name;
}

namespace Config {
Settings current;
bool saveFailed;

void save() {
    saveFailed = false;
    auto write = [](const wchar_t* section, const wchar_t* key, const std::wstring& value) {
        if (!WritePrivateProfileStringW(section, key, value.c_str(), ini.c_str()))
            saveFailed = true;
    };
    const auto key = current.hotkey.text();
    write(L"Imgui", L"OverlayKey", std::wstring(key.begin(), key.end()));
    write(L"Imgui", L"Language", std::to_wstring(current.language));
    for (const auto& option : options)
        write(option.section, option.key, current.*option.field ? L"1" : L"0");
}

static Settings load() {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    ini = std::filesystem::path(path).replace_filename(L"OutsideSTGPatch.ini");
    if (GetFileAttributesW(ini.c_str()) == INVALID_FILE_ATTRIBUTES) {
        save();
        return current;
    }
    for (const auto& option : options) {
        auto& value = current.*option.field;
        value = GetPrivateProfileIntW(option.section, option.key, value, ini.c_str()) != 0;
    }
    const UINT language = GetPrivateProfileIntW(L"Imgui", L"Language", current.language, ini.c_str());
    if (language < 3) current.language = static_cast<int>(language);
    wchar_t key[64];
    GetPrivateProfileStringW(L"Imgui", L"OverlayKey", L"", key, 64, ini.c_str());
    _wcsupr_s(key);
    current.hotkey = parseHotkey(key);
    return current;
}

const Settings& startup() {
    static const Settings initial = load();
    return initial;
}
}
