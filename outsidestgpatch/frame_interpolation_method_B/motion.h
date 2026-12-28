#pragma once

#include "../config.h"
#include "../games/hooks.h"
#include "layer_cache.h"
#include <cmath>
#include <cstddef>
#include <numbers>

namespace MethodB {
// Both games append the same 72-byte records to a 128-layer queue.
struct Sprite {
    int image, layer, kind;
    float x, y;
    uint16_t angle;
    double scaleX, scaleY;
    int red, green, blue, alpha, transparent, reverse;
    Sprite* next;
};
static_assert(sizeof(Sprite) == 72 && offsetof(Sprite, next) == 64);

struct Vec { float x, y; };
inline Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y}; }
inline Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y}; }

struct Shot {
    int alive, age, type;
    Vec position;
    Vec origin;
    uint16_t angle;
    double speed;
    int damage;
    float radius, size;
    Shot* next;
};
static_assert(offsetof(Shot, angle) == 28 && offsetof(Shot, next) == 56);

inline Vec velocity(uint16_t angle, double speed) {
    const double radians = angle * (std::numbers::pi / 32768);
    return {float(std::cos(radians) * speed), float(std::sin(radians) * speed)};
}

// Game hooks append bindings in queue order during the current update.
extern bool collecting;
extern Status pending;
Sprite* tail();
Sprite* after(Sprite* previous);
void bindSprite(Sprite* node, Vec delta);

// Match only within this update. A missing optional sprite must not consume
// the following projectile's draw calls.
inline Sprite* takeSprite(Sprite*& cursor, int layer, Vec center, int image = -1) {
    for (auto* s = cursor; s; s = s->next) {
        if (s->layer != layer || s->x != center.x || s->y != center.y) continue;
        if (image != -1 && s->image != image) continue;
        cursor = s->next;
        return s;
    }
    return nullptr;
}

inline void bindOrbit(Sprite* sprite, Vec nextCenter, int nextAngle, double nextRadius) {
    const auto next = nextCenter + velocity(uint16_t(nextAngle), nextRadius);
    bindSprite(sprite, next - Vec{sprite->x, sprite->y});
}

// Both games draw a barrier as two overlapping discs followed by lights.
inline bool bindDiscs(Sprite*& cursor, const Shot& shot, int image, Vec next) {
    auto* first = takeSprite(cursor, 60, shot.position, image);
    if (!first || !cursor || cursor->layer != 60 || cursor->image != image) return false;
    const auto delta = next - shot.position;
    bindSprite(first, delta);
    bindSprite(cursor, delta);
    cursor = cursor->next;
    ++pending.shots;
    return true;
}

template<class T> Vec linear(const T& bullet, Vec) {
    return velocity(bullet.angle, bullet.speed);
}

// Some patterns use the speed field for rotation and write a transformed point.
template<class T> Vec displacement(const T& bullet, Vec before) {
    return bullet.position - before;
}

template<class T, int offset, Vec (*motion)(const T&, Vec) = linear<T>,
         bool (*include)(const Sprite&) = nullptr>
struct EnemyHook {
    static inline uintptr_t (*original)(T*, uintptr_t);

    static uintptr_t update(T* bullet, uintptr_t arg) {
        if (!collecting || !Config::current.enemyBullets) return original(bullet, arg);
        auto* previous = tail();
        const auto before = bullet->position;
        const auto result = original(bullet, arg);
        if (previous == tail()) return result;

        const auto delta = motion(*bullet, before);
        ++pending.bullets;
        for (auto* s = after(previous); s; s = s->next) {
            if constexpr (include != nullptr) {
                if (!include(*s)) continue;
            }
            bindSprite(s, delta);
        }
        return result;
    }

    static bool install() { return Hooks::attach(original, offset, update); }
};
}
