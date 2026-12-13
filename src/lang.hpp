#pragma once

#include "config.hpp"

#include <cstring>
#include <string>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace camp {

// Checks whether the loaded ScriptHook VI host DLL supports CJK glyphs (the Chinese shvi_core.dll
// bundles Microsoft YaHei/SimHei, while upstream ScriptHookVI.dll v0.4.0 only loads Segoe UI).
inline bool HostSupportsChinese() {
#if defined(_WIN32)
    if (GetModuleHandleA("shvi_core.dll") != nullptr) return true;
    // Also check if ScriptHookVI.dll happens to be a patched CJK build by checking nothing risky;
    // official v0.4.0 ScriptHookVI.dll is English-only.
    return false;
#else
    return false;
#endif
}

inline bool UseChinese(LangMode mode) {
    if (mode == LangMode::Zh) return true;
    if (mode == LangMode::En) return false;
    return HostSupportsChinese();
}

struct Strings {
    const char* title;
    const char* rootCaption;
    const char* footerRun;
    const char* footerToggle;
    const char* footerChange;
    const char* footerOpen;

    const char* secStatus;
    const char* secCamp;
    const char* secSleep;
    const char* secMore;

    const char* pitchCamp;
    const char* packCamp;
    const char* campActiveHint;
    const char* campIdleHint;

    const char* sleepMorning;
    const char* sleepNoon;
    const char* sleepEvening;
    const char* sleepMidnight;
    const char* customHours;
    const char* sleepCustom;

    const char* subProps;
    const char* subSettings;

    // Props submenu
    const char* scanProps;
    const char* scanHint;
    const char* noScannedProps;
    const char* selectedProp;
    const char* setTent;
    const char* setFireProp;
    const char* setChair;
    const char* setBedroll;
    const char* testSpawnProp;
    const char* clearAllModels;

    // Settings submenu
    const char* optRealistic;
    const char* optCarNap;
    const char* optHeal;
    const char* optStamina;
    const char* optWeather;
    const char* optAutoPack;
    const char* optCampfire;
    const char* optCampBlip;
    const char* optStatusHint;
    const char* optAutoSave;
    const char* optGamepad;
    const char* optLanguage;
    const char* langAuto;
    const char* langZh;
    const char* langEn;

    // Eligibility / reasons
    const char* okOutdoor;
    const char* okCarNap;
    const char* okCampReady;
    const char* errNoPed;
    const char* errDead;
    const char* errWanted;
    const char* errCombat;
    const char* errWater;
    const char* errInterior;
    const char* errVehicleMoving;
    const char* errVehicleBlocked;
    const char* errMoving;
    const char* errSleeping;

    // Overlay / toast
    const char* sleepingCampTitle;
    const char* sleepingCarTitle;
    const char* wakingToast;
    const char* campPitchedToast;
    const char* campPackedToast;
    const char* autoPackedToast;
    const char* savedToast;
    const char* modelSavedToast;
    const char* modelsClearedToast;
    const char* scannedToastFmt;
    const char* campPillFmt;
    const char* timeAdvanceFmt;
};

