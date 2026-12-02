# Quick Trade SKSE

Quick Trade SKSE 1.1.0 is an SKSE plugin for Skyrim SE, AE, and VR. Hold the game's current Sprint binding and press Activate while aiming at an available merchant to open the real BarterMenu directly.

## Runtime requirements

| Edition | Game runtimes |
| --- | --- |
| Steam SE | 1.5.97 |
| Steam AE | 1.6.318, 1.6.323, 1.6.342, 1.6.353, 1.6.629, 1.6.640, 1.6.1130, 1.6.1170, 1.7.99, 1.7.104 |
| GOG AE | 1.6.659, 1.6.1179 |
| Skyrim VR | 1.4.15 |

Use the matching SKSE64 and Address Library, or SKSEVR and VR Address Library for VR. The Epic and Microsoft Store editions are unsupported by the official SKSE loader.

Follower Equip Control is optional. Current player teammates are deliberately ignored, so FEC can handle them when installed and vanilla activation handles them otherwise.

## Configuration

`SKSE/Plugins/QuickTrade.ini` contains the only configurable option:

```ini
[Logging]
Enabled=false
```

Diagnostics are disabled by default. Set the option to `true` to record binding caches, raw input, target state, and decisions. Plugin loading, hook failures, warnings, and errors remain logged in either mode. The plugin never writes to the config file.

Sprint follows the current gameplay binding for keyboard keys, mouse buttons, gamepad buttons, and mapped VR controller buttons. A mouse wheel direction cannot act as the held Sprint modifier because it has no held state. Activate continues to use the event already recognized by the game's ActivateHandler on any supported device.

Diagnostic output is written to `QuickTrade.log` in the active SKSE log directory. Each initial Activate press records the raw input state and, when the hook is reached, the crosshair actor, safety checks, vendor service data, and the final open or forward reason. A raw Activate line without a matching hook line indicates that an outer hook such as FEC consumed the event first.

## State and uninstall safety

The package contains one DLL and the logging INI. It has no plugin file, Papyrus scripts, serialization, polling task, or persistent actor state. Exit the game before disabling or removing it. No save cleaning is required.

## Build

The build is pinned to CommonLibSSE-NG v17.0.0 commit `0048f7342416deabaa547771aa743948f993ec9a` and the vcpkg baseline in `vcpkg.json`.

Set `VCPKG_ROOT` to a current vcpkg checkout with the manifest baseline available.

```cmd
build.cmd --check
build.cmd
```

The build tree is `C:\qt-build-v17`. The final package is written to:

```text
D:\Games\Skyrim\MO2\downloads\Quick Trade 1.1.0.zip
```

The build does not install or enable the mod.

## Attribution and license

The chain-preserving ActivateHandler hook and Sprint input handling were implemented with reference to Follower Equip Control 2.1.0 by iRonoa9, commit `ab02033cea9f3cb5e65d5b16f1a7dd887fb4de9f`. This project is distributed under GPL-3.0-or-later; see `LICENSE`.
