#include "config.h"
#include "game.h"
#include "overlay.h"
#include "frame_interpolation_method_B/layer_cache.h"
#include "games/hooks.h"
#include <intrin.h>
#include <algorithm>
#include <type_traits>

namespace {
const Game* detectGame() {
    const auto executable = GetModuleHandleW(nullptr);
    for (const auto& game : supportedGames)
        if (GetModuleHandleW(game.executable) == executable) return &game;
    return nullptr;
}

uintptr_t presentReturn;

template<class Desc, class Create>
HRESULT createChain(const Desc* original, Create create) {
    if (Config::startup().flipDiscard) {
        auto desc = *original;
        desc.SampleDesc = {1, 0};
        desc.BufferCount = std::max(2u, desc.BufferCount);
        desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        desc.Flags &= ~(DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH | DXGI_SWAP_CHAIN_FLAG_GDI_COMPATIBLE);
        if constexpr (std::is_same_v<Desc, DXGI_SWAP_CHAIN_DESC1>) {
            desc.Scaling = DXGI_SCALING_STRETCH;
            desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
        }
        const HRESULT hr = create(&desc);
        if (SUCCEEDED(hr)) return hr;
    }
    return create(original);
}

HRESULT createHwnd(IUnknown* device, HWND window, const DXGI_SWAP_CHAIN_DESC1* desc,
    const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* fullscreen, IDXGIOutput* output, IDXGISwapChain1** chain);
HRESULT createLegacy(const DXGI_SWAP_CHAIN_DESC* desc, IDXGISwapChain** chain);
HRESULT dispatch(void* object, uintptr_t argument, UINT flags);
int releaseGraphics();

decltype(&createHwnd) gameCreateHwnd;
decltype(&createLegacy) gameCreateLegacy;
decltype(&dispatch) gameDispatch;
decltype(&releaseGraphics) gameReleaseGraphics;

HRESULT createHwnd(IUnknown* device, HWND window, const DXGI_SWAP_CHAIN_DESC1* desc,
    const DXGI_SWAP_CHAIN_FULLSCREEN_DESC* fullscreen, IDXGIOutput* output, IDXGISwapChain1** chain) {
    return createChain(desc, [&](auto* request) {
        return gameCreateHwnd(device, window, request, fullscreen, output, chain);
    });
}

HRESULT createLegacy(const DXGI_SWAP_CHAIN_DESC* desc, IDXGISwapChain** chain) {
    return createChain(desc, [&](auto* request) { return gameCreateLegacy(request, chain); });
}

HRESULT dispatch(void* object, uintptr_t argument, UINT flags) {
    // Slot 8 is also used for adapter and RTV GetDesc. Preserve their full-width pointers.
    if (reinterpret_cast<uintptr_t>(_ReturnAddress()) != presentReturn)
        return gameDispatch(object, argument, flags);
    const UINT interval = MethodB::presenting() ? 0 : static_cast<UINT>(argument);
    const HRESULT result = Overlay::present(static_cast<IDXGISwapChain*>(object), interval, flags);
    if (result == S_OK && !(flags & DXGI_PRESENT_TEST)) MethodB::onPresented();
    return result;
}

int releaseGraphics() {
    MethodB::reset();
    Overlay::shutdown();
    return gameReleaseGraphics();
}
}

const Game* const currentGame = detectGame();

bool Hooks::installGraphics(const Graphics& graphics) {
    presentReturn = base + graphics.presentReturn;
    return attach(gameCreateHwnd, graphics.createHwnd, createHwnd) &&
           attach(gameCreateLegacy, graphics.createLegacy, createLegacy) &&
           attach(gameDispatch, graphics.dispatch, dispatch) &&
           attach(gameReleaseGraphics, graphics.release, releaseGraphics);
}

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH || DetourIsHelperProcess()) return TRUE;
    DetourRestoreAfterWith();
    if (!currentGame || DetourTransactionBegin() != NO_ERROR) return FALSE;
    DetourUpdateThread(GetCurrentThread());
    Hooks::base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    bool installed = false;
    switch (currentGame->id) {
    case GameId::LikeDreamer: installed = Hooks::installLikeDreamer(); break;
    case GameId::CosmoDreamer: installed = Hooks::installCosmoDreamer(); break;
    }
    if (!installed) {
        DetourTransactionAbort();
        return FALSE;
    }
    return DetourTransactionCommit() == NO_ERROR;
}
