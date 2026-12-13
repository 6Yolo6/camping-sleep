#pragma once

#include "config.hpp"

#include <shvi/ui.hpp>

#include <bitset>
#include <deque>
#include <mutex>

namespace camp {

class MenuKeys {
public:
    void SetToggle(std::uint32_t key) {
        std::lock_guard lock(mutex_);
        keyMap_.open = {key};
    }

    static void OnKey(std::uint32_t key, int down, void* user) {
        using shvi::ui::Action;
        auto& keys = *static_cast<MenuKeys*>(user);
        if (key >= keys.held_.size()) return;
        std::lock_guard lock(keys.mutex_);
        if (!down) {
            keys.held_.reset(key);
            return;
        }
        const Action action = keys.keyMap_.Map(key);
        if (action == Action::None) return;
        if (keys.held_[key] && (action == Action::Open || action == Action::Back || action == Action::Select)) return;
        keys.held_.set(key);
        if (keys.pending_.size() < 64) keys.pending_.push_back(action);
    }

    shvi::ui::Action Pop() {
        std::lock_guard lock(mutex_);
        if (pending_.empty()) return shvi::ui::Action::None;
        const auto action = pending_.front();
        pending_.pop_front();
        return action;
    }

    bool Held() {
        std::lock_guard lock(mutex_);
        return held_.any();
    }

    void Clear() {
        std::lock_guard lock(mutex_);
        held_.reset();
        pending_.clear();
    }

private:
    std::mutex mutex_;
    shvi::ui::KeyMap keyMap_{{Config::DefaultToggleKey}};
    std::bitset<256> held_;
    std::deque<shvi::ui::Action> pending_;
};

class InputCapture {
public:
    bool Update(bool active, bool held) {
        const bool block = active || activeLastFrame_ || (waitingForRelease_ && held);
        activeLastFrame_ = active;
        waitingForRelease_ = block && held;
        return block;
    }

private:
    bool activeLastFrame_ = false;
    bool waitingForRelease_ = false;
};

}
