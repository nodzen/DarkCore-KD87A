# 1.0.2 · EB73F4C9

Firmware only. Control and Flash remain at 1.0.1.

- Arm keyboard reports before periodic RGB rendering. Skip redundant PWM writes for adjacent columns and pause animation while USB is suspended.
- Preserve Snap Tap key order when applying filter or mode changes. A planned flash pause no longer triggers a false watchdog release.
- Cancel temporary lighting and incomplete effect uploads on USB reset, suspend or reconfiguration. Ignore stale vendor completions on wake and reconfiguration.

**Software-tested only. Flash at your own risk.** Export effects first: the update resets settings and slots. [Установка](https://github.com/nodzen/DarkCore-KD87A/blob/main/README.ru.md) · [Install](https://github.com/nodzen/DarkCore-KD87A/blob/main/README.md)

# 1.0.1 · ADDBAFF5

- Empty slots now clear the editor and show how to start. Save directly to the selected slot.
- Live KD87A layout with nine presets, editable palettes, direction, width and speed. Onboard effects use 17 RGB columns at 1000 Hz. Preview without writing flash.
- Run `sh tools/demo.sh` from source for a simulated keyboard and screen without USB access.

**Software-tested only. Flash at your own risk.** Export your effects before upgrading: flashing resets settings and slots. [Установка](https://github.com/nodzen/DarkCore-KD87A/blob/main/README.ru.md) · [Install](https://github.com/nodzen/DarkCore-KD87A/blob/main/README.md)

# 1.0.0 · 698E30F2

- One static colour and three named onboard loops. Fn+0…3 switches slots at 1000 Hz.
- Control RGB Studio: six presets, 24 editable steps, preview, .dcfx files and 5–60 FPS screen colour sync.
- Fixed two sources of missed measurements and changed the 2000 Hz dimming method. Hardware confirmation is pending.
- Use the included Flash and Control. Upgrades from 1.0 RC4 reset the profile and slots.

**Software-tested only. Flash at your own risk.** [Установка](https://github.com/nodzen/DarkCore-KD87A/blob/main/README.ru.md) · [Install](https://github.com/nodzen/DarkCore-KD87A/blob/main/README.md)

# 1.0.0-rc.4 · EE3DF523

🔴 **Tested and working on the optical Dark Project KD87A White, PCB GK8110P RGB REV1.1, MCU M252SD2AE.**

First public build.

- SOCD (Snap Tap) for A/D, W/S and Q/E
- 1000 or 2000 Hz matrix scanning with USB SOF sync, 1000 Hz USB polling
- Independent press and release debounce, fast WASD, NKRO and Fn+Win lock
- Static RGB, onboard profile and scan diagnostics

[Windows x64 ZIP](https://github.com/nodzen/DarkCore-KD87A/releases/download/v1.0.0-rc.4/DarkCore-KD87A-1.0.0-rc.4-EE3DF523-Win64.zip) includes the firmware, Flash and Control. [Installation](https://github.com/nodzen/DarkCore-KD87A/blob/main/README.md) · [Установка и возврат на сток](https://github.com/nodzen/DarkCore-KD87A/blob/main/docs/wiki/Upgrade.md)

Connect factory DP V1.04.01 over USB **without Esc**. Flashing resets settings. Factory installation and rollback have only been tested in simulation.

### Known issues

- [Control may show no latency reading.](https://github.com/nodzen/DarkCore-KD87A/issues/1)
- [RGB colour shifts below full brightness at 2000 Hz.](https://github.com/nodzen/DarkCore-KD87A/issues/2)

---

The firmware and tools are provided **“AS IS”**, without warranty of any kind. Flashing may damage your keyboard or render it unusable. **Use at your own risk.**

Прошивка и программы предоставляются **«как есть» (AS IS)**, без каких-либо гарантий. Установка прошивки может повредить клавиатуру или полностью вывести её из строя. **Используйте на свой страх и риск.**
