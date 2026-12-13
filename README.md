# Camping & Sleep · 野外露营与睡觉

在 GTA VI 离线故事模式中野外扎营、在停稳的车里小睡，或直接睡到指定时刻。按 **F11** 或 **LB + 十字键下** 打开菜单。默认醒后收营并隐藏营地距离。

Pitch a camp, nap in a parked car or sleep until a chosen time in GTA VI story mode. Open the menu with **F11** or **LB + D-pad Down**. By default the camp and its distance indicator clear on wake.

[中英文操作与安装说明 · Installation and controls](USAGE.txt)

## Build on Windows x64

Use MSVC with C++20, CMake 3.24 or newer and a Windows SDK containing `GameInput.h` and `gameinput.lib`. Extract `shvi-sdk-0.4.0.zip` from [ScriptHook VI v0.4.0](https://github.com/modpapi/scripthook-vi/releases/tag/v0.4.0) beside this checkout. The SDK directory should contain `sdk/cmake/ShviMod.cmake`.

```powershell
cmake -S . -B build -A x64 -DSHVI_SDK_DIR=../shvi-sdk-0.4.0
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Copy `build/shvi/plugins/camping-sleep.asi` to the active host's `shvi/plugins` folder. The target is the 1.0.2.1 build running through ScriptHook VI 0.4.0 (ABI 1.12) on Windows. In-game model placement is experimental.

## Input

The menu reads controller events through Windows GameInput. ScriptHook VI filters keyboard polling and XInput navigation while the menu is open or the character is sleeping. For Vodka RDNA with an Xbox controller, select the XInput fallback by pointing `LARP_SDL_PATH` at an empty directory before launching Vodka. A log entry containing `host pads: from XInput` confirms the selection. Direct SDL, raw mouse and launcher hotkeys have separate input paths.

## License

Camping & Sleep is licensed under [GPL-3.0-or-later](LICENSE). The external [ScriptHook VI SDK](https://github.com/modpapi/scripthook-vi) uses GPL-3.0-or-later. Its [NativeDB](https://github.com/modpapi/scripthook-vi/tree/v0.4.0/nativedb/db) provides the native names and signatures under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
