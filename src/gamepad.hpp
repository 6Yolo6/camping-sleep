#pragma once

#include <shvi/ui.hpp>

#if defined(_WIN32)
#include <windows.h>
#include <GameInput.h>
#include <wrl/client.h>
#endif

namespace camp {

class GamepadInput {
public:
#if defined(_WIN32)
    bool Init() { return SUCCEEDED(GameInputCreate(input_.ReleaseAndGetAddressOf())); }
    void Shutdown() { input_.Reset(); }

    shvi::ui::Action Poll(bool open, bool comboEnabled) {
        Microsoft::WRL::ComPtr<IGameInputReading> reading;
        GameInputGamepadState state{};
        if (!input_ || FAILED(input_->GetCurrentReading(GameInputKindGamepad, nullptr, &reading)) ||
            !reading->GetGamepadState(&state)) {
            previous_ = 0;
            return shvi::ui::Action::None;
        }
        return Handle(state.buttons, open, comboEnabled);
    }

    shvi::ui::Action Handle(std::uint32_t buttons, bool open, bool comboEnabled) {
        using shvi::ui::Action;
        const auto pressed = buttons & ~previous_;
        previous_ = buttons;
        constexpr std::uint32_t combo = GameInputGamepadLeftShoulder | GameInputGamepadDPadDown;
        if (comboEnabled && (buttons & combo) == combo) {
            return (pressed & combo) ? Action::Open : Action::None;
        }
        if (!open) return Action::None;
        if (pressed & GameInputGamepadB) return Action::Back;
        if (pressed & GameInputGamepadA) return Action::Select;
        if (pressed & GameInputGamepadDPadUp) return Action::Up;
        if (pressed & GameInputGamepadDPadDown) return Action::Down;
        if (pressed & GameInputGamepadDPadLeft) return Action::Left;
        if (pressed & GameInputGamepadDPadRight) return Action::Right;
        return Action::None;
    }

    bool Held() const {
        constexpr std::uint32_t navigation = GameInputGamepadDPadUp | GameInputGamepadDPadDown |
            GameInputGamepadDPadLeft | GameInputGamepadDPadRight | GameInputGamepadA |
            GameInputGamepadB | GameInputGamepadLeftShoulder;
        return (previous_ & navigation) != 0;
    }

private:
    Microsoft::WRL::ComPtr<IGameInput> input_;
    std::uint32_t previous_ = 0;
#else
    bool Init() { return false; }
    void Shutdown() {}
    shvi::ui::Action Poll(bool, bool) { return shvi::ui::Action::None; }
    bool Held() const { return false; }
#endif
};

}
