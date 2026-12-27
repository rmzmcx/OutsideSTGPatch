#include "config.h"
#include "overlay.h"
#include <imgui.h>

namespace Menu {
namespace {
bool open;
bool capturing;
ULONGLONG hintUntil;
bool chinese;
bool japanese;

const char* tr(const char* zh, const char* en, const char* ja) {
    if (Config::current.language == 0 && chinese) return zh;
    if (Config::current.language == 2 && japanese) return ja;
    return en;
}

bool addFont(const std::string& path, bool merge) {
    if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    ImFontConfig font;
    font.MergeMode = merge;
    return ImGui::GetIO().Fonts->AddFontFromFileTTF(path.c_str(), 20.0f, &font) != nullptr;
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
    const char* labels[] = {chinese ? "简体中文" : "Chinese", "English", japanese ? "日本語" : "Japanese"};
    for (int i = 0; i < 3; ++i) {
        if (i) ImGui::SameLine();
        ImGui::BeginDisabled((i == 0 && !chinese) || (i == 2 && !japanese));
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

void infoTab(const DXGI_SWAP_CHAIN_DESC& desc, UINT interval, float presentRate) {
    ImGui::TextUnformatted("Like Dreamer v2.20  |  x64  |  Direct3D 11");
    ImGui::Separator();
    ImGui::Text("%s: %.2f fps", tr("呈现帧率", "Present rate", "表示フレームレート"), presentRate);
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

void configTab() {
    auto& config = Config::current;
    ImGui::Text("%s: OutsideSTGPatch.ini", tr("当前配置文件", "Active config", "設定ファイル"));
    ImGui::Separator();
    ImGui::TextDisabled("[Imgui]");
    option(tr("启用游戏内面板", "Enable overlay", "ゲーム内パネルを有効にする"), config.overlay,
        tr("关闭后可在 INI 中设置 UseInGameImguiOverlay=1 重新启用。",
            "Set UseInGameImguiOverlay=1 in the INI to re-enable.",
            "再度有効にするには、INI で UseInGameImguiOverlay=1 に設定してください。"), true);
    option(tr("显示启动提示", "Show startup notice", "起動時に通知を表示"), config.hint,
        tr("启动时在右下角显示打开面板的按键。", "Show the overlay key at startup.",
            "起動時に画面右下にパネルのキーを表示します。"), false);
    ImGui::TextDisabled("[Rendering]");
    option(tr("强制游戏使用 Flip Discard", "Force Flip Discard", "Flip Discard を強制する"),
        config.flipDiscard, tr("创建交换链时请求 Flip Discard，可在信息页查看实际模式。",
            "Request Flip Discard at startup. Check the active mode in Info.",
            "起動時に Flip Discard を要求します。現在の設定は情報タブで確認できます。"), true);
}
}

void initialize() {
    char windows[MAX_PATH];
    GetWindowsDirectoryA(windows, MAX_PATH);
    const auto fonts = std::string(windows) + "\\Fonts\\";
    chinese = addFont(fonts + "msyh.ttc", false) || addFont(fonts + "simsun.ttc", false);
    japanese = addFont(fonts + "YuGothM.ttc", chinese) || addFont(fonts + "msgothic.ttc", chinese);
    if (!chinese && !japanese) ImGui::GetIO().Fonts->AddFontDefault();
    auto& language = Config::current.language;
    if ((language == 0 && !chinese) || (language == 2 && !japanese)) language = 1;
    hintUntil = Config::current.hint ? GetTickCount64() + 3000 : 0;
    capturing = false;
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
    auto& io = ImGui::GetIO();
    io.MouseDrawCursor = open;
    const auto size = io.DisplaySize;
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
