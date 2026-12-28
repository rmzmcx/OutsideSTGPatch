#include "config.h"
#include "overlay.h"
#include "frame_interpolation/presentation_schedule.h"
#include <algorithm>
#include <commctrl.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace Overlay {
using Microsoft::WRL::ComPtr;

namespace {
HWND window;
ComPtr<ID3D11Device> device;
ComPtr<ID3D11DeviceContext> context;
ULONGLONG sampleStart;
UINT frames;
float presentRate;

LRESULT CALLBACK onMessage(HWND hwnd, UINT msg, WPARAM key, LPARAM data, UINT_PTR, DWORD_PTR) {
    if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && !(data & (1LL << 30)) &&
        Menu::handleKey(static_cast<UINT>(key)))
        return 0;
    if (Menu::visible()) {
        if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, key, data)) return 1;
        if (msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST && ImGui::GetIO().WantCaptureMouse)
            return 0;
    }
    return DefSubclassProc(hwnd, msg, key, data);
}

void initialize(HWND hwnd, ID3D11Device* current) {
    device = current;
    device->GetImmediateContext(&context);
    if (!Config::startup().overlay) return;
    sampleStart = GetTickCount64();
    frames = 0;
    presentRate = 0;
    window = hwnd;
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    ImGui_ImplWin32_Init(window);
    ImGui_ImplDX11_Init(device.Get(), context.Get());
    Menu::initialize();
    SetWindowSubclass(window, onMessage, 1, 0);
}

void draw(IDXGISwapChain* chain, const DXGI_SWAP_CHAIN_DESC& desc, UINT interval) {
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    auto& io = ImGui::GetIO();
    if (io.DisplaySize.x <= 0 || io.DisplaySize.y <= 0) return;
    Menu::prepareFont();
    io.DisplayFramebufferScale = {desc.BufferDesc.Width / io.DisplaySize.x,
                                  desc.BufferDesc.Height / io.DisplaySize.y};
    const float scale = std::clamp(io.DisplaySize.y / 720.f, .8f, 2.f);
    auto& style = ImGui::GetStyle();
    if (style.FontScaleMain != scale) {
        style = ImGuiStyle{};
        style.ScaleAllSizes(scale);
        style.FontScaleMain = scale;
        style.MouseCursorScale = scale;
    }
    ImGui::NewFrame();
    Menu::draw(desc, interval, presentRate);
    ImGui::Render();
    if (!ImGui::GetDrawData()->TotalVtxCount) return;

    // Do not hold a back buffer across the game's ResizeBuffers or device teardown.
    ComPtr<ID3D11Texture2D> buffer;
    ComPtr<ID3D11RenderTargetView> target;
    if (FAILED(chain->GetBuffer(0, IID_PPV_ARGS(&buffer))) ||
        FAILED(device->CreateRenderTargetView(buffer.Get(), nullptr, &target))) return;
    context->OMSetRenderTargets(1, target.GetAddressOf(), nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
}
}

HRESULT present(IDXGISwapChain* chain, UINT interval, UINT flags) {
    DXGI_SWAP_CHAIN_DESC desc{};
    ComPtr<ID3D11Device> current;
    if (FAILED(chain->GetDesc(&desc)) || FAILED(chain->GetDevice(IID_PPV_ARGS(&current))))
        return chain->Present(interval, flags);
    Presentation::updateDisplay(desc.OutputWindow);
    if (!Config::startup().overlay && !Config::startup().flipDiscard)
        return chain->Present(interval, flags);
    if (device != current || (window && window != desc.OutputWindow)) {
        shutdown();
        initialize(desc.OutputWindow, current.Get());
    }

    // Flip presentation unbinds buffer 0. Restore the game's target after Present
    // so the D3D11 state agrees with the engine's cached bindings.
    UINT count = D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT;
    ID3D11RenderTargetView* targets[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
    ComPtr<ID3D11DepthStencilView> depth;
    context->OMGetRenderTargets(count, targets, &depth);
    while (count && !targets[count - 1]) --count;
    if (window && Menu::visible()) draw(chain, desc, interval);
    const HRESULT result = chain->Present(interval, flags);
    context->OMSetRenderTargets(count, targets, depth.Get());
    for (auto* target : targets)
        if (target) target->Release();

    // Hidden frames skip ImGui, so measure successful presents independently.
    if (window) {
        if (result == S_OK) ++frames;
        const auto now = GetTickCount64();
        if (now - sampleStart >= 1000) {
            presentRate = frames * 1000.f / static_cast<float>(now - sampleStart);
            frames = 0;
            sampleStart = now;
        }
    }
    return result;
}

void shutdown() {
    if (window) {
        RemoveWindowSubclass(window, onMessage, 1);
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        window = nullptr;
    }
    context.Reset();
    device.Reset();
}
}
