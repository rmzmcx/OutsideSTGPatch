#include <windows.h>
#include "../outsidestgpatch/game.h"
#include <detours.h>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

static int fail(const std::wstring& reason) {
    MessageBoxW(nullptr, reason.c_str(), L"OutsideSTGPatch v1.0", MB_ICONERROR);
    return 1;
}

// Rendering entry points depend on the exact executable build.
static bool supportedGame(const fs::path& game, const Game& version) {
    std::ifstream file(game, std::ios::binary);
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    file.read(reinterpret_cast<char*>(&dos), sizeof(dos));
    file.seekg(dos.e_lfanew);
    file.read(reinterpret_cast<char*>(&nt), sizeof(nt));
    return file && nt.Signature == IMAGE_NT_SIGNATURE && nt.FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
        nt.FileHeader.TimeDateStamp == version.timestamp && nt.OptionalHeader.SizeOfImage == version.imageSize;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(nullptr, path, MAX_PATH);
    const auto directory = fs::path(path).parent_path();
    const Game* version = nullptr;
    for (const auto& candidate : supportedGames) {
        if (fs::is_regular_file(directory / candidate.executable)) {
            version = &candidate;
            break;
        }
    }
    if (!version || !fs::is_regular_file(directory / L"OutsideSTGPatch.dll"))
        return fail(L"Place osp_loader.exe and OutsideSTGPatch.dll in the game directory.");
    const auto game = directory / version->executable;
    if (!supportedGame(game, *version)) {
        const std::string title = version->title;
        return fail(L"This build supports " + std::wstring(title.begin(), title.end()) + L" (x64).");
    }

    // Direct launches inherit no app ID from the Steam client.
    if (!GetEnvironmentVariableW(L"SteamAppId", nullptr, 0)) {
        SetEnvironmentVariableW(L"SteamAppId", version->appId);
        SetEnvironmentVariableW(L"SteamGameId", version->appId);
    }

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!DetourCreateProcessWithDllExW(game.c_str(), nullptr, nullptr, nullptr, FALSE, 0,
            nullptr, directory.c_str(), &startup, &process, "OutsideSTGPatch.dll", nullptr))
        return fail(L"Could not start " + game.filename().wstring() + L". Windows error " + std::to_wstring(GetLastError()));

    CloseHandle(process.hThread);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD result = 0;
    GetExitCodeProcess(process.hProcess, &result);
    CloseHandle(process.hProcess);
    return static_cast<int>(result);
}
