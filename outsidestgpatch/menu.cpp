#include "config.h"
#include "game.h"
#include "frame_interpolation/presentation_schedule.h"
#include "overlay.h"
#include "frame_interpolation_method_B/layer_cache.h"
#include <imgui.h>
#include <algorithm>

namespace Menu {
namespace {
bool open;
bool capturing;
ULONGLONG hintUntil;
std::string fontPaths[3];
int fontLanguage = -1;

const char* tr(const char* zh, const char* en, const char* ja) {
    if (fontLanguage == 0) return zh;
    if (fontLanguage == 2) return ja;
    return en;
}

void keysTab() {
    auto& config = Config::current;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(tr("打开面板", "Overlay key", "パネルを開く"));
    ImGui::SameLine();
    if (ImGui::Button(config.hotkey.text().c_str(), {12 * ImGui::GetFontSize(), 0}))
        capturing = !capturing;
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", tr("单击按钮更改按键，可组合 Ctrl、Shift 和 Alt。",
            "Click to rebind. Combine a key with Ctrl, Shift or Alt.",
            "クリックして変更します。Ctrl、Shift、Alt と組み合わせられます。"));
    if (capturing)
        ImGui::TextDisabled("%s", tr("请按下新按键，Esc 取消", "Press a new key, Esc to cancel",
            "新しいキーを押してください。Esc でキャンセル"));
    ImGui::Separator();
    ImGui::TextUnformatted(tr("语言", "Language", "言語"));
    const char* labels[] = {tr("简体中文", "Simplified Chinese", "中国語（簡体字）"),
                            "English", tr("日语", "Japanese", "日本語")};
    for (int i = 0; i < 3; ++i) {
        if (i) ImGui::SameLine();
        ImGui::BeginDisabled(i != 1 && fontPaths[i].empty());
        if (ImGui::RadioButton(labels[i], &config.language, i)) Config::save();
        ImGui::EndDisabled();
    }
}

const char* effectName(DXGI_SWAP_EFFECT effect) {
    switch (effect) {
    case DXGI_SWAP_EFFECT_DISCARD: return "Discard";
    case DXGI_SWAP_EFFECT_SEQUENTIAL: return "Sequential";
    case DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL: return "Flip Sequential";
    case DXGI_SWAP_EFFECT_FLIP_DISCARD: return "Flip Discard";
    default: return "?";
    }
}

void interpolationStatus() {
    const auto& config = Config::current;
    const auto& counts = MethodB::status();
    ImGui::TextUnformatted(tr("补帧状况（上一逻辑帧）", "Interpolation (last logic frame)", "補間状況（直前の論理フレーム）"));
    ImGui::Text("%s: %d / %d", tr("实际补帧 / 计划补帧", "Presented / planned extras", "表示済み / 予定の補間枚数"),
        counts.presented, counts.planned);
    auto objects = [](const char* name, bool enabled, int count) {
        if (enabled) ImGui::Text("%s: %d", name, count);
        else ImGui::TextDisabled("%s: %s", name, tr("关闭", "Off", "オフ"));
    };
    objects(tr("自机", "Player", "自機"), config.playerBody, counts.body);
    objects(tr("子机", "Options", "オプション"), config.playerBody, counts.options);
    objects(tr("自机弹", "Player shots", "自機ショット"), config.playerShots, counts.shots);
    objects(tr("敌弹", "Enemy bullets", "敵弾"), config.enemyBullets, counts.bullets);
    ImGui::Separator();
}

void infoTab(const DXGI_SWAP_CHAIN_DESC& desc, UINT interval, float presentRate) {
    ImGui::Text("%s  |  x64  |  Direct3D 11", currentGame->title);
    ImGui::Separator();
    ImGui::Text("%s: %.2f fps", tr("呈现帧率", "Present rate", "表示フレームレート"), presentRate);
    if (Config::current.rateMode != RateMode::Off)
        ImGui::Text("%s: %d fps", tr("B 方案目标", "Method B target", "方式 B の目標"), Presentation::targetRate());
    ImGui::Text("%s: %u × %u  (%s)", tr("分辨率", "Resolution", "解像度"),
        desc.BufferDesc.Width, desc.BufferDesc.Height,
        desc.Windowed ? tr("窗口", "Windowed", "ウィンドウ") : tr("全屏", "Fullscreen", "フルスクリーン"));
    ImGui::Text("%s: %u", tr("同步间隔", "Sync interval", "同期間隔"), interval);
    ImGui::Text("%s: %u", tr("缓冲区数量", "Buffers", "バッファ数"), desc.BufferCount);
    ImGui::Text("%s: %s", tr("交换模式", "Swap effect", "スワップ効果"), effectName(desc.SwapEffect));
    if (Config::startup().flipDiscard && desc.SwapEffect != DXGI_SWAP_EFFECT_FLIP_DISCARD)
        ImGui::TextColored({1, .75f, .35f, 1}, "%s", tr("Flip Discard 未生效，正在使用游戏原设置。",
            "Flip Discard unavailable. Using the game's swap chain.",
            "Flip Discard を適用できなかったため、ゲームの設定を使用しています。"));
    ImGui::Separator();
    if (Config::current.showInterpolation && Config::current.rateMode != RateMode::Off)
        interpolationStatus();
    ImGui::TextDisabled("OutsideSTGPatch v1.0");
}

