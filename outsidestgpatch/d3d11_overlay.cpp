#include "config.h"
#include "overlay.h"
#include "frame_interpolation/presentation_schedule.h"
#include <algorithm>
#include <cstdio>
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
using Presentation::Clock;
Clock::time_point sampleStart;
UINT frames;
float presentRate;
HWND idleReadout;
const UINT_PTR sampleTimer = reinterpret_cast<UINT_PTR>(&sampleStart);
constexpr int sampleMs = 500;

void sampleRate() {
    const auto now = Clock::now();
    const auto elapsed = now - sampleStart;
    if (elapsed < std::chrono::milliseconds(sampleMs)) return;
    presentRate = frames / std::chrono::duration<float>(elapsed).count();
    sampleStart = now;
    frames = 0;
}

RECT rateBounds(int height) {
    const int margin = 8;
    const int line = std::clamp(height / 24, 24, 60);
    return {margin, height - margin - line, margin + line * 7, height - margin};
}

void drawRate(int height) {
    const RECT box = rateBounds(height);
    const float x = static_cast<float>(box.left), y = static_cast<float>(box.top);
    auto* list = ImGui::GetBackgroundDrawList();
    list->AddRectFilled({x, y}, {float(box.right), float(box.bottom)}, IM_COL32(0, 0, 0, 192));
    char text[40];
    std::snprintf(text, sizeof(text), "present %.1f fps", presentRate);
    list->AddText({x + 6, y + (box.bottom - box.top - ImGui::GetFontSize()) * .5f},
        IM_COL32(235, 235, 235, 255), text);
}

LRESULT CALLBACK paintIdle(HWND hwnd, UINT msg, WPARAM key, LPARAM data, UINT_PTR, DWORD_PTR) {
    if (msg != WM_PAINT) return DefSubclassProc(hwnd, msg, key, data);
    PAINTSTRUCT paint;
    HDC dc = BeginPaint(hwnd, &paint);
    RECT box;
    GetClientRect(hwnd, &box);
    FillRect(dc, &box, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(235, 235, 235));
    HFONT font = CreateFontW(-box.bottom * 2 / 3, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    auto previous = SelectObject(dc, font);
    box.left += 6;
    DrawTextW(dc, L"present 0.0 fps", -1, &box, DT_SINGLELINE | DT_VCENTER);
    SelectObject(dc, previous);
    DeleteObject(font);
    EndPaint(hwnd, &paint);
    return 0;
}

void clearIdle() {
    if (idleReadout) DestroyWindow(idleReadout);
    idleReadout = nullptr;
}

// A paused game can pump messages without ever submitting another back buffer.
// Cover the frozen counter only until the first successful Present.
void onSample(HWND hwnd) {
    sampleRate();
    if (!Config::current.showRate || presentRate || frames || IsIconic(hwnd) ||
        !IsWindowVisible(hwnd) || GetForegroundWindow() == hwnd) {
        clearIdle();
        return;
    }
    RECT client;
    GetClientRect(hwnd, &client);
    RECT box = rateBounds(client.bottom);
    MapWindowPoints(hwnd, nullptr, reinterpret_cast<POINT*>(&box), 2);
    if (!idleReadout) {
        idleReadout = CreateWindowExW(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_LAYERED | WS_EX_TRANSPARENT,
            L"STATIC", nullptr, WS_POPUP,
            0, 0, 0, 0, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        SetWindowSubclass(idleReadout, paintIdle, 1, 0);
        SetLayeredWindowAttributes(idleReadout, 0, 255, LWA_ALPHA);
    }
    SetWindowPos(idleReadout, nullptr, box.left, box.top, box.right - box.left,
        box.bottom - box.top, SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
}

LRESULT CALLBACK onMessage(HWND hwnd, UINT msg, WPARAM key, LPARAM data, UINT_PTR, DWORD_PTR) {
    if (msg == WM_TIMER && key == sampleTimer) {
        onSample(hwnd);
        return 0;
    }
    if (!Config::startup().overlay) return DefSubclassProc(hwnd, msg, key, data);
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
    if (!Config::startup().overlay && !Config::current.showRate) return;
    sampleStart = Clock::now();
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
    SetTimer(window, sampleTimer, sampleMs, nullptr);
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
    if (Config::current.showRate) drawRate(static_cast<int>(io.DisplaySize.y));
    if (Config::startup().overlay && Menu::visible()) Menu::draw(desc, interval, presentRate);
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
    if (!Config::startup().overlay && !Config::current.showRate && !Config::startup().flipDiscard)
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
    if (window && (Config::current.showRate || (Config::startup().overlay && Menu::visible())))
        draw(chain, desc, interval);
    const HRESULT result = chain->Present(interval, flags);
    context->OMSetRenderTargets(count, targets, depth.Get());
    for (auto* target : targets)
        if (target) target->Release();

    // Hidden frames skip ImGui, so measure successful presents independently.
    if (window) {
        if (result == S_OK) {
            ++frames;
            if (idleReadout) clearIdle();
        }
        sampleRate();
    }
    return result;
}

void shutdown() {
    if (window) {
        KillTimer(window, sampleTimer);
        clearIdle();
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
