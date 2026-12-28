#include "motion.h"
#include "../frame_interpolation/presentation_schedule.h"
#include <intrin.h>
#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace MethodB {
bool collecting;
Status pending;

namespace {
using Hooks::base;
using Hooks::data;
using Hooks::game;
using Counts = std::array<int, 128>;
constexpr int width = 1280, height = 720;
constexpr int back = -2;

const Layout* layout;
Presentation::Schedule schedule;
using DrawQueue = void(Sprite*, Counts*);
using Stretch = int(int, int, int, int, int, int);
DrawQueue* drawQueue;
Stretch* stretch;
void (*update)();
int (*flip)();
bool dynamicLayers, active, extraPresent, scheduled;
int background = -1, scratch = -1;
RECT output;
int source = -1;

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
Status completed;
}

// Each update appends a contiguous range. Bind nodes before the game frees
// the objects, then consume these bindings in queue order within this frame.
Sprite* tail() { return data<Sprite*>(layout->tail); }
Sprite* after(Sprite* previous) { return previous ? previous->next : data<Sprite*>(layout->head); }
void bindSprite(Sprite* node, Vec delta) {
    bindings.push_back({node, delta});
}

namespace {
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
    dynamicLayers = scheduled = false;
    source = -1;
    schedule.reset();
}

void beginFrame() {
    const int rate = data<int>(layout->fastForward) ? 0 : Presentation::targetRate();
    pending = {.planned = schedule.plan(rate)};
    scheduled = rate > Presentation::fps;
    dynamicLayers = false;
    source = -1;
    bindings.clear();
    const auto& config = Config::current;
    collecting = scheduled && (config.playerBody || config.playerShots || config.enemyBullets);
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
    auto& list = data<void*>(layout->dialogue);
    auto* saved = std::exchange(list, nullptr);
    drawQueue(head, counts);
    list = saved;
}

void capture(Sprite* head, Counts* counts) {
    const int scene = data<int>(layout->scene);
    if (!collecting || !layout->inCombat(scene) || data<int>(layout->pause)) {
        pending = {.planned = pending.planned};
        return drawQueue(head, counts);
    }
    const int first = pending.planned ? captureMotion(head) : 128;
    if (first == 128) return drawQueue(head, counts);

    // Use renderable DxLib surfaces for the GPU copy path.
    const auto makeScreen = game<int(int,int,int)>(layout->makeScreen);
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
    const int copied = game<int(int,int,int,int,int)>(layout->copyScreen)(0, 0, width, height, background);
    *counts = upper;
    dialogue.clear();
    dynamicLayers = copied >= 0;
    drawQueue(head, counts);
    *counts = original;
}

int compose(int x, int y, int right, int bottom, int image, int transparent) {
    if (scheduled && reinterpret_cast<uintptr_t>(_ReturnAddress()) == base + layout->stretchReturn) {
        output = {x, y, right, bottom};
        source = image;
    }
    return stretch(x, y, right, bottom, image, transparent);
}

bool replay(float fraction) {
    // DxLib retains the complete pre-overlay image until the next update.
    int image = source;
    if (dynamicLayers) {
        const auto select = game<int(int)>(layout->selectScreen);
        if (select(scratch) < 0) return false;
        const int result = game<int(int,int,int,int)>(layout->drawImage)(0, 0, background, 0);
        if (result >= 0) {
            for (auto& [s, p, delta] : commands) {
                s.x = p.x + delta.x * fraction;
                s.y = p.y + delta.y * fraction;
            }
            // The renderer reads the globals even when passed explicit arguments.
            auto& head = data<Sprite*>(layout->head);
            auto& counts = data<Counts>(layout->counts);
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
    game<int(void*)>(layout->clear)(nullptr);
    game<int(int)>(layout->drawMode)(1);
    return stretch(output.left, output.top, output.right, output.bottom, image, 0) >= 0;
}

int finishFrame() {
    if (reinterpret_cast<uintptr_t>(_ReturnAddress()) != base + layout->flipReturn) return flip();
    active = source >= 0 && !data<int>(layout->fastForward);
    const auto start = Presentation::Clock::now();
    const int result = flip();
    if (active && result >= 0 && pending.planned) {
        extraPresent = true;
        schedule.run(start, pending.planned, replay, game<int()>(layout->present));
        extraPresent = false;
    }
    completed = active ? pending : Status{};
    if (!active) discardFrame();
    active = false;
    source = -1;
    return result;
}
}

const Status& status() { return completed; }
void onPresented() {
    if (extraPresent) ++pending.presented;
}

bool presenting() { return active; }

void reset() {
    discardFrame();
    completed = {};
    background = scratch = -1;
}

bool install(const Layout& addresses) {
    using Hooks::attach;
    layout = &addresses;
    return attach(update, layout->update, beginFrame) &&
           attach(drawDialogue, layout->drawDialogue, dialogueLayer) &&
           attach(drawText, layout->drawText, recordText) &&
           attach(drawQueue, layout->drawQueue, capture) &&
           attach(stretch, layout->stretch, compose) &&
           attach(flip, layout->flip, finishFrame);
}
}