void option(const char* label, bool& value, const char* help, bool restart) {
    if (ImGui::Checkbox(label, &value)) Config::save();
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", help);
    if (restart) {
        ImGui::SameLine();
        ImGui::TextDisabled("%s", tr("重启后生效", "Restart to apply", "再起動後に反映"));
    }
}

void rateInput(bool fixed) {
    auto& config = Config::current;
    int& value = fixed ? config.fixedRate : config.multiple;
    // Keep partially typed numbers out of the presentation scheduler.
    static int draft;
    static int editFrame = -1;
    static RateMode editing = RateMode::Off;
    if (editing != config.rateMode || editFrame != ImGui::GetFrameCount() - 1)
        draft = value;
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 10);
    ImGui::InputInt(fixed ? "##fixed_rate" : "##per_frame",
        &draft, fixed ? 10 : 1, fixed ? 60 : 10);
    const bool active = ImGui::IsItemActive();
    editing = active ? config.rateMode : RateMode::Off;
    editFrame = ImGui::GetFrameCount();
    const int next = std::clamp(draft, fixed ? 60 : 2, fixed ? 1980 : 33);
    if (!active && draft != value && next != value) {
        value = next;
        Config::save();
    }
    ImGui::SameLine();
    ImGui::TextUnformatted(fixed ? "fps" : "×");
}

void interpolationOptions() {
    auto& config = Config::current;
    ImGui::TextUnformatted(tr("补帧（B 方案）", "Frame interpolation (Method B)", "フレーム補間（方式 B）"));
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", tr("整数倍模式取屏幕刷新率以内最大的 60 fps 整数倍。\n目标高于 60 fps 时，战斗中外推所选对象，菜单和暂停时重复呈现完整画面。\nReplay 快进时停止补帧。",
            "Whole uses the highest multiple of 60 within the display rate.\nAbove 60 fps, selected objects are extrapolated in combat. Menus and pauses repeat the full frame.\nReplay fast-forward skips extra frames.",
            "整数倍はリフレッシュレート以下の最大の 60 fps の倍数です。\n目標が 60 fps を超えると、戦闘中は選択した対象を外挿し、メニューや一時停止中は同じ画面を再表示します。\nリプレイ早送り中は補間を停止します。"));
    const char* choices[] = {
        tr("关闭", "Off", "オフ"), tr("跟随刷新率", "Display", "画面に合わせる"),
        tr("最大整数倍", "Whole", "最大整数倍"), tr("指定倍数", "Multiplier", "倍率指定"),
        tr("固定帧率", "Fixed FPS", "固定 FPS")
    };
    for (int i = 0; i < 5; ++i) {
        if (i && i != 3) ImGui::SameLine();
        const auto mode = static_cast<RateMode>(i);
        if (ImGui::RadioButton(choices[i], mode == config.rateMode)) {
            config.rateMode = mode;
            Config::save();
        }
    }
    if (config.rateMode == RateMode::Multiple || config.rateMode == RateMode::Fixed)
        rateInput(config.rateMode == RateMode::Fixed);
    if (ImGui::Checkbox(tr("自机与子机", "Player and options", "自機とオプション"), &config.playerBody)) Config::save();
    ImGui::SameLine();
    if (ImGui::Checkbox(tr("自机弹", "Player shots", "自機ショット"), &config.playerShots)) Config::save();
    ImGui::SameLine();
    if (ImGui::Checkbox(tr("敌弹", "Enemy bullets", "敵弾"), &config.enemyBullets)) Config::save();
}

void configTab() {
    auto& config = Config::current;
    ImGui::Text("%s: OutsideSTGPatch.ini", tr("当前配置文件", "Active config", "設定ファイル"));
    if (ImGui::Button(tr("重置当前配置文件", "Reset current config", "現在の設定をリセット"))) {
        config = Settings{};
        Config::save();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", tr("将当前游戏的所有设置恢复为默认值，包括语言和面板快捷键。",
            "Restore all settings for this game, including the language and overlay key.",
            "言語とパネルのキーを含む、このゲームのすべての設定を初期値に戻します。"));
    ImGui::Separator();
    ImGui::TextDisabled("[Imgui]");
    option(tr("启用游戏内面板", "Enable overlay", "ゲーム内パネルを有効にする"), config.overlay,
        tr("关闭后可在 INI 中设置 UseInGameImguiOverlay=1 重新启用。",
            "Set UseInGameImguiOverlay=1 in the INI to re-enable.",
            "再度有効にするには、INI で UseInGameImguiOverlay=1 に設定してください。"), true);
    option(tr("显示启动提示", "Show startup notice", "起動時に通知を表示"), config.hint,
        tr("启动时在右下角显示打开面板的按键。", "Show the overlay key at startup.",
            "起動時に画面右下にパネルのキーを表示します。"), false);
    option(tr("左下角显示呈现帧率", "Show present rate at bottom left", "左下に表示フレームレートを表示"), config.showRate,
        tr("每半秒统计实际呈现的帧数，包括补帧。切换到其他窗口时继续显示。",
            "Count successful presents every half second, including extra frames, even when the game loses focus.",
            "補間を含む実際の表示回数を 0.5 秒ごとに集計します。別のウィンドウに切り替えても表示します。"), false);
    option(tr("显示补帧状况", "Show interpolation status", "補間状況を表示"), config.showInterpolation,
        tr("在信息页显示实际补帧数、计划补帧数和各类对象数量。",
            "Show presented and planned extra frames and object counts in Info.",
            "情報タブに補間の表示枚数と予定枚数、対象ごとの数を表示します。"), false);
    ImGui::TextDisabled("[Rendering]");
    option(tr("强制游戏使用 Flip Discard", "Force Flip Discard", "Flip Discard を強制する"),
        config.flipDiscard, tr("创建交换链时请求 Flip Discard，可在信息页查看实际模式。",
            "Request Flip Discard at startup. Check the active mode in Info.",
            "起動時に Flip Discard を要求します。現在の設定は情報タブで確認できます。"), true);
    interpolationOptions();
}
}

