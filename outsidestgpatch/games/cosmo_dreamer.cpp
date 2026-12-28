#include "../frame_interpolation_method_B/motion.h"
#include <algorithm>

namespace {
using namespace MethodB;
using Hooks::data;

// CosmoDreamer v2.40, x64. All offsets are relative to the executable.
constexpr Hooks::Graphics graphics{
    .createHwnd = 0x1D17C0, .createLegacy = 0x1D1AF0,
    .dispatch = 0x1D1030, .presentReturn = 0x1C840B, .release = 0x1C5390
};
constexpr Layout layout{
    .update = 0x0B9720, .drawDialogue = 0x0E4280, .drawText = 0x0F0780,
    .drawQueue = 0x09AD60, .stretch = 0x105DE0, .flip = 0x11C210,
    .head = 0xDF6B38, .tail = 0xDF6C28, .counts = 0xDF6C30, .dialogue = 0xDF78D0,
    .scene = 0xDF4C9C, .pause = 0xDF4D00, .fastForward = 0xDF78C8,
    .makeScreen = 0x11EE40, .copyScreen = 0x10B960, .selectScreen = 0x11FE60,
    .drawImage = 0x106A70, .clear = 0x103200, .drawMode = 0x11FE20,
    .stretchReturn = 0xB92D3, .flipReturn = 0xB92D8, .present = 0x1C7CA0,
    .inCombat = [](int scene) { return scene == 18 || scene == 19 || scene == 22 || scene == 31; }
};

struct Bullet {
    int alive, age, type;
    Vec position, origin;
    double distance;
    uint16_t angle, secondary;
    double speed;
};
static_assert(offsetof(Bullet, angle) == 40 && offsetof(Bullet, speed) == 48);

uintptr_t (*player)();
// CosmoDreamer draws the satellite on layer 40 and the player's aura on 51/52.
uintptr_t updatePlayer() {
    if (!collecting || !Config::current.playerBody) return player();
    auto* previous = tail();
    const auto result = player();
    const auto p = data<Vec>(0xDF5694);
    auto delta = velocity(data<uint16_t>(0xDF569C), data<double>(0xDF56A0));
    delta.x = std::clamp(p.x + delta.x, 0.f, 600.f) - p.x;
    delta.y = std::clamp(p.y + delta.y, 0.f, 720.f) - p.y;
    for (auto* s = after(previous); s; s = s->next) {
        if (s->layer == 40 && data<int>(0xDF5684) == 3 && (s->x != p.x || s->y != p.y)) {
            ++pending.options;
        } else if ((s->layer == 40 || s->layer == 51 || s->layer == 52 || s->layer == 90) &&
                   s->x == p.x && s->y == p.y) {
            pending.body = 1;
        } else continue;
        bindSprite(s, delta);
    }
    return result;
}

void (*shots)();
void updateShots() {
    auto* previous = tail();
    shots();
    if (!collecting || !Config::current.playerShots) return;
    auto* s = after(previous);
    for (auto* shot = data<Shot*>(0xDF6E58); shot && s; shot = shot->next) {
        // C6A20 emits several sprites for a single projectile, sometimes
        // offset from its center. Consume the whole group in append order.
        int count = 1, layer = 44;
        switch (shot->type) {
        case 0: case 1: case 2: case 3: case 4: case 7: case 8:
        case 12: case 13: case 20: case 21: break;
        case 5: case 6: count = 5; break;
        case 9: case 10: count = 4; break;
        case 15: case 17: case 19: layer = 50; break;
        case 25: layer = 60; break;
        default: continue;
        }
        while (s && s->layer != layer) s = s->next;
        if (!s) break;
        const auto delta = velocity(shot->angle, shot->speed);
        ++pending.shots;
        for (int i = 0; i < count && s && s->layer == layer; ++i, s = s->next)
            bindSprite(s, delta);
    }
}
}

bool Hooks::installCosmoDreamer() {
    return installGraphics(graphics) &&
           MethodB::install(layout) &&
           attach(player, 0x0C4A80, updatePlayer) &&
           attach(shots, 0x0C6A20, updateShots) &&
           EnemyHook<Bullet, 0x044C00>::install() &&
           EnemyHook<Bullet, 0x0452D0>::install() &&
           EnemyHook<Bullet, 0x0467B0>::install() &&
           EnemyHook<Bullet, 0x047900>::install() &&
           EnemyHook<Bullet, 0x047D20, displacement<Bullet>>::install() &&
           EnemyHook<Bullet, 0x048340>::install() &&
           EnemyHook<Bullet, 0x0486D0>::install() &&
           EnemyHook<Bullet, 0x048D90, displacement<Bullet>>::install() &&
           EnemyHook<Bullet, 0x049440, displacement<Bullet>>::install() &&
           EnemyHook<Bullet, 0x0496E0, displacement<Bullet>>::install();
}
