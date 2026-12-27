# CroPad — PS Vita Bluetooth controller for Windows PC

Use your **PlayStation Vita as a wireless gamepad for PC**. This PS Vita homebrew app connects directly over Bluetooth in standard HID or experimental DualShock 4 (DS4) mode. No Wi-Fi, extra hardware on the Vita or PC companion app required.

**[Download CroPad.vpk](https://github.com/Cropsii/CroPad/releases/latest/download/CroPad.vpk)** · [Release notes](https://github.com/Cropsii/CroPad/releases/latest) · [SHA256SUMS](https://github.com/Cropsii/CroPad/releases/latest/download/SHA256SUMS) · [Русский](README.ru.md)

[Installation](#installation) · [Pair with Windows](#first-connection-on-windows) · [Vita theme](#vita-theme) · [Game labels](#game-labels) · [Controls](#controls) · [Troubleshooting](#troubleshooting) · [Building](#building)

**Requires a modified PS Vita running actual firmware 3.65**, HENkaku/taiHEN and VitaShell. CroPad uses an experimental kernel module. Save your progress before connecting because Bluetooth failures and system crashes are possible.

| Settings and input test | Game screen with custom labels |
| --- | --- |
| ![Settings and a live diagram of the Vita controls](docs/images/known.png) | ![Isaac example with Active item on L2 and a separate L button](docs/images/isaac.png) |

*Screenshots show Classic with simulated input.*

## Vita theme

New installations start in Classic. Select **Theme → Vita**, hold **SELECT + START** to exit, then reopen CroPad. Hold **L** at launch to switch back to Classic.

![Animated waves from the Vita theme](docs/images/waves.gif)

**Color and motion.** In settings, press and release **SELECT** or tap **SELECT Color** in the top right. Pick [one of 12 colors](docs/images/wave-colors.png). Move a stick or drag a finger across the screen to see the waves react. **□** pauses or resumes the animation, **×** applies your choice and **○** cancels. The waves pause during gameplay and while the screen is blank.

**Tilt reflections.** Select **DS4** with **R** before connecting, then press **L** or tap **Gyro**. With the gyro on, tilt the Vita to move the highlights along the buttons. The gyro is off by default. CroPad stops sampling motion in HID mode and when the gyro is off. Waves still react to menu changes.

To keep motion controls in games and turn off menu animation, press **SELECT**, pause motion with **□** and apply with **×**.

**During play**, each corner lights up only for the touch surface selected in settings. Shoulder icons sit directly above the sticks. In DS4 mode the thin strip on the touchpad shows the lightbar color sent by your PC.

**Navigation.** Tap a control on the diagram or a row in the list to select it. Tap the selected row to change the value or edit a label. Hold **↓** to move down to **Profiles** and press **×** to open it. You can also press **○** from any settings row.

## Features

- Standard Bluetooth HID or an experimental DualShock 4 profile with motion, touchpad input and lightbar color display.
- Per-game L/R layouts and four touch zones. Assign each zone to the front, rear, both or neither.
- [Six sets of game labels](#game-labels) with custom text and [144 icons](docs/images/library.png).
- Reconnect to a saved PC with START. Open settings during play without disconnecting.
- English and Russian menus, a screen timer and selectable polling targets of 125, 250 or 500 Hz.

## Game labels

**Use R to fire in Risk of Rain 2.** In settings, highlight **Physical L / R** and press **Right** once from the default. **L2 / R2** puts both triggers on the Vita buttons. L1 and R1 move to the upper touch corners. Choose **L1 / R2** to swap just the right side, **L2 / R1** for the left, or **L1 / R1** to restore the default. Keep the corresponding touch zones enabled to use both actions.

**Save a layout for one game.** Press **○**, select a slot with **L / R**, then press **△** to cycle layouts. The diagram highlights the selected corner or shoulder. The Vita theme shows assigned icons in both the profile list and the diagram. When you swap a shoulder and a trigger, the icon moves with its action. The layout with labels off is saved separately. The example below uses custom labels.

![Risk of Rain 2 example with Fire mapped to the right shoulder](docs/images/triggers.png)

**Try the Isaac example.** In settings, press **○** to open **L/R and labels**. With labels off, press **×** to select the first slot. Press **○** to go back, then **START** to connect or resume. A lightning bolt marks **Active item** on L2. The physical L button has its own row marked **L / L1**.

![Game label editor with the L2 action selected and a preview on the right](docs/images/labels.png)

Choose the game manually. Typing a caption leaves the mapping unchanged. To edit during play, tap **SELECT + START** first. CroPad pauses controller input while the menu is open.

| In the label editor | Action |
| --- | --- |
| L / R | Cycle through six games and Off. Turning labels off keeps your edits. |
| △ | Change the L/R layout for the current slot. |
| Up / Down | Select the name, a touch zone or a physical shoulder. |
| Left / Right | Open the icon grid for the selected button. |
| × | Edit the selected name or label. |
| □ | Clear the selected button's text and icon. |
| ○ | Return to settings. |

### 144 icons

Press **○** in settings, pick a game with **L / R**, highlight a button and press **←** or **→**. You can also tap **Icon** in the Vita theme or tap the icon column in Classic.

Use **L / R** to browse six categories. Tap an icon or choose one with the D-pad and press **×**. **○** cancels. **□** inside the grid removes only the icon and keeps the text. [See all 144 icons](docs/images/library.png).

![Choosing a rifle icon for the right trigger with the Vita diagram visible](docs/images/icons.png)

**Typing.** Select a game name or button and press **×**. The Vita theme opens the system keyboard. In Classic, tap letters or use the D-pad and **×**. On the Classic keyboard, **L** changes case, **R** switches languages and **□** deletes a character. Both themes support up to 12 characters in English or Russian. **START** saves the text and **○** cancels.

## Compatibility

The project owner has tested pairing and reconnecting on one modified Vita running 3.65 with Windows. Other Vita units, adapters, firmware versions and host platforms remain unverified. A spoofed firmware number is insufficient. The DS4 profile does not establish support for PlayStation consoles. Games that require XInput may need Steam Input or another controller mapper.

## Installation

1. If CroPad is running, hold **SELECT + START** to exit. A clean update from v1.9.9, v2.0.1 or v2.0.2 uses the same driver and needs no reboot.
2. Enable Bluetooth in Vita settings. Disconnect other Bluetooth accessories and disable conflicting controller plugins.
3. Transfer [CroPad.vpk](https://github.com/Cropsii/CroPad/releases/latest/download/CroPad.vpk) over USB or FTP to a folder such as `ux0:data/` or `uma0:VPK/`.
4. Open the VPK in VitaShell and confirm installation. You can install over a previous version. CroPad needs no separate kernel plugin or taiHEN configuration changes.
5. Launch CroPad from LiveArea. After an interrupted session, press **START** as usual.

**Kernel module.** CroPad leaves the firmware and `config.txt` unchanged. The first connection attempt with **START** loads the module into RAM. A clean exit with **SELECT + START** removes the Bluetooth hook. The module stays idle in memory until reboot and CroPad can reuse it. Keep `cropadbt141.skprx` out of the boot configuration.

**Language.** New installations start in English. Select **Language / Язык** at the bottom of the list and press **×**. In Classic, pressing **↑** once from the first row jumps there. Settings files from before v1.5.0 open in Russian.

## First connection on Windows

1. Press **R** in CroPad settings to select **HID** or **DS4**. Start with HID if you're unsure.
2. Press and release **START**. The Vita stays discoverable for up to 90 seconds.
3. In Windows, open **Settings → Bluetooth & devices → Add device → Bluetooth**. Select **PlayStation Vita** and follow the pairing prompts. Skip the PAN network connection.
4. When CroPad shows **Gamepad ready**, press and release **×** to confirm your own PC.
5. On Windows, press **Win + R**, run `joy.cpl` and open the controller's properties to test buttons and sticks.

## Reconnect

To save your PC, hold **SELECT + START** for about 1.1 seconds to exit, or tap the same combination and press **△** in the menu to disconnect.

Next time, turn on Bluetooth on your PC, select the same HID or DS4 profile and press **START** when you see **My PC**. Release the buttons and center the sticks. If the connection fails, press **×** to retry or **□** to start a new search.

To forget the saved PC, hold **△** for 1.5 seconds in settings before connecting. Windows keeps its pairing.

## Controls

| Vita control | In play |
| --- | --- |
| Physical L / R | L1 / R1 by default, configurable per game |
| Upper left / right touch corners | L2 / R2 by default, L1 / R1 on swapped sides |
| Lower left / right touch corners | L3 / R3 |
| D-pad, face buttons and sticks | Normal controller input |
| SELECT or START separately | Select or Start in HID, Share or Options in DS4 |
| Tap SELECT + START | Wake the display or toggle the in-game menu |
| START in the in-game menu | Resume play |
| △ in the in-game menu | Disconnect and return to settings |
| Hold SELECT + START | Exit cleanly |
| Hold the center in HID or the bottom center control in DS4 | Toggle a black frame |

**Touch zones.** All four default to the rear panel. In settings, select a row with Up or Down and change it with Left, Right or **×**. Choose Rear, Front, Both or Off. **□** in the main settings resets controls including the current L/R layout while keeping your language and game labels.

**DS4.** Press **L** in DS4 settings to toggle motion. Use the on-screen PS and Click buttons. The Vita reserves its physical PS button. **DS4 Full** means the host requested extended reports. Motion and touchpad support vary by game. Physical rumble is unavailable.

| HID | DualShock 4 |
| --- | --- |
| ![HID controls and polling indicators](docs/images/game.png) | ![DS4 touchpad, lightbar and on-screen buttons](docs/images/ds4.png) |

## Troubleshooting

| Symptom | What to do |
| --- | --- |
| Bluetooth unavailable | Turn on Bluetooth in Vita settings, return to CroPad and press **START** or tap **Retry** in the Vita theme. Once the driver stops, you can also close the app here without a session warning. |
| Connection or search stopped | After cleanup you can change settings and press **START** to retry. CroPad checks the driver before reconnecting. |
| Finishing the previous connection | Wait for settings to return automatically or press **×** to check now. If the driver stays stuck or CroPad reports an old driver, restart the Vita. |
| Previous session interrupted | CroPad archives a recognized session record on **START**. If the record is damaged or unrecognized, hold **× for 2 seconds** on the warning screen to back it up. Your settings and saved PC are kept. |
| Installation fails | Download the VPK again, check [SHA256SUMS](https://github.com/Cropsii/CroPad/releases/latest/download/SHA256SUMS) and transfer the intact file. |
| Windows only lists a network device | Skip PAN. Start a new search, confirm with **×** when ready and check `joy.cpl`. |
| Windows shows a connection but DS4 is not ready | Let CroPad retry automatically. If **Reconnect Vita** appears, press **×** to restart the Bluetooth link between this Vita and the saved PC. This can briefly interrupt their audio connection. Pairing is preserved. **□** starts a new search without requesting a disconnect. |
| Reconnect fails after switching HID / DS4 | Try the saved profile first. If needed, remove the old Vita pairing in Windows and pair again. |
| Input lags or Bluetooth stalls | Try 250 or 125 Hz and reduce interference. The displayed rate measures reads on the Vita. End-to-end latency depends on the rest of the connection too. |
| Black display | Tap **SELECT + START** to wake. CroPad now draws a black frame and keeps the display powered so the controls stay active. |
| Silent Vita speakers | Exit by holding **SELECT + START**. CroPad asks the system to disconnect the confirmed PC and keeps the pairing. If sound is still missing, check the [Bluetooth audio output indicator](https://manuals.playstation.net/document/gb/psvita/settings/bluetooth.html). Speaker recovery still needs hardware testing. |

### Files and privacy

CroPad saves changes when you connect, disconnect or exit normally. After editing during play, disconnect or exit cleanly before closing the app.

| File in `ux0:data/` | Contents |
| --- | --- |
| `CroPad.cfg` | Controls, language, display and controller profile |
| `CroPad.labels` | Six games, their labels and icons, the active slot and L/R layouts |
| `CroPad.host` | **Keep private.** Contains your PC's Bluetooth address. |
| `CroPad-2.0.3.log` | Diagnostics. The fallback folder is `uma0:data/`. |

When reporting a problem, include your firmware, profile and steps to reproduce it. Remove personal information from any logs you share.

## Automated builds

[![Build CroPad](https://github.com/Cropsii/CroPad/actions/workflows/build.yml/badge.svg)](https://github.com/Cropsii/CroPad/actions/workflows/build.yml)

Pushes and pull requests to `main` run a VitaSDK build and host tests. [Actions](https://github.com/Cropsii/CroPad/actions) provides the VPK and checksums for each successful build. A new version on `main` also becomes the [latest release](https://github.com/Cropsii/CroPad/releases/latest). Existing releases stay unchanged.

To publish, update `src/version.h`, optionally add `docs/releases/vX.Y.Z.md` and push to `main`. The workflow uses GitHub's built-in token.

## Building

Use VitaSDK with taiHEN stubs, GNU Make, Python 3 and a host C compiler with ASan/UBSan. The VPK build also needs Git, patch, a C++14 host compiler and zlib development headers. The first build fetches pinned [PAF headers](https://github.com/GrapheneCt/ScePaf-RE), [VitaSDK bindings](https://github.com/Princess-of-Sleeping/vitasdk-paf-component) and [resource compiler](https://github.com/Princess-of-Sleeping/psp2cxml-tool) into `build/`. Firmware modules are loaded on the console.

```sh
export VITASDK=/path/to/vitasdk
export PATH="$VITASDK/bin:$PATH"
make
make test
```

The VPK appears in the project root. Host tests simulate the driver, Bluetooth traffic and input. Hardware compatibility and latency still require testing on a Vita.

Run `sh tools/livearea.sh` with Pillow installed to regenerate previews and LiveArea artwork from `tests/preview.c`. The bitmap fonts are bundled. To rebuild them, run `python3 tools/font.py /path/to/inter/static` with `Inter-SemiBold.ttf` and `Inter-Bold.ttf` in that directory.

See the [technical notes in Russian](docs/technical-ru.md) for Bluetooth recovery, sampling and driver details.

## Credits and license

CroPad is distributed under GPL-3.0-or-later. See [LICENSE](LICENSE) and [NOTICE](NOTICE).

- [ironmanx75 / VitaPlay](https://github.com/ironmanx75/vitaplay-release) - Vita 3.65 Bluetooth transport research and GPL-3.0 code adaptation.
- [Phantom-StrangerX / PS-Vita-DS4BT](https://github.com/Phantom-StrangerX/PS-Vita-DS4BT) - MIT-licensed DS4 protocol and motion mapping. The retained notice credits kyokuheishin (vita-ns-controller) for portions of upstream code. See [upstream license](src/ds4/LICENSE) and [source identifiers](src/ds4/UPSTREAM).
- [Inter Project Authors](https://github.com/rsms/inter) - font bitmap, [SIL OFL 1.1](assets/OFL.txt).
- VitaSDK and taiHEN contributors - homebrew toolchain and runtime.

Independent homebrew. Sony, PlayStation and DualShock are trademarks of their respective owners.
