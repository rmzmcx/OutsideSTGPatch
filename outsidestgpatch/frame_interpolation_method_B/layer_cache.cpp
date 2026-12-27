#include "layer_cache.h"
#include "../config.h"
#include <detours.h>
#include <intrin.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

namespace MethodB {
namespace {
using Clock = std::chrono::steady_clock;
using Counts = std::array<int, 128>;
constexpr int fps = 60;
constexpr int width = 1280, height = 720;
constexpr int back = -2;

// Like Dreamer v2.20 queues these records before drawing the 128 layers.
struct Sprite {
    int image, layer, kind;
    float x, y;
    uint16_t angle;
    double scaleX, scaleY;
    int red, green, blue, alpha, transparent, reverse;
    Sprite* next;
};
static_assert(sizeof(Sprite) == 72 && offsetof(Sprite, next) == 64);

uintptr_t base;
template<class T> T& data(uintptr_t offset) { return *reinterpret_cast<T*>(base + offset); }
template<class Fn> Fn* game(uintptr_t offset) { return reinterpret_cast<Fn*>(base + offset); }

using DrawQueue = void(Sprite*, Counts*);
using Stretch = int(int, int, int, int, int, int);
DrawQueue* drawQueue;
Stretch* stretch;
void (*update)();
int (*flip)();
Clock::time_point frameStart;
int refresh = fps;
int lastRate, phase, extras;
bool dynamicLayers, active;
int background = -1, scratch = -1;
RECT output;
int source = -1;
HANDLE timer;

struct Vec { float x, y; };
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
struct Bullet {
    int alive, age, image, type;
    Vec position, origin;
    float distance;
    uint16_t angle, secondary;
    double speed;
};
static_assert(offsetof(Shot, angle) == 28 && offsetof(Shot, next) == 56);
static_assert(offsetof(Bullet, angle) == 36 && offsetof(Bullet, speed) == 40);

struct Binding {
    Sprite* node;
    Vec delta;
};
struct Command {
    Sprite sprite;
    Vec position, delta;
};
std::vector<Binding> bindings;
std::vector<Command> commands;
Counts upper;
Status pending, completed;
bool collecting, extraPresent;

Vec velocity(uint16_t angle, double speed) {
    const double radians = angle * (std::numbers::pi / 32768);
    return {float(std::cos(radians) * speed), float(std::sin(radians) * speed)};
}

// Each update appends a contiguous range. Bind nodes before the game frees
// the objects, then consume these bindings in queue order within this frame.
Sprite* tail() { return data<Sprite*>(0xE4AAF8); }
Sprite* after(Sprite* previous) { return previous ? previous->next : data<Sprite*>(0xE4AA60); }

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
            bindings.push_back({s, {options[i].x - before[i].x, options[i].y - before[i].y}});
        } else if ((s->layer == 40 || s->layer == 90) && s->x == p.x && s->y == p.y) {
            bindings.push_back({s, delta});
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
        bindings.push_back({s, velocity(shot->angle, shot->speed)});
        ++pending.shots;
        s = s->next;
    }
    return result;
}

using EnemyUpdate = uintptr_t(Bullet*, uintptr_t);
template<int offset> EnemyUpdate* enemy;
template<int offset> uintptr_t updateEnemy(Bullet* bullet, uintptr_t arg) {
    if (!collecting || !Config::current.enemyBullets) return enemy<offset>(bullet, arg);
    auto* previous = tail();
    const auto before = bullet->position;
    const auto result = enemy<offset>(bullet, arg);
    if (previous == tail()) return result;

    Vec delta;
    if constexpr (offset == 0x06FAE0) {
        // Rotating ellipse. The game writes the transformed point directly.
        delta = {bullet->position.x - before.x, bullet->position.y - before.y};
    } else if constexpr (offset == 0x06FDB0) {
        const int turn = bullet->type == 58 ? 444 : -444;
        const auto current = velocity(bullet->angle, bullet->distance);
        const auto next = velocity(uint16_t(bullet->angle + turn), bullet->distance);
        delta = velocity(bullet->secondary, (bullet->age + 1) * 0.35 - 2);
        delta.x += next.x - current.x;
        delta.y += next.y - current.y;
    } else {
        delta = velocity(bullet->angle, bullet->speed);
    }
    ++pending.bullets;
    for (auto* s = after(previous); s; s = s->next)
        bindings.push_back({s, delta});
    return result;
}

