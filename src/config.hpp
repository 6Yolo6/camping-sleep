#pragma once

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

namespace camp {

enum class LangMode : int { Auto = 0, Zh = 1, En = 2 };

struct Config {
    LangMode language = LangMode::Auto;
    static constexpr std::uint32_t DefaultToggleKey = 0x7A;
    std::uint32_t toggleKeyVk = DefaultToggleKey;
    bool gamepadCombo = true;          // LB + D-Pad Down
    bool realisticRules = true;        // Outdoor + safe check; false = sleep anywhere
    bool allowCarNap = true;           // Allow sleeping in stopped vehicle
    bool restoreHealth = true;
    bool restoreStamina = true;
    bool weatherShift = true;          // Natural weather shift when sleeping >= 4h
    bool autoPackOnWake = true;
    bool spawnCampfire = false;        // Optional script fire at camp (2.6m ahead)
    bool autoSaveExperimental = false; // Calls _QUEUE_SAVEGAME_OPERATION(0) (guide confidence)
    bool showCampBlip = false;
    bool showStatusHint = true;
    int customSleepHours = 6;          // 1..24

    // 64-bit native GTA VI ModelKeys (captured via the built-in nearby prop scanner)
    std::uint64_t tentModel = 0;
    std::uint64_t firePropModel = 0;
    std::uint64_t chairModel = 0;
    std::uint64_t bedrollModel = 0;

    static std::string Trim(const std::string& s) {
        std::size_t a = 0;
        while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
        std::size_t b = s.size();
        while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
        return s.substr(a, b - a);
    }

    static bool ParseBool(const std::string& v, bool fallback) {
        if (v == "1" || v == "on" || v == "true" || v == "yes") return true;
        if (v == "0" || v == "off" || v == "false" || v == "no") return false;
        return fallback;
    }

    static std::uint64_t ParseHex64(const std::string& v) {
        if (v.empty()) return 0;
        char* end = nullptr;
        unsigned long long val = std::strtoull(v.c_str(), &end, 0);
        return (end && end != v.c_str()) ? static_cast<std::uint64_t>(val) : 0;
    }

    std::string ToggleLabel() const {
        char label[20];
        if (toggleKeyVk >= 0x70 && toggleKeyVk <= 0x87) {
            std::snprintf(label, sizeof(label), "F%u", toggleKeyVk - 0x70 + 1);
        } else {
            std::snprintf(label, sizeof(label), "VK 0x%02X", toggleKeyVk);
        }
        return std::string(label) + (gamepadCombo ? " / LB+Down" : "");
    }

    bool Load(const std::string& path) {
        std::ifstream in(path);
        if (!in) return false;
        bool legacyDefault = false;
        for (std::string line; std::getline(in, line);) {
            if (line.starts_with("; 热键默认 F7 (0x76)")) legacyDefault = true;
            auto hashPos = line.find_first_of(";#");
            if (hashPos != std::string::npos) line.resize(hashPos);
            auto eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string key = Trim(line.substr(0, eq));
            std::string val = Trim(line.substr(eq + 1));
            if (key == "language") {
                if (val == "zh") language = LangMode::Zh;
                else if (val == "en") language = LangMode::En;
                else language = LangMode::Auto;
            } else if (key == "toggle_key_vk") {
                auto vk = static_cast<std::uint32_t>(ParseHex64(val));
                if (vk >= 0x08 && vk <= 0xFE) toggleKeyVk = vk;
            } else if (key == "gamepad_combo") gamepadCombo = ParseBool(val, gamepadCombo);
            else if (key == "realistic_rules") realisticRules = ParseBool(val, realisticRules);
            else if (key == "allow_car_nap") allowCarNap = ParseBool(val, allowCarNap);
            else if (key == "restore_health") restoreHealth = ParseBool(val, restoreHealth);
            else if (key == "restore_stamina") restoreStamina = ParseBool(val, restoreStamina);
            else if (key == "weather_shift") weatherShift = ParseBool(val, weatherShift);
            else if (key == "auto_pack_on_wake") autoPackOnWake = ParseBool(val, autoPackOnWake);
            else if (key == "spawn_campfire") spawnCampfire = ParseBool(val, spawnCampfire);
            else if (key == "auto_save_experimental") autoSaveExperimental = ParseBool(val, autoSaveExperimental);
            else if (key == "show_camp_blip") showCampBlip = ParseBool(val, showCampBlip);
            else if (key == "show_status_hint") showStatusHint = ParseBool(val, showStatusHint);
            else if (key == "custom_sleep_hours") {
                int h = std::atoi(val.c_str());
                if (h >= 1 && h <= 24) customSleepHours = h;
            } else if (key == "tent_model") tentModel = ParseHex64(val);
            else if (key == "fire_prop_model") firePropModel = ParseHex64(val);
            else if (key == "chair_model") chairModel = ParseHex64(val);
            else if (key == "bedroll_model") bedrollModel = ParseHex64(val);
        }
        if (legacyDefault && toggleKeyVk == 0x76) toggleKeyVk = DefaultToggleKey;
        return true;
    }

