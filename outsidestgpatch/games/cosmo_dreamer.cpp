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

Vec nextPlayer() {
    const auto p = data<Vec>(0xDF5694);
    const auto delta = velocity(data<uint16_t>(0xDF569C), data<double>(0xDF56A0));
    return {std::clamp(p.x + delta.x, 0.f, 600.f), std::clamp(p.y + delta.y, 0.f, 720.f)};
}

uintptr_t (*player)();
uintptr_t updatePlayer() {
    if (!collecting || !Config::current.playerBody) return player();
    auto* previous = tail();
    const auto result = player();
    const auto p = data<Vec>(0xDF5694);
    const auto next = nextPlayer();
    for (auto* s = after(previous); s; s = s->next) {
        if (s->layer == 40 && s->image == data<int>(0xDF5FA8)) continue; // Blast[2]
        if (s->layer == 40 && data<int>(0xDF5684) == 3 && (s->x != p.x || s->y != p.y)) {
            const int angle = data<uint16_t>(0xDF56B4);
            int turn = 0;
            if (!data<int>(0xDF56C8)) {
                const int target = data<int>(0xDF6844) == 1 ? 43152 :
                                   data<int>(0xDF6840) == 1 ? 55152 : 49152;
                turn = std::clamp(target - angle, -600, 600);
            }
            bindOrbit(s, next, angle + turn, 64);
            ++pending.options;
        } else if ((s->layer == 40 || s->layer == 51 || s->layer == 52 || s->layer == 90) &&
                   s->x == p.x && s->y == p.y) {
            bindSprite(s, next - p);
            pending.body = 1;
        }
    }
    return result;
}

void bindBarrier(Sprite*& cursor, const Shot& shot, Vec next) {
    if (!bindDiscs(cursor, shot, data<int>(0xDF696C), next)) return;
    // CA068 flips the signed radius on tick 164. Don't sweep through the
    // center between the two phases. Age has already advanced after drawing.
    double radius = shot.radius;
    if (shot.age < 16) radius = 200 * std::sin(shot.age * std::numbers::pi / 32);
    if (shot.age > 164)
        radius = std::copysign(200 * std::sin(std::max(0, 180 - shot.age) * std::numbers::pi / 32), shot.radius);
    for (int arm = 0; arm < 3; ++arm) {
        for (int i = 0; i < 8; ++i) {
            if (!cursor || cursor->layer != 60 || cursor->image != data<int>(0xDF5FB8)) return;
            bindOrbit(cursor, next, 21845 * arm + 48 * shot.age + 2730 * i, radius);
            cursor = cursor->next;
        }
    }
}

Vec orbitDelta(const Shot& shot, Vec next) {
    const int turn = shot.type == 29 ? 999 : -1111;
    double radius = shot.type == 29 ? 160 : 220;
    if (shot.age < 120)
        radius *= std::sin(shot.age * std::numbers::pi / 240);
    else if (shot.age >= 360)
        radius *= std::sin((420 - shot.age) * std::numbers::pi / 120);
    return next + velocity(uint16_t(shot.angle + turn), radius) - shot.position;
}

void (*shots)();
void updateShots() {
    auto* previous = tail();
    shots();
    const auto& config = Config::current;
    if (!collecting || (!config.playerShots && !config.playerBody)) return;
    const auto next = nextPlayer();
    auto* s = after(previous);
    for (auto* shot = data<Shot*>(0xDF6E58); shot && s; shot = shot->next) {
        if (shot->type == 11) {
            // The gem closes a tenth of the gap each tick. Its angle aims the shots.
            if (!config.playerBody) continue;
            auto* gem = takeSprite(s, 43, shot->position);
            if (!gem) continue;
            const auto gap = next + shot->origin - shot->position;
            bindSprite(gem, {gap.x / 10, gap.y / 10});
            ++pending.options;
            continue;
        }
        if (!config.playerShots) continue;
        int count = 1, layer = 44, image = -1;
        auto center = shot->position;
        switch (shot->type) {
        case 0: case 1: case 2: case 3: case 4: case 7: case 8:
        case 12: case 13: case 20: case 21: break;
        case 5: case 6: count = 5; break;
        case 9: case 10:
            center = center + (shot->type == 9 ? Vec{30, -60} : Vec{40, -10});
            count = 4;
            break;
        case 15: case 17: case 19:
            layer = 50;
            image = data<int>(0xDF6960); // Bomb[0] and Bomb[1] share a center.
            count = 2;
            break;
        case 23:
            if (shot->age > 30) continue;
            center = data<Vec>(0xDF5694);
            layer = 45;
            image = data<int>(0xDF5FA8);
            break;
        case 25:
            layer = 60;
            image = data<int>(0xDF5FB4); // Laser segment fired by type 24.
            break;
        case 26:
            bindBarrier(s, *shot, next);
            continue;
        case 29: case 30:
            layer = 60;
            image = data<int>(0xDF5DF0);
            count = 2;
            break;
        default: continue;
        }
        auto* first = takeSprite(s, layer, center, image);
        if (!first) continue;
        if (count == 2 && (!s || s->layer != layer || s->x != center.x || s->y != center.y ||
                           s->image != data<int>(layer == 50 ? 0xDF6964 : 0xDF5DF4))) continue;
        Vec delta;
        if (shot->type == 23) delta = next - center;
        else if (shot->type == 29 || shot->type == 30) delta = orbitDelta(*shot, next);
        else delta = velocity(shot->angle, shot->speed);
        bindSprite(first, delta);
        ++pending.shots;
        for (int i = 1; i < count && s && s->layer == layer; ++i, s = s->next)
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
