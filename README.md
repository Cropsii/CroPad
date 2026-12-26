# CroPad

**Turn your PS Vita into a wireless Bluetooth gamepad.**

[Русский](README.ru.md) · [Installation](#installation) · [Controls](#controls) · [Compatibility](#compatibility) · [Building](#building)

CroPad is experimental homebrew for a modified retail PS Vita running actual firmware 3.65. It uses the console's Bluetooth Classic radio to act as a HID gamepad. No Wi-Fi connection, external dongle on the Vita, or companion PC application is required.

![CroPad settings, rendered from the application](docs/images/known.png)

*Settings preview rendered with simulated input.*

**Language** — Select **Language / Язык** in settings or the in-game menu. Press Left, Right or X to switch immediately. From the first row, press Up once to reach it. New installations start in English. Older settings files open in Russian. Square resets controller settings and keeps your language. Your choice is saved when you connect, disconnect or exit normally.

## Features

- Standard Bluetooth HID and an experimental DualShock 4-compatible report profile.
- Two sticks, physical buttons and configurable touch zones for L2/R2/L3/R3.
- DS4 profile with motion data, touchpad reports and host lightbar color display.
- Saved host address, reconnect by START, and bounded Bluetooth transmit recovery.
- Selectable input polling targets of 125, 250 and 500 Hz. These are polling targets, not end-to-end latency measurements.
- Optional display blanking, automatic screen timer and in-game settings.
- No permanent kernel plugin registration.

## Compatibility

| Environment | Status |
| --- | --- |
| Modified PS Vita, actual firmware 3.65, Windows PC | Developer's device tested successfully, including reconnect in the user's setup |
| Other Vita units, Bluetooth adapters or firmware versions | No confirmed compatibility |
| macOS, Linux, Android, iOS, PS4, PS5, Switch, Xbox | No confirmed compatibility |

The DS4 report profile does not establish support for connecting to a PlayStation console. A game requiring XInput may need Steam Input or another host-side mapper. Individual games, motion and touchpad handling have not been independently verified.

## Installation

1. Confirm that your Vita actually runs **3.65** with a working homebrew environment (HENkaku/taiHEN and VitaShell). A spoofed firmware number is insufficient.
2. Save your games, shut down any older CroPad session by holding SELECT + START, and reboot the Vita. Enable Bluetooth in the system settings and disconnect other Bluetooth accessories. Disable conflicting Bluetooth controller plugins before use.
3. Download **CroPad.vpk** from the [Releases](https://github.com/Cropsii/CroPad/releases). Transfer it to your Vita via VitaShell USB or FTP. Either accessible storage volume (such as `ux0:data/` or `uma0:VPK/`) can hold the installer.
4. Open the VPK in VitaShell and confirm installation. Upgrading over an earlier CroPad installation is supported. Do not edit taiHEN configuration or install a separate kernel plugin for CroPad.
5. Launch CroPad from LiveArea.

**Kernel module warning.** This is experimental software. Bluetooth failures or system crashes are possible. Save your work first and do not manually delete crash/session guard files to force another launch.

## First connection on Windows

1. In CroPad settings, press R to choose normal HID or DS4. Keep the same profile when reconnecting. Use the D-pad to select settings and left/right or X to change values.
2. Press and release START to begin discovery (up to 90 seconds).
3. Open Windows Settings > Bluetooth & devices > Add device > Bluetooth. Select PlayStation Vita when it appears. Follow Windows pairing prompts. Ignore the PAN network connection.
4. When Vita shows that the gamepad is ready, press and release X to confirm your own computer.
5. Press Win + R on Windows, enter `joy.cpl`, open the controller's properties and check the sticks and buttons.

![CroPad live gamepad screen](docs/images/game.png)

*Live interface preview with simulated input and rates.*

## Reconnect

Use SELECT + START (hold for about 1.1 seconds) to exit cleanly so the host address is saved. Alternatively, open the in-game menu with a short SELECT + START press and choose Triangle to end the session and return to settings.

Next time, turn Bluetooth on in Windows, choose the saved profile and press START on Vita. The saved-host screen reads “My PC”. Successful reconnect sends a neutral report before live input. Existing Windows pairing should remain intact. Press X to retry if needed. Square requests a fresh discovery. Holding Triangle for 1.5 seconds in settings forgets CroPad's saved address without deleting the operating system's pairing.

![Saved host reconnect preview](docs/images/reconnect.png)

v1.4.1 handles temporary transmit queue overflow with progressive backoff and slower reporting during recovery. L2CAP resource refusal code 4 gets two bounded retries. Persistent failures still end the session.

## Game labels

Press **Circle** in settings to open **Game labels**. During play, tap SELECT + START first. Press **X** on the Off screen to try the editable Isaac example. The lightning bolt marks L2 as **Active item**. The physical L button appears separately as L / L1.

![In-game L2 example](docs/images/isaac.png)

- **L / R** switches between six games and Off. Up and Down select the game name or a button. Each game has its own labels for L, R, L2, R2, L3 and R3.
- **Left / Right** chooses an icon. **Square** clears the selected button's text and icon.
- **X** opens the keyboard. Tap letters or use the D-pad and X. **L** changes case, **R** switches alphabets and **Square** erases one character. Press **START** to accept up to 12 characters or **Circle** to cancel.
- **Circle** returns to settings. Press **START** to connect or resume.

Game selection is manual. Labels are visual reminders and leave controller input unchanged. CroPad saves the selected game and edits to `ux0:data/CroPad.labels` when you connect, disconnect or exit normally.

## Controls

| Vita action | Result |
| --- | --- |
| Physical D-pad, face buttons, L/R, sticks | Normal controller input |
| Upper left/right touch corners | L2 / R2 |
| Lower left/right touch corners | L3 / R3 |
| SELECT / START separately | Select / Start (Share / Options in DS4 mode) |
| Short SELECT + START | Wake display or toggle the in-game menu |
| Hold SELECT + START | Exit cleanly |
| In-game menu START | Resume input |
| In-game menu Triangle | End session and return to settings |
| Hold front center in HID, or bottom center control in DS4 | Toggle display state |

All four additional buttons can be individually assigned to the rear panel, front screen, both or neither. Rear is the default. In DS4 mode use the on-screen PS and click controls; the physical PS button remains reserved by the Vita system. Enable motion with L in DS4 settings before connecting. The status “DS4 Full” reflects extended report negotiation; it is not proof of game support. Physical rumble is unavailable.

![DS4 profile preview](docs/images/ds4.png)

*Simulated DS4 touch and color output.*

## Troubleshooting

| Symptom | Action |
| --- | --- |
| Installation error or interrupted download | Download the release VPK again, check SHA256SUMS and transfer the intact file. Install via VitaShell. |
| Windows lists Vita as a network device, nothing in joy.cpl | Do not connect PAN. Retry discovery from CroPad, confirm X when ready, check joy.cpl. |
| Reconnect fails | Keep the saved profile and Windows pairing, wait briefly and press X. Use Square for discovery if that fails. |
| Bluetooth queue overflows or inputs lag | Try the 250 or 125 Hz polling preset. Reduce wireless interference. |
| Profile changed | Windows may need to remove only the old Vita pairing and discover it again to refresh the HID descriptor. |
| Black display | Short SELECT + START wakes it. Try black-frame mode if display power-off affects touch. |
| Crash / previous session interrupted | Restart your Vita after a crash. On the interrupted session screen, hold **X for 2 seconds** to return to settings, then press START to connect. Your settings and saved PC are preserved. No file management is needed. |

Log path is `ux0:data/CroPad-1.6.0.log` (fallback `uma0:data/`). Settings are stored in `ux0:data/CroPad.cfg`; the saved host is in `CroPad.host`. **Do not share CroPad.host**: it contains the Bluetooth address of your paired computer. Review any log for private information before sharing. Submit issues with firmware, controller profile, symptom and sanitized diagnostic details.

## Automated builds

[![Build CroPad](https://github.com/Cropsii/CroPad/actions/workflows/build.yml/badge.svg)](https://github.com/Cropsii/CroPad/actions/workflows/build.yml)

Every push to main and pull request triggers a clean VitaSDK build and host tests. Download the VPK and checksums from the resulting [Actions artifact](https://github.com/Cropsii/CroPad/actions). A successful build from main also creates a GitHub release marked **Latest** for a new version, with the VPK and SHA256SUMS attached. Existing releases are kept unchanged. Set the next version in `src/version.h`, optionally add `docs/releases/vX.Y.Z.md` for release notes and push to main. No manual upload, commit of binaries or additional repository secret is needed.

## Building

Use VitaSDK with taiHEN stubs, GNU Make, Python 3 and a host C compiler with ASan/UBSan for tests.

```sh
export VITASDK=/path/to/vitasdk
export PATH="$VITASDK/bin:$PATH"
make
make test
```

The VPK is produced in the project root. Host tests simulate the driver, Bluetooth traffic and input; they do not prove on-device compatibility or latency. The VPK is compiled from source on GitHub Actions and normalized into the same ZIP packaging format as the owner-tested 1.4.1 repack. The new CI-built binary still requires on-device testing. The illustrations come from the framebuffer renderer in `tests/preview.c`. Run `sh tools/livearea.sh` with Pillow installed to regenerate both languages and the Vita shell artwork. The bitmap fonts are bundled. To rebuild them, run `python3 tools/font.py /path/to/inter/static` with `Inter-SemiBold.ttf` and `Inter-Bold.ttf` in that directory.

For technical details in Russian see [docs/technical-ru.md](docs/technical-ru.md).

## Credits and license

CroPad is distributed under GPL-3.0-or-later. See [LICENSE](LICENSE) and [NOTICE](NOTICE).

- [ironmanx75 / VitaPlay](https://github.com/ironmanx75/vitaplay-release) - Vita 3.65 Bluetooth transport research and GPL-3.0 code adaptation.
- [Phantom-StrangerX / PS-Vita-DS4BT](https://github.com/Phantom-StrangerX/PS-Vita-DS4BT) - MIT-licensed DS4 protocol and motion mapping. The retained notice credits kyokuheishin (vita-ns-controller) for portions of upstream code. See [upstream license](src/ds4/LICENSE) and [source identifiers](src/ds4/UPSTREAM).
- [Inter Project Authors](https://github.com/rsms/inter) - font bitmap, [SIL OFL 1.1](assets/OFL.txt).
- VitaSDK and taiHEN contributors - homebrew toolchain and runtime.

Independent homebrew. Sony, PlayStation and DualShock are trademarks of their respective owners.
