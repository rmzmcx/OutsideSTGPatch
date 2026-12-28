#include "presentation_schedule.h"
#include "../config.h"
#include <algorithm>

namespace Presentation {
static int refresh = fps;

void updateDisplay(HWND window) {
    static HMONITOR previous;
    static ULONGLONG nextQuery;
    const auto monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    const auto now = GetTickCount64();
    if (monitor == previous && now < nextQuery) return;
    previous = monitor;
    nextQuery = now + 1000;
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    if (GetMonitorInfoW(monitor, &info) && EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode))
        refresh = static_cast<int>(mode.dmDisplayFrequency);
}

int targetRate() {
    const auto& config = Config::current;
    switch (config.rateMode) {
    case RateMode::Off: return 0;
    case RateMode::Display: return refresh;
    case RateMode::Whole: return std::max(1, refresh / fps) * fps;
    case RateMode::Multiple: return config.multiple * fps;
    case RateMode::Fixed: return config.fixedRate;
    }
    return 0;
}

int Schedule::plan(int rate) {
    frameStart = Clock::now();
    // Retain the fractional presentation count across scenes, in sixtieths.
    if (rate != lastRate) phase = 0;
    lastRate = rate;
    phase += std::clamp(rate, fps, 33 * fps) - fps;
    const int count = phase / fps;
    phase %= fps;
    return count;
}

void Schedule::run(Clock::time_point start, int extras, bool (*replay)(float), int (*present)()) {
    constexpr auto frame = std::chrono::nanoseconds(1000000000LL / fps);
    const auto step = frame / (extras + 1);
    // Reserve the measured game work, as in the reference scheduler. A late
    // batch loses its remaining slots instead of delaying the next update.
    const auto deadline = frameStart + frame - (start - frameStart);
    if (!timer) timer = CreateWaitableTimerExW(nullptr, nullptr,
        CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    for (int i = 1; i <= extras; ++i) {
        const auto target = start + step * i;
        if (target > deadline || Clock::now() >= target + step ||
            !replay(float(i) / (extras + 1))) break;
        const auto remaining = std::chrono::duration_cast<std::chrono::nanoseconds>(target - Clock::now());
        if (remaining.count() > 0) {
            LARGE_INTEGER due{};
            due.QuadPart = -(remaining.count() + 99) / 100;
            if (timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE))
                WaitForSingleObject(timer, INFINITE);
            else
                Sleep(static_cast<DWORD>(remaining.count() / 1000000));
        }
        if (Clock::now() >= deadline || present() < 0) break;
    }
}

void Schedule::reset() {
    phase = lastRate = 0;
    if (timer) CloseHandle(timer);
    timer = nullptr;
}
}
