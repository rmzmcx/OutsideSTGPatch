#pragma once

#include <windows.h>
#include <chrono>

namespace Presentation {
using Clock = std::chrono::steady_clock;
constexpr int fps = 60;
void updateDisplay(HWND window);
int targetRate();

class Schedule {
    Clock::time_point frameStart;
    int lastRate = 0, phase = 0;
    HANDLE timer = nullptr;
public:
    int plan(int rate);
    void run(Clock::time_point start, int extras, bool (*replay)(float), int (*present)());
    void reset();
};
}
