#pragma once

#include <windows.h>
#include <detours.h>
#include <cstdint>

namespace Hooks {
inline uintptr_t base;

template<class T> T& data(uintptr_t offset) { return *reinterpret_cast<T*>(base + offset); }
template<class Fn> Fn* game(uintptr_t offset) { return reinterpret_cast<Fn*>(base + offset); }

template<class Fn>
bool attach(Fn*& entry, uintptr_t offset, Fn* hook) {
    entry = game<Fn>(offset);
    return DetourAttach(reinterpret_cast<void**>(&entry), reinterpret_cast<void*>(hook)) == NO_ERROR;
}

struct Graphics {
    uintptr_t createHwnd, createLegacy, dispatch, presentReturn, release;
};
bool installGraphics(const Graphics& graphics);
bool installLikeDreamer();
bool installCosmoDreamer();
}
