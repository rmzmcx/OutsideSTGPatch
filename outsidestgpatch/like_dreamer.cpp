#include "config.h"
#include "overlay.h"
#include "frame_interpolation_method_B/layer_cache.h"
#include <detours.h>
#include <intrin.h>
#include <algorithm>
#include <type_traits>

namespace {
// Like Dreamer v2.20, x64. All offsets are relative to the executable.
const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(L"LikeDreamer.exe"));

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

auto gameCreateHwnd = reinterpret_cast<decltype(&createHwnd)>(base + 0x21F6E0);
auto gameCreateLegacy = reinterpret_cast<decltype(&createLegacy)>(base + 0x21FA10);
auto gameDispatch = reinterpret_cast<decltype(&dispatch)>(base + 0x21EF50);
auto gameReleaseGraphics = reinterpret_cast<decltype(&releaseGraphics)>(base + 0x20E0B0);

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
    if (reinterpret_cast<uintptr_t>(_ReturnAddress()) != base + 0x21112B)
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

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH || DetourIsHelperProcess()) return TRUE;
    DetourRestoreAfterWith();
    if (!base || DetourTransactionBegin() != NO_ERROR) return FALSE;
    DetourUpdateThread(GetCurrentThread());
    auto attach = []<typename Fn>(Fn& entry, Fn hook) {
        return DetourAttach(reinterpret_cast<PVOID*>(&entry), reinterpret_cast<PVOID>(hook));
    };
    if (attach(gameCreateHwnd, createHwnd) || attach(gameCreateLegacy, createLegacy) ||
        attach(gameDispatch, dispatch) || attach(gameReleaseGraphics, releaseGraphics) ||
        !MethodB::install(base)) {
        DetourTransactionAbort();
        return FALSE;
    }
    return DetourTransactionCommit() == NO_ERROR;
}