inline const Strings& GetStrings(bool zh) {
    static const Strings kZh = {
        "野外露营",
        "开关菜单",
        "回车 / A  执行",
        "回车 / A  切换开关",
        "左右 / 十字键  调整",
        "回车 / A  进入      退格 / B  返回",

        "当前环境",
        "营地操作",
        "休息与睡觉",
        "进阶与设置",

        "在此扎营",
        "收拾营地",
        "营地已就绪：可随时在此休息或离开后收营",
        "在室外空地扎营（含可选篝火与原生道具）",

        "睡到清晨 (06:00)",
        "睡到正午 (12:00)",
        "睡到傍晚 (18:00)",
        "睡到午夜 (00:00)",
        "自定义睡眠时长 (小时)",
        "按自定义时长睡觉",

        "营地模型与探测 (GTA VI 原生)",
        "露营规则与设置",

        "扫描附近 20m 原生道具模型",
        "走到海滩/营地旁靠近帐篷或篝火按此扫描，结果同时写入 shvi\\camping-sleep-props.txt",
        "(尚未扫描到附近道具)",
        "当前选中的附近道具",
        "将选中道具设为「帐篷模型」",
        "将选中道具设为「篝火底座模型」",
        "将选中道具设为「营地椅模型」",
        "将选中道具设为「睡垫模型」",
        "在身前测试刷出选中道具",
        "清空全部已配置的道具模型",

        "拟真露营规则 (限室外安全空地)",
        "允许停稳后在车内小睡",
        "睡醒恢复满生命值",
        "睡醒恢复体力",
        "长睡 (>=4h) 自然流转天气",
        "睡醒后自动收营",
        "扎营点燃脚本篝火 (身前2.6m)",
        "实验性地图标记",
        "扎营时左上角显示提示条",
        "实验性：睡醒触发原生存档",
        "手柄组合键 (LB + 十字键下)",
        "界面语言",
        "自动",
        "中文",
        "English",

        "可扎营睡觉 (室外安全)",
        "可车内小睡 (车辆已停稳)",
        "营地已扎好 (可直接休息)",
        "等待玩家角色就绪",
        "角色已倒地，无法休息",
        "正在被警方通缉，无法露营",
        "正处于战斗中，无法露营",
        "水中或游泳时无法扎营",
        "室内无法扎营（请到室外空地或安全屋）",
        "车辆仍在移动，请先完全停稳再小睡",
        "当前禁止车内小睡（请在设置中开启或下车）",
        "请先停下脚步再扎营休息",
        "正在休息中...",

        "野外露营休息中...",
        "车内小睡中...",
        "精神饱满地醒来了",
        "营地已扎好，可以开始休息",
        "已收拾营地并熄灭火源",
        "远离营地，已自动收拾营地",
        "已尝试触发游戏存档",
        "已保存营地道具模型到配置文件",
        "已清空全部自定义营地模型",
        "已扫描到 %d 个附近原生道具（最近 %.1fm）",
        "营地已就绪 (距 %.0fm)  %s 休息或收营",
        "%02d:%02d  ->  %02d:%02d  (+%d 小时 %02d 分)"
    };

    static const Strings kEn = {
        "CAMP & SLEEP",
        "Toggle",
        "Enter / A  Run",
        "Enter / A  Toggle",
        "Left / Right  Change",
        "Enter / A  Open      Back / B  Return",

        "STATUS",
        "CAMPGROUND",
        "REST & SLEEP",
        "ADVANCED",

        "Pitch Camp Here",
        "Pack Up Camp",
        "Camp pitched: rest here or pack up when ready",
        "Set up a field camp outdoors (optional fire & native props)",

        "Sleep until Morning (06:00)",
        "Sleep until Noon (12:00)",
        "Sleep until Evening (18:00)",
        "Sleep until Midnight (00:00)",
        "Custom Sleep Duration (Hours)",
        "Sleep for Custom Duration",

        "Camp Props & Scanner (Native)",
        "Rules & Settings",

        "Scan Nearby Native Props (20m)",
        "Walk near a beach tent, campfire or chair and scan. Also logs to shvi\\camping-sleep-props.txt",
        "(No nearby props scanned yet)",
        "Selected Nearby Prop",
        "Use Selected as Tent Model",
        "Use Selected as Firepit Model",
        "Use Selected as Chair Model",
        "Use Selected as Bedroll Model",
        "Test Spawn Selected Prop Ahead",
        "Clear All Custom Camp Models",

        "Realistic Rules (Outdoor & Safe)",
        "Allow Car Nap (When Stopped)",
        "Restore Full Health on Wake",
        "Restore Stamina on Wake",
        "Natural Weather Shift (>=4h)",
        "Auto Pack Up on Wake",
        "Spawn Script Campfire (2.6m Ahead)",
        "Experimental Camp Map Marker",
        "Show Camp Status Pill",
        "Experimental: Trigger Save on Wake",
        "Gamepad Combo (LB + D-Pad Down)",
        "Language",
        "Auto",
        "Chinese",
        "English",

        "Ready to Camp Outdoors",
        "Ready for Car Nap (Stopped)",
        "Camp Pitched (Ready to Rest)",
        "Waiting for player ped",
        "Cannot sleep while incapacitated",
        "Cannot camp while wanted",
        "Cannot camp during combat",
        "Cannot camp in water or swimming",
        "Cannot pitch camp indoors (go outside)",
        "Stop the vehicle completely to nap",
        "Car nap disabled (step outside or enable)",
        "Stand still to pitch camp",
        "Resting...",

        "RESTING AT CAMP...",
        "NAPPING IN VEHICLE...",
        "Woke up feeling rested",
        "Camp pitched. Ready to sleep.",
        "Camp packed up cleanly",
        "Moved away: camp packed up automatically",
        "Requested native savegame operation",
        "Saved native prop model to camping-sleep.ini",
        "Cleared all custom camp models",
        "Scanned %d nearby native prop(s) (nearest %.1fm)",
        "CAMP ACTIVE (%.0fm)  %s to Rest",
        "%02d:%02d  ->  %02d:%02d  (+%dh %02dm)"
    };

    return zh ? kZh : kEn;
}

}  // namespace camp
