<img src="docs/JakCraftLogo.png">

> **To play**, download the JakCraft ZIP attached to a GitHub release. GitHub’s automatic source archives are for developers. See [Build from source](#build-from-source) to compile the mod locally.

Play Minecraft inside Jak 3 on Windows. Press **F7** to take control of Steve, place blocks, use items and fight alongside characters from Jak’s world. With the optional Wither Storm mod, you can bring the battle to Haven City and Spargus.

> **Use a dedicated Prism instance and a copy of your Jak 3 save.** On startup, the mod creates or opens a creative void world called `passthrough`, changes graphics settings and clears that world’s inventory to give you a starter kit. Explosions and the Wither Storm can cause permanent damage. Restoring the installation files won’t undo changes to saves, worlds or settings.

## Requirements

| Component | What you need |
| --- | --- |
| PC | 64-bit Windows, Windows PowerShell 5.1, an SSE4.2-capable CPU and a GPU that supports OpenGL 4.3. The bundled executable runs without AVX or AVX2. |
| Jak 3 | Your own extracted copy running in [Theo56785’s Non-AVX OpenGOAL fork](https://github.com/Theo56785/jak-project-non-avx/tree/b09c0a8cd8f7149a9f80352efa90e099ec0f6dd3). Use revision `b09c0a8` and confirm that Jak 3 starts before installing the mod. |
| Minecraft | Minecraft Java Edition **1.20.1**, 64-bit Java 17, [Prism Launcher](https://prismlauncher.org/) and [Forge 47.4.10](https://files.minecraftforge.net/net/minecraftforge/forge/index_1.20.1.html). This release supports Forge only. |
| Optional battle | Get [Cracker’s Wither Storm Mod](https://www.curseforge.com/minecraft/mc-mods/crackers-wither-storm-mod) 4.2.1 for Forge 1.20.1 and any dependencies listed for that version. Add `witherstormmod-1.20.1-4.2.1-all.jar` to the same instance. |

The package includes the modified OpenGOAL executable, a patch for the GOAL modules and the JakCraft Forge JAR. You supply the games, the matching OpenGOAL DLLs, Forge and any optional mods. The installer works offline.

## Install

1. Create a dedicated Minecraft 1.20.1 instance in Prism Launcher. Open **Edit → Version**, install Forge 47.4.10, launch the instance once and close the game. Close Jak 3 and any other clients running under `javaw.exe`.
2. Extract the **entire release ZIP** into a writable folder. For automatic detection, place the extracted folder inside the OpenGOAL project root or alongside a folder named `jak-project-non-avx`. Keep the batch files, `JakCraft.ps1`, `files` and `licenses` together.
3. Run **`Verify.bat`**. Check the paths it finds. If asked, enter the OpenGOAL folder that contains `out`. If Prism has more than one compatible instance, select the number of your dedicated instance. Verification leaves both installations unchanged.
4. Run **`Install-All.bat`** and wait for confirmation. To install just one side, run `Install-Jak.bat` or `Install-Minecraft.bat`. Your account needs write access to each selected folder.

The installer looks for `out\jak3\iso` and one of `out\build\Release\bin\gk.exe`, `bin\gk.exe` or `gk.exe` under the same project root. The executable needs matching copies of `common.dll`, `SDL3.dll`, `imgui.dll`, `avcodec-63.dll`, `avformat-63.dll` and `avutil-61.dll`.

Prism’s default folder is `%APPDATA%\PrismLauncher`. The installer recognizes both `minecraft` and `.minecraft` in Minecraft 1.20.1 instances running Forge 47.x.

### Custom paths and portable Prism

Open Command Prompt in the extracted folder. Replace the example paths with your own. Use the instance’s **folder name**, which may differ from the display name in Prism.

```bat
set "JAKCRAFT_JAK=D:\Games\jak-project-non-avx"
set "JAKCRAFT_PRISM=D:\Games\PrismLauncher"
set "JAKCRAFT_INSTANCE=JakCraft"
Verify.bat -NoPrompt
Install-All.bat -NoPrompt
```

These variables apply to the current command window. You can also pass `-JakRoot`, `-PrismRoot` and `-Instance` directly to the batch files. For unattended use, set `JAKCRAFT_NO_PAUSE=1` to skip the final pause. A successful command returns exit code zero.

## Play

1. Launch **one** Minecraft instance through Prism. Wait for the `passthrough` world to load. Leave Minecraft open and rendering in the background.
2. Run `Play-Jak.bat`, load a save and wait until you can control Jak. Stand on level ground and give the Jak window focus.
3. Press **F7**. Give the terrain scanner a few moments to map the ground, then try moving, looking around and placing a block. Press F7 again to return to Jak.

| Control in the Jak window | Action |
| --- | --- |
| F7 | Turn JakCraft on or off |
| F5 | Switch between first-person and third-person views |
| WASD and mouse | Move and look around |
| Space / Shift / Ctrl | Jump or ascend / crouch or descend / sprint |
| Left / right mouse button | Attack or break / use an item or place a block |
| Mouse wheel or 1–9 | Select a hotbar slot |
| Q / F / middle mouse button | Drop an item / swap hands / pick a block |
| E / Esc | Open inventory / close a screen |
| F8 | Rescan the ground |
| F9 / Shift + F9 | Summon the initial or phase 4 Wither Storm with the optional mod installed |

Steve gets a 35% speed boost by default. Add `-Djakcraft.speed=1.0` to the instance’s JVM arguments to use the original movement speed. The supported range is 1.0 to 2.0. To disable automatic world loading, add `-Dpassthrough.noAutoWorld=true`.

## Restore or update

Close both games and run **`Restore.bat`** with the same paths and instance. To restore just one side, run `Restore.bat -Mode Jak` or `Restore.bat -Mode Minecraft`. Restore the previous installation before updating OpenGOAL or installing a new JakCraft release.

- The installer backs up replaced files in `.jakcraft-backup` under the OpenGOAL root and the Prism instance folder. Keep those folders until you restore. The installer removes the used backups after verifying the restored files.
- For Jak 3, the installer replaces `gk.exe` and patches 21 modules in `GAME.CGO`, `CWI.DGO` and `WWD.DGO`. It checks each module’s SHA-256 hash and preserves other objects.
- For Prism, it backs up previous active `passthrough-forge*.jar` files and installs `passthrough-forge-jakcraft.jar`. Move any manually renamed copy of the old JAR out of `mods` first. Keep only one copy of the `passthrough` mod.
- If the installer detects changes made after installation, it stops the restore. Save your edits and preserve the backups before resolving the conflict.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| Incompatible modules or missing DLLs | Confirm the fork revision and folder layout. Start with a working installation and use DLLs from the same build. |
| Prism instance missing | Launch the instance once. Check `instances\<folder>\mmc-pack.json`, the Forge version and the portable Prism path. |
| No picture after pressing F7 | Enter the correct Minecraft world and load a playable area in Jak. Keep one Minecraft instance open, unpaused and visible in the background. The connection uses `127.0.0.1:25599` and `Local\MCPassthroughFrame`. No router configuration is needed. |
| Gaps in the ground | Wait for the terrain scan and press F8. Slopes, water, area transitions and vehicle collisions use approximations. |
| F9 has no effect | Check that the selected instance has the correct Wither Storm version and dependencies. |
| Unable to drag items | Drag items in the Minecraft window. The bridge forwards inventory keyboard shortcuts. |

When reporting a problem to JakCraft, include the versions, the area in Jak 3, steps to reproduce it and relevant excerpts from `jak3.log` and `logs/latest.log`. Remove any personal information first.

## Credits and licenses

JakCraft is an independent community project built on [OpenGOAL](https://github.com/open-goal/jak-project) and Theo56785’s Non-AVX fork. The bridge is based on [Rehan and the universal-modder contributors’ example](https://github.com/rehan-remade/universal-modder/tree/main/examples/minecraft-gta5-passthrough) and its Forge adaptation with Wither Storm support. Thanks to the Forge, Prism Launcher and Cracker’s Wither Storm Mod teams. OpenAI Codex assisted with development and packaging.

See the [OpenGOAL ISC license](licenses/OpenGOAL.txt) and the [universal-modder MIT license](licenses/universal-modder.txt). The games and third-party mods belong to their respective owners. JakCraft is unofficial and unaffiliated with Sony, Naughty Dog, Mojang or Microsoft.

## Build from source

The repository contains the native host in `passroughtjak/`, OpenGOAL changes in `patches/opengoal-jakcraft.patch`, the complete Forge project in `passroughtforge/mc-forge/` and release scripts in `installer/`. Place `jak-project-non-avx` beside `passroughtjak`. Use a separate development checkout and your own extracted game data.

### Native host and GOAL

Open the Visual Studio 2022 x64 Developer Command Prompt with LLVM/Clang, Ninja, CMake and NASM on your PATH. The reference CPU is an Intel Core i5-650. Keep all native dependencies within the SSE4.2 instruction set.

```bat
git -c core.autocrlf=false clone https://github.com/Theo56785/jak-project-non-avx.git jak-project-non-avx
cd jak-project-non-avx
git -c core.autocrlf=false checkout b09c0a8cd8f7149a9f80352efa90e099ec0f6dd3
git submodule update --init --recursive
cmake --preset Release-windows-clang -B out/build/Release
cmake --build out/build/Release --target gk goalc -j 3
```

Prepare Jak 3 with the fork’s extraction tools. Build the original GOAL modules first and keep a local copy of the unmodified objects. These commands require the extracted game data and a working OpenGOAL setup.

```bat
out\build\Release\bin\goalc.exe --proj-path "%CD%" -g jak3 -c "(make-group \"iso\")"
xcopy /I /Y out\jak3\obj\*.o ..\build\base\
git apply --check ..\patches\opengoal-jakcraft.patch
git apply --whitespace=nowarn ..\patches\opengoal-jakcraft.patch
cmake --preset Release-windows-clang -B out/build/Release
cmake --build out/build/Release --target gk goalc -j 3
out\build\Release\bin\goalc.exe --proj-path "%CD%" -g jak3 -c "(make-group \"iso\" :force #t)"
cd ..
```

The patch enables `JAKCRAFT` through CMake. The distributed executable was linked incrementally using `scalar.cpp` for compatibility with older STL objects. A clean CMake build sets `_USE_STD_VECTOR_ALGORITHMS=0`. Before sharing a new build, inspect the final executable with `llvm-objdump -d --no-show-raw-insn` and audit the code emitted by `goalc`.

### Forge and release packaging

Install JDK 17, Gradle 8.8 and Python 3.10 or later. Set `JAVA_HOME` and put `witherstormmod-1.20.1-4.2.1-all.jar` in `passroughtforge\mc-forge\libs`. This is a compile-time dependency even if you plan to play without the Storm. The first build may download ForgeGradle dependencies.

```bat
set "JAVA_TOOL_OPTIONS=-XX:UseAVX=0"
cd passroughtforge\mc-forge
gradle build --no-daemon
cd ..\..
powershell -NoProfile -ExecutionPolicy Bypass -File .\Package.ps1 -OriginalObjects .\build\base
```

`Package.ps1` checks the Mixins, runs `generate_delta.py` and writes the release to `dist\JakCraft`. Choose a new `-Destination` for each build. Override `-Project`, `-Executable` or `-Jar` if your paths differ. The `jak3.jkp` patch contains copy and insert operations for 21 GOAL modules and the SHA-256 hashes of the original and patched code. Zip only the generated release folder. Test on a copy of a clean installation, install twice and compare the files after restoring.

### Code map

- `bridge.cpp`, `shader.h` and `ipc.h` handle compositing before the HUD, shared memory and the local WebSocket connection.
- `actions.cpp` and `battle.inc` synchronize controls, terrain, actors, damage and battle events. `ENTITY_IDS.txt` lists the registered types.
- `SteveMotion.java`, `PlayerSync.java`, `JakActors.java` and `WorldBridge.java` handle player simulation and integration with Minecraft. All modified Java files are already in their source packages.
- `actions_test.cpp`, `ipc_test.cpp`, `SteveTest.java` and `Test-ForgeMixins.ps1` check parts of the bridge. Visual testing requires both games.
