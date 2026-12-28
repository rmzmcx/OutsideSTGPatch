#include "../frame_interpolation_method_B/motion.h"
#include <algorithm>
#include <array>

namespace {
using namespace MethodB;
using Hooks::data;

// Like Dreamer v2.20, x64. All offsets are relative to the executable.
constexpr Hooks::Graphics graphics{
    .createHwnd = 0x21F6E0, .createLegacy = 0x21FA10,
    .dispatch = 0x21EF50, .presentReturn = 0x21112B, .release = 0x20E0B0
};
constexpr Layout layout{
    .update = 0x0F6500, .drawDialogue = 0x12E700, .drawText = 0x15C2C0,
    .drawQueue = 0x0C8590, .stretch = 0x13D7C0, .flip = 0x153BF0,
    .head = 0xE4AA60, .tail = 0xE4AAF8, .counts = 0xE4AB00, .dialogue = 0xE4B7B8,
    .scene = 0xE495C0, .pause = 0xE4A894, .fastForward = 0xE4B338,
    .makeScreen = 0x156820, .copyScreen = 0x143340, .selectScreen = 0x157840,
    .drawImage = 0x13E450, .clear = 0x13ABE0, .drawMode = 0x157800,
    .stretchReturn = 0xF609B, .flipReturn = 0xF60A0, .present = 0x2109C0,
    .inCombat = [](int scene) { return scene == 20 || scene == 21 || scene == 42 || scene == 30; }
};

struct Bullet {
    int alive, age, image, type;
    Vec position, origin;
    float distance;
    uint16_t angle, secondary;
    double speed;
};
static_assert(offsetof(Bullet, angle) == 36 && offsetof(Bullet, speed) == 40);

Vec orbit(const Bullet& bullet, Vec) {
    const int turn = bullet.type == 58 ? 444 : -444;
    const auto current = velocity(bullet.angle, bullet.distance);
    const auto next = velocity(uint16_t(bullet.angle + turn), bullet.distance);
    auto delta = velocity(bullet.secondary, (bullet.age + 1) * 0.35 - 2);
    delta.x += next.x - current.x;
    delta.y += next.y - current.y;
    return delta;
}

using Options = std::array<Vec, 4>;
uintptr_t (*player)();
uintptr_t updatePlayer() {
    if (!collecting || !Config::current.playerBody) return player();
    auto* previous = tail();
    const auto before = data<Options>(0xE48954);
    const auto result = player();
    const auto& options = data<Options>(0xE48954);
    const auto p = data<Vec>(0xE48928);
    // The game has already resolved input, focus speed and respawn lockout.
    auto delta = velocity(data<uint16_t>(0xE48938), data<double>(0xE48940));
    const float nextX = p.x + 1.2f * delta.x;
    delta.x = std::clamp(nextX, nextX / 6 + 4, nextX / 6 + 596) - p.x;
    delta.y = std::clamp(p.y + delta.y, 4.f, 716.f) - p.y;
    for (auto* s = after(previous); s; s = s->next) {
        if (s->layer == 44 && pending.options < 4) {
            const int i = pending.options++;
            bindSprite(s, {options[i].x - before[i].x, options[i].y - before[i].y});
        } else if ((s->layer == 40 || s->layer == 90) && s->x == p.x && s->y == p.y) {
            bindSprite(s, delta);
            pending.body = 1;
        }
    }
    return result;
}

double (*shots)(double, uintptr_t, int, int);
double updateShots(double a, uintptr_t b, int c, int d) {
    auto* previous = tail();
    const auto result = shots(a, b, c, d);
    if (!collecting || !Config::current.playerShots) return result;
    auto* s = after(previous);
    for (auto* shot = data<Shot*>(0xE4AD18); shot && s; shot = shot->next) {
        if (unsigned(shot->type) > 10 && shot->type != 16) continue;
        const int layer = shot->type == 16 ? 60 : 44;
        while (s && (s->layer != layer || s->x != shot->position.x || s->y != shot->position.y))
            s = s->next;
        if (!s) break;
        bindSprite(s, velocity(shot->angle, shot->speed));
        ++pending.shots;
        s = s->next;
    }
    return result;
}
}

bool Hooks::installLikeDreamer() {
    return installGraphics(graphics) &&
           MethodB::install(layout) &&
           attach(player, 0x1071F0, updatePlayer) &&
           attach(shots, 0x109D80, updateShots) &&
           EnemyHook<Bullet, 0x06C390>::install() &&
           EnemyHook<Bullet, 0x06F8A0>::install() &&
           EnemyHook<Bullet, 0x06EAC0>::install() &&
           EnemyHook<Bullet, 0x06CB80>::install() &&
           EnemyHook<Bullet, 0x06FAE0, displacement<Bullet>>::install() &&
           EnemyHook<Bullet, 0x06FDB0, orbit>::install();
}