void initialize() {
    char windows[MAX_PATH];
    GetWindowsDirectoryA(windows, MAX_PATH);
    const auto fonts = std::string(windows) + "\\Fonts\\";
    auto findFont = [&](const char* first, const char* second) -> std::string {
        for (auto name : {first, second}) {
            auto path = fonts + name;
            if (GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES) return path;
        }
        return {};
    };
    fontPaths[0] = findFont("msyh.ttc", "simsun.ttc");
    fontPaths[1] = findFont("segoeui.ttf", "tahoma.ttf");
    fontPaths[2] = findFont("YuGothM.ttc", "msgothic.ttc");
    fontLanguage = -1;
    hintUntil = Config::current.hint ? GetTickCount64() + 3000 : 0;
    capturing = false;
}

// Change fonts between frames so the previous frame can finish with its own atlas.
void prepareFont() {
    auto& language = Config::current.language;
    if (fontLanguage == language) return;
    auto* atlas = ImGui::GetIO().Fonts;
    atlas->Clear();
    const auto& path = fontPaths[language];
    if (path.empty() || !atlas->AddFontFromFileTTF(path.c_str(), 20.0f)) {
        language = 1;
        atlas->AddFontDefault();
    }
    fontLanguage = language;
}

bool handleKey(UINT key) {
    if (capturing && key == VK_ESCAPE) {
        capturing = false;
        return true;
    }
    UINT mods = 0;
    if (GetKeyState(VK_CONTROL) < 0) mods |= MOD_CONTROL;
    if (GetKeyState(VK_SHIFT) < 0) mods |= MOD_SHIFT;
    if (GetKeyState(VK_MENU) < 0) mods |= MOD_ALT;
    const Hotkey pressed{key, mods};
    if (capturing) {
        if (pressed.text().empty()) return false;
        Config::current.hotkey = pressed;
        Config::save();
        capturing = false;
    } else if (pressed == Config::current.hotkey) {
        open = !open;
        hintUntil = 0;
    } else {
        return false;
    }
    return true;
}

bool visible() {
    return open || GetTickCount64() < hintUntil;
}

void draw(const DXGI_SWAP_CHAIN_DESC& desc, UINT interval, float presentRate) {
    const auto size = ImGui::GetIO().DisplaySize;
    if (!open) {
        ImGui::SetNextWindowPos({size.x - 12, size.y - 12}, ImGuiCond_Always, {1, 1});
        ImGui::SetNextWindowBgAlpha(.55f);
        ImGui::Begin("##hint", nullptr, ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::Text("OutsideSTGPatch  |  %s  %s", Config::current.hotkey.text().c_str(),
            tr("打开补丁配置", "Open settings", "設定を開く"));
        ImGui::End();
        return;
    }
    const float scale = ImGui::GetStyle().FontScaleMain;
    ImGui::SetNextWindowSizeConstraints({0, 0}, {size.x * .92f, size.y * .92f});
    ImGui::SetNextWindowSize({620 * scale, 460 * scale}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos({size.x / 2, size.y / 2}, ImGuiCond_FirstUseEver, {.5f, .5f});
    if (ImGui::Begin("OutsideSTGPatch", &open)) {
        if (ImGui::BeginTabBar("##tabs")) {
            if (ImGui::BeginTabItem(tr("按键###keys", "Keys###keys", "キー###keys"))) {
                keysTab();
                ImGui::EndTabItem();
            } else capturing = false;
            if (ImGui::BeginTabItem(tr("信息###info", "Info###info", "情報###info"))) {
                infoTab(desc, interval, presentRate);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem(tr("配置###config", "Config###config", "設定###config"))) {
                configTab();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
        if (Config::saveFailed)
            ImGui::TextColored({1, .6f, .4f, 1}, "%s", tr("无法写入配置文件", "Could not save settings",
                "設定を保存できませんでした"));
    }
    ImGui::End();
    if (!open) capturing = false;
}
}