    bool Save(const std::string& path) const {
        std::ofstream out(path, std::ios::trunc);
        if (!out) return false;
        const char* langStr = (language == LangMode::Zh) ? "zh" : (language == LangMode::En) ? "en" : "auto";
        auto hex64 = [](std::uint64_t v) {
            char b[32];
            std::snprintf(b, sizeof(b), "0x%016llX", static_cast<unsigned long long>(v));
            return std::string(b);
        };
        auto hexVk = [](std::uint32_t v) {
            char b[16];
            std::snprintf(b, sizeof(b), "0x%02X", static_cast<unsigned>(v));
            return std::string(b);
        };
        out << "; GTA VI 野外露营与随地睡觉 Mod (camping-sleep.asi) 配置\n";
        out << "; 菜单内修改设置会自动写回本文件。\n";
        out << "; 热键默认 F11 (0x7A)，手柄组合键默认 LB + 十字键下。\n\n";
        out << "language = " << langStr << "                   ; auto / zh / en（auto 会自动检测宿主是否含中文字体）\n";
        out << "toggle_key_vk = " << hexVk(toggleKeyVk) << "               ; 默认 0x7A = F11\n";
        out << "gamepad_combo = " << (gamepadCombo ? "on" : "off") << "               ; LB + 十字键下 打开/关闭露营菜单\n";
        out << "realistic_rules = " << (realisticRules ? "on" : "off") << "             ; 拟真规则：仅室外安全空地可扎营（非通缉/非战斗/非水中）\n";
        out << "allow_car_nap = " << (allowCarNap ? "on" : "off") << "               ; 允许在停稳的车内小睡\n";
        out << "restore_health = " << (restoreHealth ? "on" : "off") << "              ; 睡醒恢复满生命值\n";
        out << "restore_stamina = " << (restoreStamina ? "on" : "off") << "             ; 睡醒恢复体力\n";
        out << "weather_shift = " << (weatherShift ? "on" : "off") << "               ; 睡眠 >= 4 小时后允许自然天气流转\n";
        out << "auto_pack_on_wake = " << (autoPackOnWake ? "on" : "off") << "          ; on = 醒后自动收营，off = 保留营地\n";
        out << "spawn_campfire = " << (spawnCampfire ? "on" : "off") << "             ; 扎营时在身前 2.6m 处点燃脚本篝火（收营自动熄灭）\n";
        out << "auto_save_experimental = " << (autoSaveExperimental ? "on" : "off") << "     ; 实验性：睡醒触发游戏原生存档队列\n";
        out << "show_camp_blip = " << (showCampBlip ? "on" : "off") << "              ; 实验性地图标记，默认关闭\n";
        out << "show_status_hint = " << (showStatusHint ? "on" : "off") << "            ; 扎营状态下在左上角显示营地状态提示\n";
        out << "custom_sleep_hours = " << customSleepHours << "            ; 自定义睡眠小时数 (1-24)\n\n";
        out << "; 以下为 GTA VI 原生 64 位道具模型 Key（可在菜单「营地模型与探测」中靠近游戏里的帐篷/篝火/椅子一键采集写入）\n";
        out << "tent_model = " << hex64(tentModel) << "\n";
        out << "fire_prop_model = " << hex64(firePropModel) << "\n";
        out << "chair_model = " << hex64(chairModel) << "\n";
        out << "bedroll_model = " << hex64(bedrollModel) << "\n";
        return true;
    }
};

}  // namespace camp
