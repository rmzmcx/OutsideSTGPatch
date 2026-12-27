#include <windows.h>
#include <detours.h>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

static int fail(const std::wstring& reason) {
    MessageBoxW(nullptr, reason.c_str(), L"OutsideSTGPatch v1.0", MB_ICONERROR);
    return 1;
}

// The rendering entry points are specific to the v2.20 executable.
static bool supportedGame(const fs::path& game) {
    std::ifstream file(game, std::ios::binary);
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    file.read(reinterpret_cast<char*>(&dos), sizeof(dos));
    file.seekg(dos.e_lfanew);
    file.read(reinterpret_cast<char*>(&nt), sizeof(nt));
    return file && nt.Signature == IMAGE_NT_SIGNATURE && nt.FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
        nt.FileHeader.TimeDateStamp == 0x6B13CADD && nt.OptionalHeader.SizeOfImage == 0xEF7000;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    const auto directory = fs::path(path).parent_path();
    const auto game = directory / L"LikeDreamer.exe";
    if (!fs::is_regular_file(game) || !fs::is_regular_file(directory / L"OutsideSTGPatch.dll"))
        return fail(L"Place osp_loader.exe and OutsideSTGPatch.dll beside LikeDreamer.exe.");
    if (!supportedGame(game))
        return fail(L"This build supports Like Dreamer v2.20 (x64).");

    // Direct launches inherit no app ID from the Steam client.
    if (!GetEnvironmentVariableW(L"SteamAppId", nullptr, 0)) {
        constexpr auto appId = L"1867740";
        SetEnvironmentVariableW(L"SteamAppId", appId);
        SetEnvironmentVariableW(L"SteamGameId", appId);
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!DetourCreateProcessWithDllExW(game.c_str(), nullptr, nullptr, nullptr, FALSE, 0,
            nullptr, directory.c_str(), &startup, &process, "OutsideSTGPatch.dll", nullptr))
        return fail(L"Could not start Like Dreamer. Windows error " + std::to_wstring(GetLastError()));

    CloseHandle(process.hThread);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD result = 0;
    GetExitCodeProcess(process.hProcess, &result);
    CloseHandle(process.hProcess);
    return static_cast<int>(result);
}
