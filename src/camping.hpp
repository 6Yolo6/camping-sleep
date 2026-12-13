#pragma once

#include "config.hpp"
#include "lang.hpp"

#include <shvi/natives_full.hpp>
#include <shvi/shvi.hpp>
#include <shvi/ui.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace camp {

namespace A = shvi::nativedb::all;
using shvi::nativedb::Vec3;
using Ref = shvi_entity_ref;
using ModelKey = std::uint64_t;

inline bool Valid(const Ref& r) { return r.lo != 0 || r.hi != 0; }
inline bool Same(const Ref& a, const Ref& b) { return a.lo == b.lo && a.hi == b.hi; }
inline Vec3 V(float x, float y, float z) { return Vec3{x, y, z, 0.0f}; }
inline Vec3 Add(const Vec3& a, const Vec3& b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
inline Vec3 Mul(const Vec3& a, float s) { return V(a.x * s, a.y * s, a.z * s); }
inline float Dist2(const Vec3& a, const Vec3& b) {
    float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}
inline std::uint64_t PackXY(const Vec3& v) { return shvi_f2u(v.x) | (shvi_f2u(v.y) << 32); }

inline ModelKey ModelOf(const Ref& r) {
    return shvi::invoke<std::uint64_t>(shvi::sdk::EngineHash("GET_ENTITY_MODEL"), r.lo, r.hi);
}

enum class Eligibility : int {
    OkOutdoor = 0,
    OkCarNap,
    OkCampReady,
    ErrNoPed,
    ErrDead,
    ErrWanted,
    ErrCombat,
    ErrWater,
    ErrInterior,
    ErrVehicleMoving,
    ErrVehicleBlocked,
    ErrMoving,
    ErrSleeping,
};

struct ScannedProp {
    ModelKey model = 0;
    float dist = 0.0f;
    Vec3 pos{};
    std::string label;
};

struct PendingSpawn {
    ModelKey model = 0;
    Vec3 pos{};
    int attempts = 0;
};

struct ActiveSpawnWatch {
    bool active = false;
    ModelKey model = 0;
    Vec3 pos{};
    std::uint64_t task = 0;
    std::uint64_t pin = 0;
    std::uint32_t startedMs = 0;
    std::uint32_t deadlineMs = 0;
    std::vector<Ref> known;
};

enum class SleepPhase : int { Idle = 0, FadeOut, Holding, FadeIn };

class CampSystem {
public:
    Config cfg;

    void Init(const std::string& shviDir) {
        shviDir_ = shviDir;
        iniPath_ = shviDir_ + "camping-sleep.ini";
        propsLogPath_ = shviDir_ + "camping-sleep-props.txt";
        if (!cfg.Load(iniPath_)) {
            cfg.Save(iniPath_);
        }
        Log(("camping-sleep: initialized (" + cfg.ToggleLabel() + ")").c_str());
    }

    void SaveConfig() const {
        if (!iniPath_.empty()) cfg.Save(iniPath_);
    }

    bool IsChinese() const { return UseChinese(cfg.language); }
    const Strings& Str() const { return GetStrings(IsChinese()); }

    bool IsSleeping() const { return sleepPhase_ != SleepPhase::Idle; }
    bool IsCampActive() const { return campActive_; }
    bool NeedsMenuRebuild() {
        bool v = menuDirty_;
        menuDirty_ = false;
        return v;
    }

    Eligibility CurrentEligibility() const { return lastElig_; }

    const char* EligibilityText(Eligibility e) const {
        const Strings& s = Str();
        switch (e) {
            case Eligibility::OkOutdoor: return s.okOutdoor;
            case Eligibility::OkCarNap: return s.okCarNap;
            case Eligibility::OkCampReady: return s.okCampReady;
            case Eligibility::ErrNoPed: return s.errNoPed;
            case Eligibility::ErrDead: return s.errDead;
            case Eligibility::ErrWanted: return s.errWanted;
            case Eligibility::ErrCombat: return s.errCombat;
            case Eligibility::ErrWater: return s.errWater;
            case Eligibility::ErrInterior: return s.errInterior;
            case Eligibility::ErrVehicleMoving: return s.errVehicleMoving;
            case Eligibility::ErrVehicleBlocked: return s.errVehicleBlocked;
            case Eligibility::ErrMoving: return s.errMoving;
            case Eligibility::ErrSleeping: return s.errSleeping;
        }
        return s.errNoPed;
    }

    bool CanPitchCamp() const {
        return lastElig_ == Eligibility::OkOutdoor;
    }

    bool CanSleepNow() const {
        return lastElig_ == Eligibility::OkOutdoor ||
               lastElig_ == Eligibility::OkCarNap ||
               lastElig_ == Eligibility::OkCampReady;
    }

    void Tick(std::uint32_t nowMs) {
        nowMs_ = nowMs;
        RefreshContext();
        UpdateEligibility();
        StepSpawns();
        StepCampDistanceGuard();
        StepSleepStateMachine();
    }

    bool PitchCamp() {
        if (IsSleeping()) {
            ShowToast(Str().errSleeping, 2500);
            return false;
        }
        RefreshContext();
        UpdateEligibility();
        if (campActive_) {
            PackUpCamp(false);
        }
        if (lastElig_ != Eligibility::OkOutdoor) {
            ShowToast(EligibilityText(lastElig_), 3200);
            return false;
        }

        Vec3 pos = Has("GET_ENTITY_COORDS") ? A::GET_ENTITY_COORDS(ped_, true) : V(0, 0, 0);
        Vec3 fwd = Has("GET_ENTITY_FORWARD_VECTOR") ? A::GET_ENTITY_FORWARD_VECTOR(ped_) : V(0, 1, 0);
        if (fwd.x * fwd.x + fwd.y * fwd.y < 0.001f) fwd = V(0, 1, 0);
        Vec3 right = V(fwd.y, -fwd.x, 0.0f);

        campActive_ = true;
        campPos_ = pos;
        campFwd_ = fwd;
        campFirePos_ = ResolveGround(Add(pos, Mul(fwd, 2.6f)), pos.z - 0.85f);
        campFireActive_ = false;
        campBlip_ = 0;

        if (cfg.spawnCampfire && Has("START_SCRIPT_FIRE")) {
            A::START_SCRIPT_FIRE(campFirePos_, 1.0f, 0, 1.0f, 0);
            campFireActive_ = true;
            Log("camping-sleep: started script campfire");
        }

        if (cfg.showCampBlip && Has("BLIP_ADD_FOR_COORDS") && shvi::script_owner_tick() == SHVI_OK) {
            campBlip_ = A::BLIP_ADD_FOR_COORDS(0x5846C31Du, campPos_);
        }

        pendingSpawns_.clear();
        if (cfg.tentModel != 0) {
            Vec3 p = ResolveGround(Add(Add(pos, Mul(fwd, 3.2f)), Mul(right, 1.6f)), pos.z - 0.85f);
            pendingSpawns_.push_back({cfg.tentModel, p, 0});
        }
        if (cfg.firePropModel != 0) {
            pendingSpawns_.push_back({cfg.firePropModel, campFirePos_, 0});
        }
        if (cfg.chairModel != 0) {
            Vec3 p = ResolveGround(Add(Add(pos, Mul(fwd, 1.9f)), Mul(right, -1.4f)), pos.z - 0.85f);
            pendingSpawns_.push_back({cfg.chairModel, p, 0});
        }
        if (cfg.bedrollModel != 0) {
            Vec3 p = ResolveGround(Add(Add(pos, Mul(fwd, 1.8f)), Mul(right, 1.3f)), pos.z - 0.85f);
            pendingSpawns_.push_back({cfg.bedrollModel, p, 0});
        }

        menuDirty_ = true;
        ShowToast(Str().campPitchedToast, 3200);
        Log("camping-sleep: camp pitched");
        return true;
    }

    void PackUpCamp(bool notify) {
        if (!campActive_ && campProps_.empty() && !campFireActive_ && campBlip_ == 0) return;

        pendingSpawns_.clear();
        EndSpawnWatch();

        if (campFireActive_ && Has("STOP_FIRE_IN_RANGE")) {
            A::STOP_FIRE_IN_RANGE(campFirePos_, 4.5f);
        }
        campFireActive_ = false;

        if (Has("DELETE_OBJECT")) {
            for (Ref& obj : campProps_) {
                if (!Valid(obj)) continue;
                if (Has("DOES_ENTITY_EXIST") && !A::DOES_ENTITY_EXIST(obj)) continue;
                if (Has("SET_ENTITY_AS_MISSION_ENTITY")) {
                    A::SET_ENTITY_AS_MISSION_ENTITY(obj, true, true);
                }
                A::DELETE_OBJECT(shvi_p2u(&obj));
            }
        }
        campProps_.clear();

        if (campBlip_ != 0 && Has("REMOVE_BLIP")) {
            std::int32_t blipCopy = campBlip_;
            if (!Has("DOES_BLIP_EXIST") || A::DOES_BLIP_EXIST(blipCopy)) {
                A::REMOVE_BLIP(shvi_p2u(&blipCopy));
            }
        }
        campBlip_ = 0;

        campActive_ = false;
        menuDirty_ = true;
        if (notify) ShowToast(Str().campPackedToast, 2800);
        Log("camping-sleep: camp packed up");
    }

    bool StartSleepUntil(int targetHour) {
        int curH = Has("GET_CLOCK_HOURS") ? A::GET_CLOCK_HOURS() : 12;
        int curM = Has("GET_CLOCK_MINUTES") ? A::GET_CLOCK_MINUTES() : 0;
        curH = ((curH % 24) + 24) % 24;
        curM = ((curM % 60) + 60) % 60;
        int curTotal = curH * 60 + curM;
        int tgtTotal = ((targetHour % 24) + 24) % 24 * 60;
        int deltaMins = (tgtTotal - curTotal + 1440) % 1440;
        if (deltaMins < 30) deltaMins += 1440;
        return StartSleepDeltaMinutes(deltaMins);
    }

    bool StartSleepHours(int hours) {
        int h = std::clamp(hours, 1, 24);
        return StartSleepDeltaMinutes(h * 60);
    }

    int ScanNearbyProps() {
        scannedProps_.clear();
        selectedPropIdx_ = 0;
        if (!Valid(ped_) || !Has("GET_ENTITY_COORDS") || !Has("GET_ENTITY_MODEL")) {
            menuDirty_ = true;
            return 0;
        }
        Vec3 me = A::GET_ENTITY_COORDS(ped_, true);
        std::vector<Ref> objs(1024);
        int n = shvi::world_get_all(SHVI_ENTITY_OBJECT, objs.data(), static_cast<int>(objs.size()));
        if (n < 0) n = 0;
        if (n > static_cast<int>(objs.size())) n = static_cast<int>(objs.size());

        for (int i = 0; i < n; ++i) {
            const Ref& r = objs[static_cast<std::size_t>(i)];
            if (!Valid(r)) continue;
            Vec3 p = A::GET_ENTITY_COORDS(r, false);
            float d2 = Dist2(me, p);
            if (d2 > 20.0f * 20.0f) continue;
            ModelKey m = ModelOf(r);
            if (m == 0) continue;
            bool dup = false;
            for (auto& existing : scannedProps_) {
                if (existing.model == m) {
                    float d = std::sqrt(d2);
                    if (d < existing.dist) {
                        existing.dist = d;
                        existing.pos = p;
                    }
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                scannedProps_.push_back({m, std::sqrt(d2), p, ""});
            }
        }
        std::sort(scannedProps_.begin(), scannedProps_.end(),
                  [](const ScannedProp& a, const ScannedProp& b) { return a.dist < b.dist; });
        if (scannedProps_.size() > 16) scannedProps_.resize(16);

        std::ofstream out(propsLogPath_, std::ios::trunc);
        if (out) {
            out << "# Nearby GTA VI native object models (within 20m)\n";
            out << "# Copy any 64-bit key into shvi\\camping-sleep.ini or assign it in the camp menu.\n";
        }
        for (auto& item : scannedProps_) {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "0x%016llX (%.1fm)",
                          static_cast<unsigned long long>(item.model), item.dist);
            item.label = buf;
            if (out) {
                out << buf << "  pos=(" << item.pos.x << ", " << item.pos.y << ", " << item.pos.z << ")\n";
            }
        }
        if (!scannedProps_.empty()) {
            char msg[160];
            std::snprintf(msg, sizeof(msg), Str().scannedToastFmt,
                          static_cast<int>(scannedProps_.size()), scannedProps_.front().dist);
            ShowToast(msg, 3500);
            Log(msg);
        } else {
            ShowToast(Str().noScannedProps, 2600);
        }
        menuDirty_ = true;
        return static_cast<int>(scannedProps_.size());
    }

    void AssignSelectedProp(int slot) {
        if (scannedProps_.empty() || selectedPropIdx_ < 0 ||
            selectedPropIdx_ >= static_cast<int>(scannedProps_.size())) {
            ShowToast(Str().noScannedProps, 2400);
            return;
        }
        ModelKey m = scannedProps_[static_cast<std::size_t>(selectedPropIdx_)].model;
        if (slot == 0) cfg.tentModel = m;
        else if (slot == 1) cfg.firePropModel = m;
        else if (slot == 2) cfg.chairModel = m;
        else if (slot == 3) cfg.bedrollModel = m;
        SaveConfig();
        ShowToast(Str().modelSavedToast, 2600);
        menuDirty_ = true;
    }

    void TestSpawnSelectedProp() {
        if (scannedProps_.empty() || selectedPropIdx_ < 0 ||
            selectedPropIdx_ >= static_cast<int>(scannedProps_.size())) {
            ShowToast(Str().noScannedProps, 2400);
            return;
        }
        if (!Valid(ped_) || !Has("GET_ENTITY_COORDS")) return;
        Vec3 pos = A::GET_ENTITY_COORDS(ped_, true);
        Vec3 fwd = Has("GET_ENTITY_FORWARD_VECTOR") ? A::GET_ENTITY_FORWARD_VECTOR(ped_) : V(0, 1, 0);
        Vec3 dst = ResolveGround(Add(pos, Mul(fwd, 2.5f)), pos.z - 0.85f);
        pendingSpawns_.push_back({scannedProps_[static_cast<std::size_t>(selectedPropIdx_)].model, dst, 0});
    }

    void ClearCustomModels() {
        cfg.tentModel = 0;
        cfg.firePropModel = 0;
        cfg.chairModel = 0;
        cfg.bedrollModel = 0;
        SaveConfig();
        ShowToast(Str().modelsClearedToast, 2500);
        menuDirty_ = true;
    }

    void BuildMenu(shvi::ui::Menu& menu) {
        const Strings& s = Str();
        auto& root = menu.Root();

        root.Section(s.secStatus);
        {
            std::string statusLine = EligibilityText(lastElig_);
            int h = Has("GET_CLOCK_HOURS") ? A::GET_CLOCK_HOURS() : -1;
            int m = Has("GET_CLOCK_MINUTES") ? A::GET_CLOCK_MINUTES() : -1;
            if (h >= 0 && m >= 0) {
                char tb[32];
                std::snprintf(tb, sizeof(tb), "  [%02d:%02d]", h % 24, m % 60);
                statusLine += tb;
            }
            shvi::ui::Color badgeColor = CanSleepNow()
                ? shvi::ui::Color{52, 185, 120, 230}
                : shvi::ui::Color{185, 72, 64, 230};
            const char* badgeText = CanSleepNow()
                ? (IsChinese() ? "就绪" : "OK")
                : (IsChinese() ? "受限" : "LOCK");
            root.Button(statusLine, [this]() {
                RefreshContext();
                UpdateEligibility();
                menuDirty_ = true;
            }).Tag(badgeText, badgeColor).Hint(campActive_ ? s.campActiveHint : s.campIdleHint);
        }

        root.Section(s.secCamp);
        if (!campActive_) {
            root.Button(s.pitchCamp, [this]() { PitchCamp(); })
                .Dim(!CanPitchCamp())
                .Hint(s.campIdleHint);
        } else {
            root.Button(s.packCamp, [this]() { PackUpCamp(true); })
                .Hint(s.campActiveHint);
        }

        root.Section(s.secSleep);
        const bool canSleep = CanSleepNow();
        root.Button(s.sleepMorning, [this]() { StartSleepUntil(6); }).Dim(!canSleep).Hint(s.footerRun);
        root.Button(s.sleepNoon, [this]() { StartSleepUntil(12); }).Dim(!canSleep).Hint(s.footerRun);
        root.Button(s.sleepEvening, [this]() { StartSleepUntil(18); }).Dim(!canSleep).Hint(s.footerRun);
        root.Button(s.sleepMidnight, [this]() { StartSleepUntil(0); }).Dim(!canSleep).Hint(s.footerRun);
        root.Int(s.customHours, &cfg.customSleepHours, 1, 24, 1, [this]() { SaveConfig(); }).Hint(s.footerChange);
        root.Button(s.sleepCustom, [this]() { StartSleepHours(cfg.customSleepHours); }).Dim(!canSleep).Hint(s.footerRun);

        root.Section(s.secMore);
        auto& propsPage = menu.AddPage(s.subProps);
        root.Submenu(s.subProps, propsPage).Hint(s.footerOpen);
        BuildPropsPage(propsPage);

        auto& settingsPage = menu.AddPage(s.subSettings);
        root.Submenu(s.subSettings, settingsPage).Hint(s.footerOpen);
        BuildSettingsPage(settingsPage);
    }

    void RenderOverlay(shvi::ui::Backend& backend, const shvi::ui::Style& style) {
        if (campActive_ && cfg.showStatusHint && !IsSleeping() && Valid(ped_) && Has("GET_ENTITY_COORDS")) {
            float d = std::sqrt(Dist2(A::GET_ENTITY_COORDS(ped_, true), campPos_));
            char txt[160];
            std::snprintf(txt, sizeof(txt), Str().campPillFmt, d, cfg.ToggleLabel().c_str());
            DrawPill(backend, style, 0.012f, 0.044f, txt, style.accent);
        }

        if (!toastText_.empty() && nowMs_ < toastUntilMs_) {
            DrawCenterBanner(backend, style, 0.055f, toastText_, style.accent);
        }

        if (IsSleeping()) {
            float alpha = ComputeFadeAlpha();
            if (alpha > 0.005f) {
                shvi::ui::DrawCmd veil;
                veil.kind = shvi::ui::DrawCmd::Rect;
                veil.x = 0.0f;
                veil.y = 0.0f;
                veil.w = 1.0f;
                veil.h = 1.0f;
                veil.color = {6, 6, 10, static_cast<std::uint8_t>(std::clamp(alpha, 0.0f, 1.0f) * 246.0f)};
                backend.Draw(veil);
            }
            if (alpha > 0.55f) {
                std::uint8_t ta = static_cast<std::uint8_t>(std::clamp((alpha - 0.55f) / 0.40f, 0.0f, 1.0f) * 255.0f);
                shvi::ui::DrawCmd title;
                title.kind = shvi::ui::DrawCmd::Text;
                title.text = sleepInCar_ ? Str().sleepingCarTitle : Str().sleepingCampTitle;
                title.x = 0.5f;
                title.y = 0.43f;
                title.scale = 0.58f;
                title.font = shvi::ui::font::Display;
                title.align = shvi::ui::Align::Center;
                title.color = {245, 224, 185, ta};
                backend.Draw(title);

                shvi::ui::DrawCmd sub;
                sub.kind = shvi::ui::DrawCmd::Text;
                sub.text = sleepTimeSummary_;
                sub.x = 0.5f;
                sub.y = 0.51f;
                sub.scale = 0.34f;
                sub.font = shvi::ui::font::Bold;
                sub.align = shvi::ui::Align::Center;
                sub.color = {215, 215, 225, ta};
                backend.Draw(sub);
            }
        }
    }

private:
    static bool Has(const char* name) {
        return shvi::native_exists(shvi::sdk::EngineHash(name));
    }

    static void Log(const char* msg) {
        if (const shvi_api* a = shvi::api(); a && a->log) a->log(msg);
    }

    void ShowToast(const std::string& text, std::uint32_t durationMs) {
        toastText_ = text;
        toastUntilMs_ = nowMs_ + durationMs;
    }

    void BuildPropsPage(shvi::ui::Page& page) {
        const Strings& s = Str();
        page.Button(s.scanProps, [this]() { ScanNearbyProps(); }).Hint(s.scanHint);

        std::vector<std::string> opts;
        if (scannedProps_.empty()) {
            opts.emplace_back(s.noScannedProps);
            selectedPropIdx_ = 0;
        } else {
            for (const auto& p : scannedProps_) opts.push_back(p.label);
            selectedPropIdx_ = std::clamp(selectedPropIdx_, 0, static_cast<int>(opts.size()) - 1);
        }
        page.Choice(s.selectedProp, &selectedPropIdx_, std::move(opts)).Hint(s.footerChange);
        page.Button(s.setTent, [this]() { AssignSelectedProp(0); }).Dim(scannedProps_.empty()).Hint(s.footerRun);
        page.Button(s.setFireProp, [this]() { AssignSelectedProp(1); }).Dim(scannedProps_.empty()).Hint(s.footerRun);
        page.Button(s.setChair, [this]() { AssignSelectedProp(2); }).Dim(scannedProps_.empty()).Hint(s.footerRun);
        page.Button(s.setBedroll, [this]() { AssignSelectedProp(3); }).Dim(scannedProps_.empty()).Hint(s.footerRun);
        page.Button(s.testSpawnProp, [this]() { TestSpawnSelectedProp(); }).Dim(scannedProps_.empty()).Hint(s.footerRun);
        page.Button(s.clearAllModels, [this]() { ClearCustomModels(); }).Hint(s.footerRun);
    }

    void BuildSettingsPage(shvi::ui::Page& page) {
        const Strings& s = Str();
        auto toggle = [&](const char* label, bool& value) {
            page.Toggle(label, &value, [this]() { SaveConfig(); menuDirty_ = true; }).Hint(s.footerToggle);
        };
        toggle(s.optRealistic, cfg.realisticRules);
        toggle(s.optCarNap, cfg.allowCarNap);
        toggle(s.optHeal, cfg.restoreHealth);
        toggle(s.optStamina, cfg.restoreStamina);
        toggle(s.optWeather, cfg.weatherShift);
        toggle(s.optAutoPack, cfg.autoPackOnWake);
        toggle(s.optCampfire, cfg.spawnCampfire);
        toggle(s.optCampBlip, cfg.showCampBlip);
        toggle(s.optStatusHint, cfg.showStatusHint);
        toggle(s.optAutoSave, cfg.autoSaveExperimental);
        toggle(s.optGamepad, cfg.gamepadCombo);

        langChoiceIdx_ = static_cast<int>(cfg.language);
        page.Choice(s.optLanguage, &langChoiceIdx_, {s.langAuto, s.langZh, s.langEn}, [this]() {
            cfg.language = static_cast<LangMode>(std::clamp(langChoiceIdx_, 0, 2));
            SaveConfig();
            menuDirty_ = true;
        }).Hint(s.footerChange);
    }

    void RefreshContext() {
        ped_ = Has("PLAYER_PED_ID") ? A::PLAYER_PED_ID() : Ref{};
        veh_ = Ref{};
        inVehicle_ = false;
        if (Valid(ped_) && Has("GET_VEHICLE_PED_IS_USING")) {
            veh_ = A::GET_VEHICLE_PED_IS_USING(ped_, false);
            inVehicle_ = Valid(veh_);
        }
    }

    void UpdateEligibility() {
        Eligibility prev = lastElig_;
        lastElig_ = EvaluateEligibility();
        if (lastElig_ != prev) menuDirty_ = true;
    }

    Eligibility EvaluateEligibility() const {
        if (IsSleeping()) return Eligibility::ErrSleeping;
        if (!Valid(ped_)) return Eligibility::ErrNoPed;

        if (Has("GET_ENTITY_HEALTH") && A::GET_ENTITY_HEALTH(ped_) <= 0) {
            return Eligibility::ErrDead;
        }

        if (!cfg.realisticRules) {
            return inVehicle_ ? Eligibility::OkCarNap : (campActive_ ? Eligibility::OkCampReady : Eligibility::OkOutdoor);
        }

        if (Has("GET_PLAYER_WANTED_LEVEL") && A::GET_PLAYER_WANTED_LEVEL(ped_) > 0) {
            return Eligibility::ErrWanted;
        }
        if (Has("IS_PED_IN_COMBAT") && A::IS_PED_IN_COMBAT(ped_, Ref{})) {
            return Eligibility::ErrCombat;
        }
        if (Has("IS_PED_IN_MELEE_COMBAT") && A::IS_PED_IN_MELEE_COMBAT(ped_)) {
            return Eligibility::ErrCombat;
        }
        if (Has("IS_ENTITY_IN_WATER") && A::IS_ENTITY_IN_WATER(ped_)) {
            return Eligibility::ErrWater;
        }
        if (Has("IS_PED_SWIMMING") && A::IS_PED_SWIMMING(ped_)) {
            return Eligibility::ErrWater;
        }

        if (inVehicle_) {
            if (!cfg.allowCarNap) return Eligibility::ErrVehicleBlocked;
            if (Has("GET_ENTITY_SPEED") && A::GET_ENTITY_SPEED(veh_) > 0.6f) {
                return Eligibility::ErrVehicleMoving;
            }
            return Eligibility::OkCarNap;
        }

        if (Has("GET_ENTITY_SPEED") && A::GET_ENTITY_SPEED(ped_) > 1.2f) {
            return Eligibility::ErrMoving;
        }

        if (Has("GET_INTERIOR_FROM_ENTITY")) {
            std::int32_t interior = A::GET_INTERIOR_FROM_ENTITY(ped_);
            if (interior != 0) return Eligibility::ErrInterior;
        }

        return campActive_ ? Eligibility::OkCampReady : Eligibility::OkOutdoor;
    }

    bool StartSleepDeltaMinutes(int deltaMins) {
        if (IsSleeping()) return false;
        RefreshContext();
        UpdateEligibility();
        if (!CanSleepNow()) {
            ShowToast(EligibilityText(lastElig_), 3200);
            return false;
        }

        sleepInCar_ = (lastElig_ == Eligibility::OkCarNap);
        if (!sleepInCar_ && !campActive_ && cfg.realisticRules) {
            PitchCamp();
        }

        int curH = Has("GET_CLOCK_HOURS") ? A::GET_CLOCK_HOURS() : 12;
        int curM = Has("GET_CLOCK_MINUTES") ? A::GET_CLOCK_MINUTES() : 0;
        curH = ((curH % 24) + 24) % 24;
        curM = ((curM % 60) + 60) % 60;
        int afterTotal = (curH * 60 + curM + deltaMins) % 1440;
        int afterH = afterTotal / 60;
        int afterM = afterTotal % 60;

        sleepDeltaMins_ = deltaMins;
        sleepTargetHour_ = afterH;
        sleepTargetMin_ = afterM;
        sleepEffectsApplied_ = false;
        char sum[128];
        std::snprintf(sum, sizeof(sum), Str().timeAdvanceFmt,
                      curH, curM, afterH, afterM, deltaMins / 60, deltaMins % 60);
        sleepTimeSummary_ = sum;

        frozenEntity_ = sleepInCar_ ? veh_ : ped_;
        if (Valid(frozenEntity_) && Has("FREEZE_ENTITY_POSITION")) {
            A::FREEZE_ENTITY_POSITION(frozenEntity_, true);
        }
        if (!sleepInCar_ && Valid(ped_) && Has("CLEAR_PED_TASKS")) {
            A::CLEAR_PED_TASKS(ped_, true, true);
        }

        sleepPhase_ = SleepPhase::FadeOut;
        phaseStartMs_ = nowMs_;
        menuDirty_ = true;
        Log(("camping-sleep: sleep started (" + sleepTimeSummary_ + ")").c_str());
        return true;
    }

    void ApplySleepEffects() {
        if (sleepEffectsApplied_) return;
        sleepEffectsApplied_ = true;

        if (Has("ADD_TO_CLOCK_TIME")) {
            A::ADD_TO_CLOCK_TIME(sleepDeltaMins_ / 60, sleepDeltaMins_ % 60, 0);
        } else if (Has("SET_CLOCK_TIME")) {
            A::SET_CLOCK_TIME(sleepTargetHour_, sleepTargetMin_, 0, false);
        }

        if (Valid(ped_)) {
            if (cfg.restoreHealth && Has("SET_ENTITY_HEALTH") && Has("GET_ENTITY_MAX_HEALTH")) {
                int maxHp = A::GET_ENTITY_MAX_HEALTH(ped_, false);
                if (maxHp > 0) A::SET_ENTITY_HEALTH(ped_, maxHp, Ref{}, false, false);
            }
            if (cfg.restoreStamina && Has("_RESTORE_PED_STAMINA")) {
                A::_RESTORE_PED_STAMINA(ped_, 100.0f);
            }
        }

        if (cfg.weatherShift && sleepDeltaMins_ >= 240 && Has("SET_RANDOM_WEATHER_TYPE")) {
            A::SET_RANDOM_WEATHER_TYPE(true, false);
        }

        if (cfg.autoPackOnWake && campActive_) {
            PackUpCamp(false);
        }

        if (cfg.autoSaveExperimental && Has("_QUEUE_SAVEGAME_OPERATION")) {
            bool ok = A::_QUEUE_SAVEGAME_OPERATION(0);
            Log(ok ? "camping-sleep: _QUEUE_SAVEGAME_OPERATION(0) returned true"
                   : "camping-sleep: _QUEUE_SAVEGAME_OPERATION(0) returned false");
        }
    }

    void UnfreezeSafe() {
        if (Valid(frozenEntity_) && Has("FREEZE_ENTITY_POSITION")) {
            if (!Has("DOES_ENTITY_EXIST") || A::DOES_ENTITY_EXIST(frozenEntity_)) {
                A::FREEZE_ENTITY_POSITION(frozenEntity_, false);
            }
        }
        frozenEntity_ = Ref{};
    }

    void StepSleepStateMachine() {
        if (sleepPhase_ == SleepPhase::Idle) return;
        const std::uint32_t elapsed = nowMs_ - phaseStartMs_;
        constexpr std::uint32_t kFadeOutMs = 850;
        constexpr std::uint32_t kHoldMs = 1250;
        constexpr std::uint32_t kFadeInMs = 850;

        if (sleepPhase_ == SleepPhase::FadeOut) {
            if (elapsed >= kFadeOutMs) {
                sleepPhase_ = SleepPhase::Holding;
                phaseStartMs_ = nowMs_;
                ApplySleepEffects();
            }
        } else if (sleepPhase_ == SleepPhase::Holding) {
            if (elapsed >= kHoldMs) {
                sleepPhase_ = SleepPhase::FadeIn;
                phaseStartMs_ = nowMs_;
            }
        } else if (sleepPhase_ == SleepPhase::FadeIn) {
            if (elapsed >= kFadeInMs) {
                sleepPhase_ = SleepPhase::Idle;
                UnfreezeSafe();
                std::string toast = std::string(Str().wakingToast) + "  " + sleepTimeSummary_;
                if (cfg.autoSaveExperimental && Has("_QUEUE_SAVEGAME_OPERATION")) {
                    toast += " | ";
                    toast += Str().savedToast;
                }
                ShowToast(toast, 4000);
                menuDirty_ = true;
                Log("camping-sleep: sleep completed");
            }
        }
    }

    float ComputeFadeAlpha() const {
        const std::uint32_t elapsed = nowMs_ - phaseStartMs_;
        auto smooth = [](float t) {
            t = std::clamp(t, 0.0f, 1.0f);
            return t * t * (3.0f - 2.0f * t);
        };
        if (sleepPhase_ == SleepPhase::FadeOut) return smooth(elapsed / 850.0f);
        if (sleepPhase_ == SleepPhase::Holding) return 1.0f;
        if (sleepPhase_ == SleepPhase::FadeIn) return 1.0f - smooth(elapsed / 850.0f);
        return 0.0f;
    }

    void StepCampDistanceGuard() {
        if (!campActive_ || IsSleeping() || !Valid(ped_) || !Has("GET_ENTITY_COORDS")) return;
        Vec3 me = A::GET_ENTITY_COORDS(ped_, true);
        if (Dist2(me, campPos_) > 110.0f * 110.0f) {
            PackUpCamp(false);
            ShowToast(Str().autoPackedToast, 3200);
        }
    }

    Vec3 ResolveGround(Vec3 p, float fallbackZ) const {
        if (Has("GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD")) {
            float gz = 0.0f;
            Vec3 normal{};
            Vec3 probe = V(p.x, p.y, p.z + 2.0f);
            if (A::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(probe, shvi_p2u(&gz), shvi_p2u(&normal))) {
                p.z = gz;
                return p;
            }
        }
        p.z = fallbackZ;
        return p;
    }

    void StepSpawns() {
        const shvi_api* a = shvi::api();
        if (!a || !SHVI_API_HAS(a, script_function_call) || !a->script_function_call) {
            pendingSpawns_.clear();
            return;
        }

        if (spawnWatch_.active) {
            std::vector<Ref> all(1024);
            int n = shvi::world_get_all(SHVI_ENTITY_OBJECT, all.data(), static_cast<int>(all.size()));
            if (n > static_cast<int>(all.size())) n = static_cast<int>(all.size());
            bool found = false;
            for (int i = 0; i < n; ++i) {
                const Ref& r = all[static_cast<std::size_t>(i)];
                if (!Valid(r)) continue;
                bool old = false;
                for (const Ref& k : spawnWatch_.known) {
                    if (Same(k, r)) { old = true; break; }
                }
                if (old) continue;
                spawnWatch_.known.push_back(r);
                if (Has("GET_ENTITY_MODEL") && ModelOf(r) == spawnWatch_.model) {
                    if (Has("PLACE_OBJECT_ON_GROUND_PROPERLY")) {
                        A::PLACE_OBJECT_ON_GROUND_PROPERLY(r, true, true);
                    }
                    if (Has("FREEZE_ENTITY_POSITION")) {
                        A::FREEZE_ENTITY_POSITION(r, true);
                    }
                    campProps_.push_back(r);
                    found = true;
                    break;
                }
            }
            if (found || nowMs_ >= spawnWatch_.deadlineMs) {
                EndSpawnWatch();
            }
            return;
        }

        if (pendingSpawns_.empty()) return;
        PendingSpawn req = pendingSpawns_.front();
        pendingSpawns_.erase(pendingSpawns_.begin());

        constexpr std::uint32_t kNativeModule = 0x48391B87u;
        constexpr std::uint32_t kCreateObjectWrapper = 0x1BE38u;

        spawnWatch_ = ActiveSpawnWatch{};
        spawnWatch_.active = true;
        spawnWatch_.model = req.model;
        spawnWatch_.pos = req.pos;
        spawnWatch_.startedMs = nowMs_;
        spawnWatch_.deadlineMs = nowMs_ + 6000;
        spawnWatch_.known.resize(1024);
        int kn = shvi::world_get_all(SHVI_ENTITY_OBJECT, spawnWatch_.known.data(), 1024);
        spawnWatch_.known.resize(static_cast<std::size_t>(kn < 0 ? 0 : (kn > 1024 ? 1024 : kn)));

        std::uint64_t args[10] = {};
        args[0] = req.model;
        args[1] = PackXY(req.pos);
        args[2] = shvi_f2u(req.pos.z);
        std::uint64_t task = 0;
        int rc = a->script_function_call(kNativeModule, kCreateObjectWrapper, args, 10, &task, 1);
        if (rc != SHVI_OK || task == 0) {
            EndSpawnWatch();
            if (req.attempts < 3) {
                req.attempts += 1;
                pendingSpawns_.push_back(req);
            }
            return;
        }
        spawnWatch_.task = task;
        if (SHVI_API_HAS(a, script_object_pin) && a->script_object_pin) {
            std::uint64_t pin = 0;
            if (a->script_object_pin(task, &pin) == SHVI_OK) spawnWatch_.pin = pin;
        }
    }

    void EndSpawnWatch() {
        if (spawnWatch_.pin) {
            const shvi_api* a = shvi::api();
            if (a && SHVI_API_HAS(a, script_object_unpin) && a->script_object_unpin) {
                a->script_object_unpin(spawnWatch_.pin);
            }
        }
        spawnWatch_ = ActiveSpawnWatch{};
    }

    static void DrawPill(shvi::ui::Backend& backend, const shvi::ui::Style& style,
                         float x, float y, const std::string& text, shvi::ui::Color accent) {
        shvi::ui::DrawCmd t;
        t.kind = shvi::ui::DrawCmd::Text;
        t.text = text;
        t.scale = 0.25f;
        t.font = shvi::ui::font::Bold;
        t.color = {240, 236, 228, 255};
        const float padX = 0.008f, h = 0.028f;
        shvi::ui::DrawCmd bg;
        bg.kind = shvi::ui::DrawCmd::Rect;
        bg.x = x;
        bg.y = y;
        bg.w = shvi::ui::TextWidth(t.text, t.scale, t.font, style) + 2.0f * padX;
        bg.h = h;
        bg.color = {12, 10, 8, 195};
        shvi::ui::DrawCmd edge = bg;
        edge.w = 0.0024f;
        edge.color = accent;
        t.x = bg.x + padX;
        t.y = bg.y + (h - t.scale * style.textHeight) * 0.5f;
        backend.Draw(bg);
        backend.Draw(edge);
        backend.Draw(t);
    }

    static void DrawCenterBanner(shvi::ui::Backend& backend, const shvi::ui::Style& style,
                                 float y, const std::string& text, shvi::ui::Color accent) {
        shvi::ui::DrawCmd t;
        t.kind = shvi::ui::DrawCmd::Text;
        t.text = text;
        t.scale = 0.28f;
        t.font = shvi::ui::font::Bold;
        t.align = shvi::ui::Align::Center;
        t.color = {248, 244, 236, 255};
        const float padX = 0.016f, h = 0.036f;
        float w = shvi::ui::TextWidth(t.text, t.scale, t.font, style) + 2.0f * padX;
        shvi::ui::DrawCmd bg;
        bg.kind = shvi::ui::DrawCmd::Rect;
        bg.x = 0.5f - w * 0.5f;
        bg.y = y;
        bg.w = w;
        bg.h = h;
        bg.color = {14, 11, 8, 220};
        shvi::ui::DrawCmd top = bg;
        top.h = 0.0028f;
        top.color = accent;
        t.x = 0.5f;
        t.y = bg.y + (h - t.scale * style.textHeight) * 0.5f;
        backend.Draw(bg);
        backend.Draw(top);
        backend.Draw(t);
    }

    std::string shviDir_;
    std::string iniPath_;
    std::string propsLogPath_;

    std::uint32_t nowMs_ = 0;
    Ref ped_{};
    Ref veh_{};
    bool inVehicle_ = false;
    Eligibility lastElig_ = Eligibility::ErrNoPed;

    bool campActive_ = false;
    Vec3 campPos_{};
    Vec3 campFwd_{};
    Vec3 campFirePos_{};
    bool campFireActive_ = false;
    std::int32_t campBlip_ = 0;
    std::vector<Ref> campProps_;
    std::vector<PendingSpawn> pendingSpawns_;
    ActiveSpawnWatch spawnWatch_;

    std::vector<ScannedProp> scannedProps_;
    int selectedPropIdx_ = 0;
    int langChoiceIdx_ = 0;

    SleepPhase sleepPhase_ = SleepPhase::Idle;
    std::uint32_t phaseStartMs_ = 0;
    int sleepDeltaMins_ = 0;
    int sleepTargetHour_ = 6;
    int sleepTargetMin_ = 0;
    bool sleepInCar_ = false;
    bool sleepEffectsApplied_ = false;
    std::string sleepTimeSummary_;
    Ref frozenEntity_{};

    std::string toastText_;
    std::uint32_t toastUntilMs_ = 0;
    bool menuDirty_ = true;
};

}  // namespace camp
