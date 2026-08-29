# Quick Trade SKSE

Quick Trade SKSE 1.0.7 is an SKSE plugin for Skyrim AE 1.6.1170. Hold the game's current Sprint binding and press Activate while aiming at an available merchant to open the real BarterMenu directly.

## Runtime requirements

- Skyrim AE 1.6.1170 (Steam)
- SKSE 2.2.8
- Address Library for SKSE Plugins with the 1.6.1170 database

Follower Equip Control is optional. Current player teammates are deliberately ignored, so FEC can handle them when installed and vanilla activation handles them otherwise.

## Configuration

`SKSE/Plugins/QuickTrade.ini` contains the only configurable option:

```ini
[Logging]
Enabled=false
```

Diagnostics are disabled by default. Set the option to `true` to record binding caches, raw input, target state, and decisions. Plugin loading, hook failures, warnings, and errors remain logged in either mode. The plugin never writes to the config file.

Sprint follows the current gameplay binding for keyboard keys, mouse buttons, and gamepad buttons. A mouse wheel direction cannot act as the held Sprint modifier because it has no held state. Activate continues to use the event already recognized by the game's ActivateHandler on any supported device.

Diagnostic output is written to `Documents/My Games/Skyrim Special Edition/SKSE/QuickTrade.log`. Each initial Activate press records the raw input state and, when the hook is reached, the crosshair actor, safety checks, vendor service data, and the final open or forward reason. A raw Activate line without a matching hook line indicates that an outer hook such as FEC consumed the event first.

## State and uninstall safety

The package contains one DLL and the logging INI. It has no plugin file, Papyrus scripts, serialization, polling task, or persistent actor state. Exit the game before disabling or removing it. No save cleaning is required.

## Build

The build is pinned to CommonLibSSE-NG 6.7.1 commit `70c1acd5261210982bd52f6d4468a082fe04d798` and the vcpkg baseline in `vcpkg.json`.

```cmd
build.cmd --check
build.cmd
```

The build tree is `C:\qt-build`. The final package is written to:

```text
D:\Games\Skyrim\MO2\downloads\Quick Trade 1.0.7.zip
```

The build does not install or enable the mod.

## Attribution and license

The chain-preserving ActivateHandler hook and Sprint input handling were implemented with reference to Follower Equip Control 2.1.0 by iRonoa9, commit `ab02033cea9f3cb5e65d5b16f1a7dd887fb4de9f`. This project is distributed under GPL-3.0-or-later; see `LICENSE`.