int captureMotion(Sprite* head) {
    int first = 128;
    for (const auto& [node, delta] : bindings)
        if (delta.x || delta.y) first = std::min(first, node->layer);
    if (first == 128) return first;
    commands.clear();
    auto binding = bindings.begin();
    for (auto* s = head; s; s = s->next) {
        Vec delta{};
        if (binding != bindings.end() && binding->node == s)
            delta = binding++->delta;
        if (s->layer >= first) commands.push_back({*s, {s->x, s->y}, delta});
    }
    Sprite* next = nullptr;
    for (auto it = commands.rbegin(); it != commands.rend(); ++it) {
        it->sprite.next = next;
        next = &it->sprite;
    }
    return first;
}

void discardFrame() {
    dynamicLayers = false;
    source = -1;
    phase = extras = lastRate = 0;
}

void beginFrame() {
    frameStart = Clock::now();
    dynamicLayers = false;
    source = -1;
    pending = {};
    bindings.clear();

    // Schedule every normal output frame, including menus that skip drawQueue.
    // Replay fast-forward runs multiple updates before a single flip.
    const int rate = data<int>(0xE4B338) ? 0 : targetRate();
    if (rate != lastRate) phase = 0;
    lastRate = rate;
    phase += std::clamp(rate, fps, 33 * fps) - fps;
    extras = phase / fps;
    phase %= fps;
    pending.planned = extras;
    const auto& config = Config::current;
    collecting = rate > fps && (config.playerBody || config.playerShots || config.enemyBullets);
    update();
    collecting = false;
}

struct TextDraw {
    int x, y;
    std::string text;
    int color, font, edge, vertical;
};
std::vector<TextDraw> dialogue;
void (*drawDialogue)();
int (*drawText)(int, int, const char*, int, int, int, int);
bool recordingText;

int recordText(int x, int y, const char* text, int color, int font, int edge, int vertical) {
    if (recordingText)
        dialogue.push_back({x, y, text, color, font, edge, vertical});
    return drawText(x, y, text, color, font, edge, vertical);
}

void dialogueLayer() {
    if (extraPresent) {
        for (const auto& t : dialogue)
            drawText(t.x, t.y, t.text.c_str(), t.color, t.font, t.edge, t.vertical);
        return;
    }
    recordingText = dynamicLayers;
    drawDialogue();
    recordingText = false;
}

// Layer 120 advances dialogue and frees expired nodes even with zero layer
// counts. Only the original upper pass may see the live text list.
void drawWithoutLiveText(Sprite* head, Counts* counts) {
    auto& list = data<void*>(0xE4B7B8);
    auto* saved = std::exchange(list, nullptr);
    drawQueue(head, counts);
    list = saved;
}

void capture(Sprite* head, Counts* counts) {
    const int scene = data<int>(0xE495C0);
    if (!collecting || (scene != 20 && scene != 21 && scene != 42 && scene != 30) ||
        data<int>(0xE4A894)) {
        pending = {.planned = extras};
        return drawQueue(head, counts);
    }
    const int first = extras ? captureMotion(head) : 128;
    if (first == 128) return drawQueue(head, counts);

    // Use renderable DxLib surfaces for the GPU copy path.
    const auto makeScreen = game<int(int,int,int)>(0x156820);
    if (background < 0) background = makeScreen(width, height, 0);
    if (scratch < 0) scratch = makeScreen(width, height, 0);
    if (background < 0 || scratch < 0) {
        discardFrame();
        return drawQueue(head, counts);
    }
    const Counts original = *counts;
    upper = original;
    std::fill_n(upper.begin(), first, 0);
    std::fill(counts->begin() + first, counts->end(), 0);
    drawWithoutLiveText(head, counts);
    const int copied = game<int(int,int,int,int,int)>(0x143340)(0, 0, width, height, background);
    *counts = upper;
    dialogue.clear();
    dynamicLayers = copied >= 0;
    drawQueue(head, counts);
    *counts = original;
}

