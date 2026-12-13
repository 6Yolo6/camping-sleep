#include "gamepad.hpp"
#include "menu_input.hpp"

#include <cstdio>
#include <fstream>
#include <stdexcept>

using shvi::ui::Action;

static void Check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

int main() {
    camp::Config config;
    Check(config.autoPackOnWake && !config.showCampBlip, "New camps must pack on wake with the map marker off");
    Check(config.toggleKeyVk == 0x7A, "F11 must be the default");
    const char* fixture = "camp_input_test.ini";
    std::ofstream(fixture) << "; 热键默认 F7 (0x76)\ntoggle_key_vk = 0x76\ncustom_sleep_hours = 9\n";
    Check(config.Load(fixture) && config.toggleKeyVk == 0x7A && config.customSleepHours == 9, "Legacy hotkey migration");
    config.toggleKeyVk = 0x79;
    config.autoPackOnWake = false;
    camp::Config restored;
    Check(config.Save(fixture) && restored.Load(fixture), "Read back settings");
    std::remove(fixture);
    Check(restored.toggleKeyVk == 0x79 && !restored.autoPackOnWake, "Respect custom toggles");

    camp::MenuKeys keys;
    camp::MenuKeys::OnKey(0x76, 1, &keys);
    Check(keys.Pop() == Action::None, "First person key must pass through");
    camp::MenuKeys::OnKey(0x7A, 1, &keys);
    camp::MenuKeys::OnKey(0x7A, 1, &keys);
    Check(keys.Held() && keys.Pop() == Action::Open && keys.Pop() == Action::None, "Hold F11 to open once");
    camp::MenuKeys::OnKey(0x7A, 0, &keys);
    Check(!keys.Held(), "Release F11");
    keys.SetToggle(0x79);
    camp::MenuKeys::OnKey(0x79, 1, &keys);
    Check(keys.Pop() == Action::Open, "Use the configured key");
    keys.Clear();
    Check(!keys.Held(), "Discard stuck keys on focus loss");

    camp::InputCapture capture;
    Check(!capture.Update(false, true), "Gameplay input stays live with the menu closed");
    Check(capture.Update(true, false) && capture.Update(true, true), "Capture all active frames");
    Check(capture.Update(false, true) && capture.Update(false, true), "Hold through close and key repeat");
    Check(!capture.Update(false, false), "Release gameplay on key up");
    Check(capture.Update(true, false) && capture.Update(false, false) && !capture.Update(false, false), "Protect the closing frame");

#if defined(_WIN32)
    camp::GamepadInput pad;
    const auto combo = GameInputGamepadLeftShoulder | GameInputGamepadDPadDown;
    Check(pad.Handle(combo, false, true) == Action::Open && pad.Held(), "LB + Down opens the menu");
    Check(pad.Handle(combo, true, true) == Action::None, "Holding the combo must not navigate");
    pad.Handle(0, true, true);
    Check(pad.Handle(GameInputGamepadDPadDown, true, true) == Action::Down, "D-pad navigation");
    Check(pad.Handle(GameInputGamepadA, true, true) == Action::Select, "A selects");
    Check(pad.Handle(GameInputGamepadB, true, true) == Action::Back, "B returns");
    Check(pad.Handle(0, false, true) == Action::None && !pad.Held(), "Release pad capture");
    Check(pad.Handle(combo, false, false) == Action::None, "Disabled combo");
#endif
}
