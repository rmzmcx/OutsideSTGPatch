#pragma once

#include <cstdint>

namespace MethodB {
struct Layout {
    uintptr_t update, drawDialogue, drawText, drawQueue, stretch, flip;
    uintptr_t head, tail, counts, dialogue, scene, pause, fastForward;
    uintptr_t makeScreen, copyScreen, selectScreen, drawImage, clear, drawMode;
    uintptr_t stretchReturn, flipReturn, present;
    bool (*inCombat)(int scene);
};

struct Status {
    int body, options, shots, bullets;
    int presented, planned;
};

bool install(const Layout& layout);
void reset();
const Status& status();
void onPresented();
bool presenting();
}
