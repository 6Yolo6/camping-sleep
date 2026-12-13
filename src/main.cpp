#include "camping.hpp"
#include "gamepad.hpp"
#include "menu_input.hpp"

#include <shvi/platform.h>
#include <shvi/vi_ui.hpp>

#include <chrono>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {

std::uint32_t NowMs() {
    using namespace std::chrono;
    return static_cast<std::uint32_t>(duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

camp::MenuKeys g_keys;
camp::GamepadInput g_gamepad;

constexpr std::uint32_t ControlHash(std::string_view name) {
    return static_cast<std::uint32_t>(shvi::sdk::EngineHash(name));
}

static_assert(ControlHash("input_move_lr") == 0x4D8FB4C1u);

void BlockGameplay() {
    using namespace shvi;
    const int result = input_block(SHVI_INPUT_BLOCK_KEYBOARD | SHVI_INPUT_BLOCK_PAD_NAV);
    static int previousResult = SHVI_E_NOT_READY;
    if (result != previousResult) {
        api()->log(result == SHVI_OK ? "camping-sleep: host input block active" : "camping-sleep: host input block unavailable");
        previousResult = result;
    }
    if (native_exists("UI_DISABLE_MENU_CONTROLS")) vi::DisableMenuControls();
    if (!native_exists("DISABLE_CONTROL_ACTION")) return;
    constexpr std::uint32_t controls[] = {
        ControlHash("input_move_lr"), ControlHash("input_move_ud"),
        ControlHash("input_look_lr"), ControlHash("input_look_ud"),
        ControlHash("input_jump"), ControlHash("input_sprint"), ControlHash("input_enter"),
        ControlHash("input_cover"), ControlHash("input_context"), ControlHash("input_select_weapon"),
        ControlHash("input_veh_move_lr"), ControlHash("input_veh_move_ud"),
        ControlHash("input_veh_accelerate"), ControlHash("input_veh_brake"), ControlHash("input_veh_exit")
    };
    for (const auto control : controls) camp::A::DISABLE_CONTROL_ACTION(0, control, false);
}

shvi::ui::Style MakeCampStyle(const camp::CampSystem& system) {
    const auto& strings = system.Str();
    shvi::ui::Style st;
    st.x = 0.705f;
    st.y = 0.085f;
    st.width = 0.268f;
    st.maxVisible = 14;
    st.rootCaption = system.cfg.ToggleLabel() + "  " + strings.rootCaption;
    st.accent = {235, 148, 54, 255};
    st.highlight = {210, 118, 34, 235};
    st.sectionText = {245, 174, 86, 255};
    st.header = {22, 16, 12, 242};
    st.sub = {12, 9, 7, 228};
    st.background = {14, 11, 9, 208};
    st.section = {10, 8, 6, 220};
    st.footer = {10, 8, 6, 232};
    st.switchOn = {235, 162, 62, 255};
    return st;
}

void ScriptMain(void*) {
    using namespace shvi;

    std::string shviDir;
    {
        char dir[1024] = {};
        shvi_mod_data_dir(dir, sizeof(dir));
        shviDir = dir;
    }

    camp::CampSystem sys;
    sys.Init(shviDir);
    g_keys.SetToggle(sys.cfg.toggleKeyVk);

    camp::InputCapture capture;
    api()->log(g_gamepad.Init() ? "camping-sleep: GameInput ready" : "camping-sleep: GameInput unavailable");
    vi::EngineBackend backend;
    ui::Style style;
    auto menu = std::make_unique<ui::Menu>(sys.Str().title);
    bool built = false;
    std::uint32_t lastRebuild = 0;

    for (;;) {
        std::uint32_t now = NowMs();
        const bool wasSleeping = sys.IsSleeping();
        sys.Tick(now);

        if (!built || sys.NeedsMenuRebuild() || (menu->IsOpen() && now - lastRebuild > 1000)) {
            lastRebuild = now;
            bool wasOpen = built && menu->IsOpen();
            std::vector<int> path = built ? menu->Path() : std::vector<int>{};
            style = MakeCampStyle(sys);
            menu = std::make_unique<ui::Menu>(sys.Str().title);
            sys.BuildMenu(*menu);
            menu->RestorePath(path);
            menu->SetOpen(wasOpen);
            built = true;
        }

        const bool wasOpen = menu->IsOpen();
#if defined(_WIN32)
        if (g_keys.Held()) {
            DWORD foregroundPid = 0;
            GetWindowThreadProcessId(GetForegroundWindow(), &foregroundPid);
            if (foregroundPid != GetCurrentProcessId()) g_keys.Clear();
        }
#endif
        const auto padAction = g_gamepad.Poll(wasOpen, sys.cfg.gamepadCombo);
        for (auto action = g_keys.Pop(); action != ui::Action::None; action = g_keys.Pop()) {
            if (!wasSleeping && !sys.IsSleeping()) menu->Handle(action);
        }
        if (!wasSleeping && !sys.IsSleeping() && wasOpen == menu->IsOpen()) menu->Handle(padAction);
        if (sys.IsSleeping()) menu->SetOpen(false);
        if (wasOpen != menu->IsOpen()) {
            api()->log(menu->IsOpen() ? "camping-sleep: menu opened" : "camping-sleep: menu closed");
        }
        if (capture.Update(menu->IsOpen() || sys.IsSleeping(), g_keys.Held() || g_gamepad.Held())) BlockGameplay();
        if (menu->IsOpen()) ui::Submit(backend, menu->Layout(style));

        sys.RenderOverlay(backend, style);
        wait(0);
    }
}

}  // namespace

extern "C" SHVI_PLUGIN_EXPORT int shvi_plugin_load(const shvi_api* a) {
    if (!shvi_api_compatible(a)) return SHVI_E_ABI_MISMATCH;
    shvi::api() = a;
    int rc = a->keyboard_register(&camp::MenuKeys::OnKey, &g_keys);
    if (rc != SHVI_OK) return rc;
    return a->script_register(SHVI_THIS_MODULE, ScriptMain, nullptr);
}

extern "C" SHVI_PLUGIN_EXPORT void shvi_plugin_unload(void) {
    g_keys.Clear();
    g_gamepad.Shutdown();
}
