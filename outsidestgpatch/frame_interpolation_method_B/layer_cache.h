#pragma once

#include <windows.h>
#include <cstdint>

namespace MethodB {
    struct Status {
        int body, options, shots, bullets;
        int presented, planned;
    };
    const Status& status();
    void onPresented();
    bool install(uintptr_t image);
    void reset();
    void updateDisplay(HWND window);
    int targetRate();
    bool presenting();
}
