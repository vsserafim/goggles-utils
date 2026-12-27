<div align="center">

<img src="docs/images/icon.png" width="96" alt="">

# Goggles Utils

[![Windows](https://github.com/vsserafim/goggles-utils/actions/workflows/windows.yml/badge.svg)](https://github.com/vsserafim/goggles-utils/actions/workflows/windows.yml) [![Android](https://github.com/vsserafim/goggles-utils/actions/workflows/android.yml/badge.svg)](https://github.com/vsserafim/goggles-utils/actions/workflows/android.yml) [![MIT](https://img.shields.io/badge/license-MIT-blue)](LICENSE)

**English** · [Português](README.pt-BR.md) · [Español](README.es.md) · [Français](README.fr.md) · [Italiano](README.it.md) · [Polski](README.pl.md) · [Deutsch](README.de.md)

</div>

**Goggles Utils** is a free, open source app that connects the DJI Goggles 3 to your PC with just the USB-C cable. It puts the screen of your PC inside the goggles, shows and records on the PC what the goggles show, and turns analog DVR recordings into good-looking videos. It works with **Tinkerglass** and **Visor**, and LiveView also works with DJI's original firmware. On the **Goggles N3**, VTX works too, with Tinkerglass and [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3), a mod by the same author.

<p align="center"><img src="docs/images/vtx.png" width="820" alt="VTX"><br><sub>VTX on Windows. The pictures on this page use simulated goggles and a drawn flight.</sub></p>

## Features

### VTX: your PC inside the goggles

- **What to send:** a whole screen or the window of a program, with a preview of how it looks on the goggles.
- **Change on the fly:** pick another screen or window without dropping the transmission.
- **Frame rate:** 50, 60, 100 or 120 fps, in 1080p. On the Goggles N3, 60 or 120.
- **Bitrate:** from 10 to 50 Mb/s. The app suggests the right one for the frame rate.
- **Mouse pointer:** shown on the goggles, or not.
- **Taskbar:** hidden by itself while a whole screen is being sent, if you want.
- **Only the window contents:** without the title bar and the borders.
- **Fps and bitrate on the goggles:** in the corner of the picture, with the size and the color you choose.
- **No distortion:** a screen of any size fits the goggles without being stretched.
- **Live numbers:** with Tinkerglass, the frames that reached the goggles, the ones lost and the delay.
- **Maximum performance:** a power profile for the NVIDIA card, only for this app, to avoid stutter.
- **Target:** on the Goggles 3, Tinkerglass (PC Display) or Visor (PC Sim). On the Goggles N3, Tinkerglass (PC Sim N3).

### LiveView: the goggles on your PC

- **Full picture:** everything the goggles show, with the OSD, in 1080p.
- **Full screen:** with F11 or a double click.
- **Recording:** to MP4, exactly as the goggles sent it, without recompressing. If the video stops and comes back, the recording goes on in the same file.
- **Source:** Tinkerglass, with nothing to set up, or DJI's original firmware, over the USB network of the goggles.
- **Automatic reconnection** if the video stops.

### DVR: analog recordings with a good picture

- **Three images:** Enhanced, with less noise and more sharpness; Enhanced with AI, at twice the size; or Visor original.
- **NTSC and PAL:** full-height video, without interlacing, at 59.94 or 50 fps.
- **File size:** by quality, up to lossless, by bitrate, or by a maximum size, from 10 to 500 MB.
- **A whole list at once:** drag the `VISR_…_UNPROCESSED.mp4` files to the window. The originals never change.
- **Power limit** for the graphics card, so that the conversion does not overload a UPS or a portable battery.

### The app

- **All together:** LiveView, VTX and DVR work at the same time, in one window.
- **In the tray:** with the window closed, it goes on transmitting and converting.
- **7 languages:** English, Portuguese, Spanish, French, Italian, Polish and German.
- **Command line,** for scripts.
- **No account, no ads and no telemetry.**
- **Android, experimental:** LiveView and VTX on a phone or tablet, with no root. The screen of the device can go black and work as a touchpad. See the [Android guide](android/README.md).

### More images

| LiveView | DVR |
|---|---|
| <img src="docs/images/liveview.jpg" alt="LiveView"> | <img src="docs/images/dvr.png" alt="DVR"> |

<p align="center"><img src="docs/images/android-home.png" width="220" alt="Android"> <img src="docs/images/android-vtx.png" width="220" alt="VTX, Android"></p>

## Tested versions

| On the goggles | Version | What was tested |
|---|---|---|
| DJI firmware, Goggles 3 | 01.00.1600 | The one Tinkerglass supports |
| **Tinkerglass** | 0.5.0-dev-965db8e0 | Everything in the next three lines, on December 25, 2026, on Windows 10 |
| Screen Cast | 0.6.1 | LiveView in 1080p at 30 fps for almost 7 minutes, with no frame lost |
| PC Display | 0.7.0 | VTX in 1080p at 100 fps: 7,744 frames, none lost, 3.6 ms from sending to the screen |
| Both at once | – | About a minute, with no loss |
| DJI source, with no mod taking part | – | LiveView in 1080p at 30 fps |
| **Visor**, PC Sim | Number not noted, tested on December 7, 2026 | VTX at 100 fps, but with pcsim-vtx, the app that came before this one. Goggles Utils itself has only sent to a simulated PC Sim |
| **Visor**, analog DVR | – | Two whole NTSC recordings converted |
| **Goggles N3**, PC Sim N3 | 0.1.2, on DJI firmware 01.00.0900 | VTX in 1080p at 120 fps, on December 26 and 27, 2026: 74,461 frames in 10 minutes, and the goggles reported no drops |

These are the author's own goggles. On Windows 11, everything passed with simulated goggles. The Android app worked with Tinkerglass on these goggles, on a tablet with Android 17, but nothing was measured. If you try something that is not here, [tell us how it went](https://github.com/vsserafim/goggles-utils/issues). The [Windows guide](windows/README.md#measured-results) has all the numbers.

## Do you use Visor?

Goggles Utils was first written for the Visor mod, because that was what I used. I have since moved to Tinkerglass, so **I no longer test with Visor**. VTX to PC Sim and the DVR conversion are still here, and I do not plan to remove them, but a new version of Visor may break them without me noticing.

**If you use Visor and want to help keep Goggles Utils compatible with its next versions, you are very welcome.** Testing a new version and saying what happened already helps a lot. To begin, [open an issue](https://github.com/vsserafim/goggles-utils/issues) or read [CONTRIBUTING.md](CONTRIBUTING.md).

## Do you have an AMD or Intel card?

VTX can now use them too, but this is **experimental, and needs people to test it**. I have no AMD or Intel card. I could only test the same path with the encoder that the NVIDIA driver offers to Windows, sending to simulated goggles, and there it worked as well as the usual one. On an AMD or Intel card, and on real goggles, nobody has tried it yet.

**If you have one of these cards, please try VTX and [open an issue](https://github.com/vsserafim/goggles-utils/issues) saying how it went**, even if everything worked. Say which card, driver and goggles you used, at how many frames per second, and whether the picture was smooth, with the right colors and without delay. In **Diagnostics**, **Copy the log** has the encoder and its times: read it before posting, because issues are public. Test on the ground, never while flying.

There is nothing to choose: the app sees which card it is. LiveView works with any card, and so does the DVR, except for its lossless quality.

## Before you use it

Goggles Utils is an independent, unofficial project. It is not made, approved or endorsed by DJI.

- **Never use VTX while flying.** It replaces the flight view in the goggles with your screen. It is for the ground, with a
  simulator, for example.
- **Do not fly by the LiveView window.** It is for people watching and for recording, and it can lag, freeze or drop. The
  goggles are the pilot's display.
- Connect the cable and set everything up before takeoff. Flying with goggles does not replace visual line of sight: follow
  the rules of the place where you fly.
- **Use it at your own risk**, on goggles that are yours. Goggles Utils installs nothing on them. Tinkerglass and Visor, which
  some functions need, do modify them: that may void the warranty, and [DJI's terms](https://www.dji.com/terms) may allow DJI to
  take action against your account. The software comes with no warranty.

## What you need

A USB-C cable that carries data, and:

| Function | On the goggles | On the PC |
|---|---|---|
| LiveView | [Tinkerglass](https://tinkerglass.org) with its **Screen Cast** mod, or nothing beyond DJI's own firmware | Windows 10 2004 or newer, 64-bit |
| VTX | Tinkerglass with its **PC Display** mod, or Visor with **PC Sim**. On the Goggles N3, Tinkerglass with the **[PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3)** mod | Windows 10 2004 or newer, 64-bit, and an NVIDIA card as the main graphics card, with driver 570 or newer. AMD and Intel cards are [experimental](#do-you-have-an-amd-or-intel-card) |
| DVR | Nothing: it works on files from the memory card | Windows 10 2004 or newer, 64-bit. The enhanced images use the graphics card |

Tinkerglass has to be **0.5.0 or newer**, with Screen Cast 0.5.0 and PC Display 0.6.0 or newer. On December 25, 2026, its website
still installs 0.4.0, which does not work with Goggles Utils, and 0.5.0 only exists in development versions, such as the ones on
[dev.tinkerglass.org](https://dev.tinkerglass.org) and in its [command line](https://github.com/tinkerglass-org/tinkerglass#quick-start).
LiveView from DJI and VTX to Visor do not need Tinkerglass.

On the **Goggles N3**, only VTX was tested, from Windows, with PC Sim N3 0.1.2. LiveView from DJI does not work on them: their
menu does not have the option that it needs.

The Android app needs Android 10 or newer, and no root.

## Installing on Windows

1. Download `goggles-utils-<version>.exe` from the
   [Releases](https://github.com/vsserafim/goggles-utils/releases) page and open it. It does not ask for administrator rights.
2. The installer is not code-signed yet, so Windows may show "Windows protected your PC". Check that the file came from the
   Releases page and that its SHA-256 matches `SHA256SUMS.txt` (`Get-FileHash <file>` in PowerShell), then choose **More info**
   and **Run anyway**. With Smart App Control on, Windows 11 may block it, and has no way to allow a single app.

The app opens in the language of Windows. The box at the top right corner changes it.

The Android app is `goggles-utils-<version>.apk`, on the same page. The [Android guide](android/README.md#install) says how to
install it.

This software uses code of [FFmpeg](https://ffmpeg.org), licensed under the
[LGPLv2.1 or later](windows/ffmpeg/COPYING.LGPLv2.1), as a separate program. The FFmpeg source goes with each release.

## First steps

**With Tinkerglass on the Goggles 3**, connect the goggles and wait for them to finish starting. On Windows, click **Connect** in LiveView or
**Transmit** in VTX. On Android, turn on **OTG Wired Connection** on the goggles, in Settings > About, and open **LiveView**
or **VTX**. Screen Cast and PC Display open by themselves, and there is no network to set up.

**With the Goggles N3**, for VTX on Windows:

1. Install the [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3) mod, connect the cable and wait for the goggles to finish
   starting.
2. On the goggles, in the **tinkerglass** row of the menu, open **Mods > PC Sim N3 > Open**.
3. In VTX, choose **Goggles N3: Tinkerglass (PC Sim)** as the target. The first time, click **Set up the network** and accept the
   administrator prompt. Then click **Transmit**. The Back button of the goggles closes PC Sim N3.

**Without Tinkerglass**, on the Goggles 3:

1. Connect the cable and, on the goggles, turn on **OTG Wired Connection**, in Settings > About.
2. On Windows, the first time, click **Set up the network** and accept the administrator prompt.
3. For LiveView, on the goggles, push the 5D button back and turn on **Share Liveview to Mobile Device via Wi-Fi**: the video
   comes over the cable, but only with it on. With no drone linked, also turn on **Camera View Recording**, in Settings >
   Camera > Advanced Camera Settings. Then, on Windows, choose **DJI (USB network)** as the source and click **Connect**. On
   Android, open **LiveView**.
4. For VTX, open **More > PC Sim** on the goggles, with VisorSim closed on the PC. Then, on Windows, choose
   **Goggles 3: Visor (PC Sim)** as the target and click **Transmit**. On Android, open **VTX** and change **Destination** to
   **Visor (PC Sim)**.

**For the DVR**, drag the files from the memory card into the window and click **Convert**. The originals are not changed.

The guides have the rest: **[Windows](windows/README.md)** and **[Android](android/README.md)**.

## Privacy

There are no accounts, ads or telemetry, and it does not look for updates. Goggles Utils talks only to the goggles, over USB,
unless you type another address for testing. Recordings, settings and the diagnostics log stay on your device until you share
them. On Android, the VPN is local and carries only the traffic between the app and the goggles, and the accessibility service
of the touchpad cannot read the screen.

## Helping

Reports, translations and code are welcome, in English or Portuguese: see [CONTRIBUTING.md](CONTRIBUTING.md). What changed in
each version is in [CHANGELOG.md](CHANGELOG.md), and security problems go through [SECURITY.md](SECURITY.md).

| Folder | What is in it |
|---|---|
| `windows/` | The app and the command line, in C++, with the build script, the installer and the translations |
| `android/` | The app, in Kotlin |
| `testing/` | Simulated goggles, to test without the real ones, in Python and Go, and a generator of DVR recordings |
| `docs/` | The images of these pages |

In the code, the comments are in English. Many names are still in Portuguese, the language of the author.

## Where it came from

LiveView started as a modified copy of [knpuma/goggle-3-liveview](https://github.com/knpuma/goggle-3-liveview), from when it was
under the MIT License. VTX started as a separate app, pcsim-vtx, by the author of this one. The DVR conversion is a C++ rewrite
of [Visor-Mods/dvr-decoder](https://github.com/Visor-Mods/dvr-decoder), and the Enhanced and Enhanced with AI images were added
here. Thanks to their authors, to the [Tinkerglass](https://github.com/tinkerglass-org) project, which documents its protocols, and to
[third-eye](https://github.com/wllm-rbnt/third-eye).

## License

[MIT](LICENSE). What comes from other people, with the licenses, is in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), which
also has notes on codec patents.

This work has not been authorized, sponsored, or otherwise approved by DJI, and it is not affiliated with or endorsed by DJI,
Visor, the Tinkerglass project or NVIDIA. DJI and DJI product names are trademarks of SZ DJI Technology Co., Ltd. NVIDIA is a
trademark and/or registered trademark of NVIDIA Corporation in the U.S. and other countries. All other names belong to their
respective owners, and are used only to say what this software works with.