int compose(int x, int y, int right, int bottom, int image, int transparent) {
    if (lastRate > fps && reinterpret_cast<uintptr_t>(_ReturnAddress()) == base + 0xF609B) {
        output = {x, y, right, bottom};
        source = image;
    }
    return stretch(x, y, right, bottom, image, transparent);
}

bool replay(float fraction) {
    // DxLib retains the complete pre-overlay image until the next update.
    int image = source;
    if (dynamicLayers) {
        const auto select = game<int(int)>(0x157840);
        if (select(scratch) < 0) return false;
        const int result = game<int(int,int,int,int)>(0x13E450)(0, 0, background, 0);
        if (result >= 0) {
            for (auto& [s, p, delta] : commands) {
                s.x = p.x + delta.x * fraction;
                s.y = p.y + delta.y * fraction;
            }
            // The renderer reads the globals even when passed explicit arguments.
            auto& head = data<Sprite*>(0xE4AA60);
            auto& counts = data<Counts>(0xE4AB00);
            auto* oldHead = head;
            const auto oldCounts = counts;
            head = &commands.front().sprite;
            counts = upper;
            drawWithoutLiveText(head, &counts);
            head = oldHead;
            counts = oldCounts;
        }
        if (select(back) < 0 || result < 0) return false;
        image = scratch;
    }
    game<int(void*)>(0x13ABE0)(nullptr);
    game<int(int)>(0x157800)(1);
    return stretch(output.left, output.top, output.right, output.bottom, image, 0) >= 0;
}

int finishFrame() {
    if (reinterpret_cast<uintptr_t>(_ReturnAddress()) != base + 0xF60A0) return flip();
    active = source >= 0 && !data<int>(0xE4B338);
    const auto start = Clock::now();
    const int result = flip();
    if (active && result >= 0 && extras) {
        constexpr auto frame = std::chrono::nanoseconds(1000000000LL / fps);
        const auto step = frame / (extras + 1);
        // Reserve the measured game work, as in the reference scheduler. A late
        // batch loses its remaining slots instead of delaying the next update.
        const auto deadline = frameStart + frame - (start - frameStart);
        if (!timer) timer = CreateWaitableTimerExW(nullptr, nullptr,
            CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        extraPresent = true;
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
            if (Clock::now() >= deadline || game<int()>(0x2109C0)() < 0) break;
        }
        extraPresent = false;
    }
    completed = active ? pending : Status{};
    if (!active) discardFrame();
    active = false;
    source = -1;
    extras = 0;
    return result;
}
}

const Status& status() { return completed; }
void onPresented() {
    if (extraPresent) ++pending.presented;
}

bool presenting() { return active; }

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

void reset() {
    discardFrame();
    completed = {};
    background = scratch = -1;
    if (timer) CloseHandle(timer);
    timer = nullptr;
}

template<class Fn>
bool attach(Fn*& entry, uintptr_t offset, Fn* hook) {
    entry = game<Fn>(offset);
    return DetourAttach(reinterpret_cast<void**>(&entry), reinterpret_cast<void*>(hook)) == NO_ERROR;
}

template<int offset> bool attachEnemy() {
    return attach(enemy<offset>, offset, updateEnemy<offset>);
}

bool install(uintptr_t image) {
    base = image;
    return attach(update, 0x0F6500, beginFrame) &&
           attach(player, 0x1071F0, updatePlayer) &&
           attach(shots, 0x109D80, updateShots) &&
           attachEnemy<0x06C390>() && attachEnemy<0x06F8A0>() &&
           attachEnemy<0x06EAC0>() && attachEnemy<0x06CB80>() &&
           attachEnemy<0x06FAE0>() && attachEnemy<0x06FDB0>() &&
           attach(drawDialogue, 0x12E700, dialogueLayer) &&
           attach(drawText, 0x15C2C0, recordText) &&
           attach(drawQueue, 0x0C8590, capture) &&
           attach(stretch, 0x13D7C0, compose) &&
           attach(flip, 0x153BF0, finishFrame);
}
}
