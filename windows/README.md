# Goggles Utils for Windows

**English** · [Português](README.pt-BR.md)

One window for the DJI Goggles 3 and your PC. VTX also sends to the Goggles N3:

| | What it does |
|---|---|
| **LiveView** | Shows and records on the PC what the goggles show |
| **VTX** | Sends a screen of the PC, or the window of a program, to the goggles |
| **DVR** | Converts the analog recordings of the Visor mod into regular videos. It does not need the goggles |

LiveView and VTX go over the USB cable and can run at the same time. The installer brings two programs: `goggles-utils.exe`,
the app, and `goggles-utils-cli.exe`, the command line, for scripts and measurements.

**Tested on real goggles:** LiveView from Tinkerglass and from DJI, VTX to Tinkerglass, on the Goggles 3 and on the Goggles N3,
and LiveView and VTX together through Tinkerglass. **Not yet:** VTX to Visor worked on real goggles in an earlier, separate app,
but in this one it has only run against simulated goggles. The DVR converted two recordings from a real Visor. The numbers and
their conditions are in [Measured results](#measured-results).

## Requirements

- Windows 10 version 2004 (build 19041) or newer, 64-bit (x64).
- For LiveView, DJI Goggles 3. For VTX, Goggles 3 or Goggles N3. No other goggles were tested.
- A USB-C cable that carries data.

What each function needs:

| Function | On the PC | On the goggles |
|---|---|---|
| LiveView from Tinkerglass | Nothing else | [Tinkerglass](https://tinkerglass.org) with its **Screen Cast** mod |
| LiveView from DJI | The [goggles USB network](#the-goggles-usb-network) set up | Nothing to install, but [three settings](#liveview) to turn on |
| VTX to Tinkerglass, Goggles 3 | An NVIDIA card, with driver 570 or newer, as the first graphics card of the PC: see [Limits](#limits). AMD and Intel cards are [experimental](#amd-and-intel-cards) | Tinkerglass with its **PC Display** mod |
| VTX to Tinkerglass, Goggles N3 | The same card, and the goggles USB network set up | Tinkerglass with the **[PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3)** mod open |
| VTX to Visor, Goggles 3 | The same card, and the goggles USB network set up | The Visor mod, with **More > PC Sim** open |
| DVR | For the enhanced images, a graphics card, of any brand | Nothing: the `VISR_…_UNPROCESSED.mp4` files are enough |

Of these, only VTX depends on the brand of the card.

LiveView from DJI does not work on the Goggles N3, because their menu does not have the option that it needs. LiveView from
Tinkerglass was not tested on them. PC Sim N3 was tested in version 0.1.2.

On the Goggles 3, Tinkerglass has to be 0.5.0 or newer, with Screen Cast 0.5.0 and PC Display 0.6.0 or newer: 0.4.0 speaks an
older protocol, and the app says so when it connects. On December 25, 2026, the Tinkerglass website still installs 0.4.0, and
0.5.0 only exists in development versions, such as the ones on [dev.tinkerglass.org](https://dev.tinkerglass.org) and in its
[command line](https://github.com/tinkerglass-org/tinkerglass#quick-start).

## Install

Download `goggles-utils-<version>.exe` from the [releases](https://github.com/vsserafim/goggles-utils/releases) and
run it. It installs for your user only, without administrator rights, in `%LOCALAPPDATA%\Programs\Goggles Utils`, with a
shortcut in the Start menu and, if you want, another on the desktop. The installer is not code-signed, and Windows may warn
about it: the [root README](../README.md#installing-on-windows) says how to check the file.

Installing over an older version, or uninstalling, first closes the app if it is open. A LiveView recording in progress is
saved. Uninstalling, in Windows Settings > Apps, removes some things and keeps others:

| Removed | Kept |
|---|---|
| The programs and the shortcuts | The recordings and the converted videos |
| The settings, in `HKCU\Software\Goggles Utils` | The address of the goggles USB network. To remove it, undo the network in the app before uninstalling |
| The logs, in `%LOCALAPPDATA%\Goggles Utils` | |
| The Goggles Utils power profile in the NVIDIA driver | |

To install from a script, without the wizard: `goggles-utils-<version>.exe /VERYSILENT /SUPPRESSMSGBOXES`.

## The window

The four pages are at the top: **LiveView**, **VTX**, **DVR** and **Diagnostics**, also with Ctrl+1 to Ctrl+4. Each tab says
what is running in it, such as "LiveView · recording" or "VTX · transmitting". Switching pages does not interrupt anything.

At the bottom of every page is the state of the goggles USB network, which only LiveView from DJI and VTX to PC Sim, on
Visor or on the Goggles N3, use:

| Color | Meaning |
|---|---|
| Green | Ready |
| Yellow | It needs setup, or Windows is still checking the address, or the goggles are on USB and Windows did not start their network |
| Red | Conflict: another adapter, or another device on the cable, already uses one of the two addresses, or someone set a different fixed address on the goggles adapter, which the app leaves alone |
| Gray | The goggles are not connected over USB |

The button next to it is **Set up the network** or **Undo the network**. Both ask for permission through Windows (UAC). You can
set it up with LiveView or VTX already waiting for the goggles. To undo it, first disconnect LiveView from DJI and stop VTX to
PC Sim.

**Closing the window** on the VTX page, or on any page while VTX transmits or the DVR converts, sends the app to the Windows
tray, next to the clock, and everything goes on. Click the icon to open the window again, or right-click it for **Open Goggles
Utils**, **Transmit** or **Stop transmitting**, and **Exit**. In any other case, closing the window closes the app.

The settings, the page and the position of the window are kept for the next time. Only one copy of the app runs: opening it
again brings the open one to the front.

### LiveView

LiveView is for watching and recording. Do not fly by it: the picture takes longer to reach the PC, and it can stop.

Before you connect, the page shows how to prepare the goggles, according to the **Source**. Both sources give the same H.264
video that the goggles make for the phone app, with the OSD.

- **Tinkerglass (Screen Cast)**, the default. Connect the goggles over USB and click **Connect**: Screen Cast opens on them by
  itself, and closes when you disconnect. If someone closes it on the goggles, LiveView disconnects.
- **DJI (USB network)**. On the goggles:
  1. In Settings > About, turn on **OTG Wired Connection**.
  2. Push the 5D button back and turn on **Share Liveview to Mobile Device via Wi-Fi**. The video comes over the cable, but
     only with it on.
  3. To see the screen without the drone, turn on **Camera View Recording**, in Settings > Camera > Advanced Camera Settings.

  If the network is ready and the goggles do not answer, unplug the cable and plug it back in.

Then:

- **Connect** waits for whatever is missing, the cable, the network or the video, and says what it is. With DJI, if only the
  network is missing, the app asks Windows for it once. If the video stops, the app asks for it again until it comes back or you
  disconnect.
- **Record** saves the video to an MP4 exactly as the goggles sent it, without recompressing, in `Videos\Goggles Utils`. If the
  video stops and comes back, the recording goes on in the same file. If the app crashes, what was already recorded still plays.
- **Full screen (F11)**: the button, F11 or a double click on the picture. Esc goes back.
- While there is video, the PC display does not turn off.

### VTX

> **Never use VTX while flying.** It replaces the view of the flight with the screen of your PC.

Choose a screen or a window from the list, look at the preview of the 1920 × 1080 frame, and click **Transmit**. A double click
on the list does the same. While it transmits, choosing another line changes what goes to the goggles without dropping the
connection.

| Option | Default | What it does |
|---|---|---|
| **Target** | Goggles 3: Tinkerglass (PC Display) | Which goggles to send to, and to which mod. With **Goggles 3: Tinkerglass (PC Display)**, PC Display opens on the goggles by itself, and leaving it there stops the transmission. With **Goggles N3: Tinkerglass (PC Sim)**, open Mods > PC Sim N3 > Open on the goggles, in the tinkerglass row of the menu, and set up the network. With **Goggles 3: Visor (PC Sim)**, open More > PC Sim on the goggles, set up the network and stop VisorSim, Visor's own program for the PC, if it is running |
| **Frames per second** | 100, or 120 on the Goggles N3 | 50, 60, 100 or 120. On the Goggles N3, 60 or 120 |
| **Bitrate (Mb/s)** | 24, or 30 on the Goggles N3 | From 10 to 50 |
| **Only the window contents, without the frame** | On | Sends the inside of the window, without the title bar and the borders |
| **Show the mouse pointer on the goggles** | On | Over the screen or the window, in its place and size |
| **Show the fps and the bitrate on the goggles** | Off | "100 fps" and "24 Mbps" in the top left corner, with the **Size** and the **Color** you choose |
| **Hide the taskbar while sending an entire screen** | On | Only while a screen is the source. The taskbar comes back when you stop, change to a window or exit. After a crash, it comes back the next time the app opens |
| **Graphics card at maximum performance** | As it is in the driver | Saves a power profile in the NVIDIA driver, only for Goggles Utils, that avoids [stutter](#vtx-1) |

The target, the frames per second, the bitrate and the power profile can only be changed while stopped. The rest can be changed
during the transmission.

#### AMD and Intel cards

**This is experimental**: it has not run on an AMD or Intel card yet, nor on real goggles. If you try it, [tell us how it
went](https://github.com/vsserafim/goggles-utils/issues), even if it worked, with the log of **Diagnostics > Copy the log**.

There is nothing to choose. If graphics card 0 is from NVIDIA, VTX uses NVENC, as always. If it is not, or if NVENC does not open,
VTX uses the H.264 encoder that the driver of the card offers to Windows, and the footer says that it is experimental. The driver
has to be the one from the manufacturer: the basic one of Windows has no encoder. On the N editions of Windows, the Media Feature
Pack has to be installed, in the optional features.

VTX refuses an encoder that would show the picture late, by holding more than four frames or by changing their order, and says so.

To try this path on an NVIDIA card, open the app with `--encoder windows`.

**The fit.** The source is always sent whole and never stretched. If it fits in 1920 × 1080, it goes pixel by pixel, in the
center, with black around it. If it is bigger, it is scaled down until it fits. It is never enlarged.

**Frames per second and bitrate go together.** Changing one adjusts the other, by this table:

| Frames per second | 50 | 60 | 100 | 120 |
|---|---|---|---|---|
| Recommended bitrate | 12 Mb/s | 16 Mb/s | 24 Mb/s | 30 Mb/s |

- **If you change the frames per second**, the bitrate becomes the recommended one. A higher bitrate that you had chosen yourself
  stays.
- **If you change the bitrate**, the frames per second become the most that it is enough for, up to 100. To send at a lower bitrate
  without losing frames per second, choose the frames per second first, and then the bitrate.
- **120** is only used if you choose it, because the refresh rate of the goggles screen was not measured. It stays while the
  bitrate is enough for it.
- **On the Goggles N3**, it is the other way around: 120 is the default, and a bitrate of 30 Mb/s or more leads to it. The app
  keeps the frames per second and the bitrate of these goggles apart from those of the Goggles 3.

**The status**, at the bottom of the page, is green while transmitting, yellow while looking for the goggles and red on an error.
Below it are the numbers, updated every second. "Source" is how many new pictures per second the screen or the window gave. With
Tinkerglass, there is also what the goggles say: the frames that reached the screen, how long they took and how many were lost.
PC Sim N3 also says how many frames it received and handed to the screen, and "Scanout" stays at "--", because it does not send that one.
If the goggles leave USB, the app waits for them to come back.

### DVR

Visor records the analog video as it arrives, one field per picture, with half the height, in files such as
`VISR_0001_UNPROCESSED.mp4`. The conversion puts the fields together and removes the interlacing. The result is an H.264 MP4 with
the date of the recording:

| | Enhanced and Visor original | Enhanced with AI |
|---|---|---|
| NTSC, 59.94 fps | 640 × 480 | 1280 × 960 |
| PAL, 50 fps | 640 × 576 | 1280 × 1152 |

Drag the recordings to the window, or use **Add recordings…**, and click **Convert**. They are converted one by one, and the
originals do not change. The videos go to `Videos\Goggles Utils`, or to the **Output folder** you choose, and never replace
another file: `VISR_0001.mp4`, then `VISR_0001 (2).mp4`. A double click on a finished line opens its video. Adding a recording
that is already in the list queues it again, to try other options.

| Option | Choices |
|---|---|
| **Image** | **Enhanced**, the default: completes each frame with the neighboring fields, following the motion, removes noise, and adds sharpness and contrast. **Enhanced with AI**: the same, at twice the size, through a neural network. It takes about four times as long, and needs a good graphics card. **Visor original**: only joins the fields and removes the interlacing, like the Visor converter |
| **Quality** | Lossless, High (the default), Balanced, Medium or Smallest. Lossless needs an NVIDIA card, and few players open the file |
| **Bitrate** | From 1 to 20 Mb/s, instead of the quality |
| **Maximum size** | From 10 to 500 MB. The video keeps the chosen quality if it fits, and otherwise gets the highest bitrate that does |
| **Power limit** | The most the NVIDIA card can draw during the conversion, 250 W by default, so that the PC does not overload a UPS or a portable battery. See [the measurements](#power-limit-of-the-dvr) |

If the graphics card cannot make the chosen image, the app makes the closest one it can and says so. **Stop** deletes the video
that was not finished. A recording without the field marks of Visor is also converted, but the order of the fields is a guess, and
the line says so.

### Diagnostics

A log of what happened in every function and in the network, with the time. **Copy the log** and **Open the folder** are for when
you ask for help, and **Licenses** opens the folder with the licenses of the app and of what it uses.

The log is in `%LOCALAPPDATA%\Goggles Utils\diagnostics.txt`, and the one from the previous run, next to it, in
`diagnostics-previous.txt`. It has the versions of the app and of Windows, the state of the network, the name of the program that
VTX sends, the paths of the recordings and the numbers of each function. Window titles are not written to it, and your personal
folder appears as `%USERPROFILE%`. Even so, read it before posting it. The log is in the language of the window: to get it in
English, open the app with `--lang en`.

## Language

The app and the command line are in English, Portuguese (Brazil), Spanish, French, Italian, Polish and German. They use, in this
order:

1. the language of `--lang`, only for that run: `goggles-utils.exe --lang de`;
2. the one chosen in the list at the top right corner of the window;
3. the first of the display languages of Windows that is available here;
4. English.

Changing the language in the window closes the app and opens it again, so the list only works with everything stopped. The
recordings waiting in the DVR list are kept. In a narrow
window, the list gives its place to the tabs.

**To fix or complete a translation**, edit the `.po` file of the language in [`translations/`](translations) with
[Poedit](https://poedit.net) or any text editor. What is missing appears in English. Then, with PowerShell 7:

    pwsh windows/translations.ps1            # checks every .po against the code, and lists what is missing
    pwsh windows/translations.ps1 -Update    # adds the new strings of the code, blank, and removes the ones that are gone

The placeholders, such as `%s` and `%d`, have to be the same as in the English text. If the order changes, number them:
`%2$s … %1$s`. The names of the menus of the goggles stay in English.

**To add a language**, add a line to `$linguas`, at the top of `translations.ps1`, run it with `-Update` and translate the new `.po`.
If the plural rule is not one of the existing ones, it goes in `language.h`. The installer has its own texts, in `[Languages]` and
`[CustomMessages]` of `installer.iss`.

## Command line

The commands and the options are in English. The older Portuguese ones still work.

The installer does not add the programs to the PATH. To use the commands below, open PowerShell in the folder of the programs, and
put `.\` before the name:

    cd "$env:LOCALAPPDATA\Programs\Goggles Utils"
    .\goggles-utils-cli.exe list

### The app

    goggles-utils.exe --source window:Liftoff --transmit
    goggles-utils.exe --source screen:0
    goggles-utils.exe --stop
    goggles-utils.exe --connect

| Option | What it does |
|---|---|
| `--source screen:N` | Chooses a screen. N starts at 0, as `goggles-utils-cli list` numbers them. The window shows it as "Screen N+1" |
| `--source window:TEXT` | Chooses the window that has the text in its title |
| `--source program:NAME.exe` | Chooses the window of the program |
| `--target tinkerglass`, `tinkerglass-n3` or `visor` | Where VTX sends: Goggles 3 with Tinkerglass, Goggles N3 with Tinkerglass, or Goggles 3 with Visor |
| `--encoder nvidia` or `windows` | Makes VTX use NVENC or the [encoder of Windows](#amd-and-intel-cards), until the app is closed. Without it, the app chooses by the card |
| `--transmit`, `--stop` | Starts and stops VTX |
| `--liveview-source tinkerglass` or `dji` | Where LiveView comes from |
| `--connect` | Connects LiveView |
| `--lang XX` | The language of this run: `en`, `pt-BR`, `es`, `fr`, `it`, `pl` or `de` |

If the app is already open, a second call passes the options on to it, except `--lang`. The source changes even during the
transmission. The target, the encoder and the LiveView source only change while stopped.

### goggles-utils-cli

| Command | What it does |
|---|---|
| `list` | The screens on graphics card 0 and the open windows |
| `liveview [options]` | Receives LiveView, until Ctrl+C |
| `send [options]` | VTX: sends a screen or a window, until Ctrl+C |
| `dvr RECORDING [OUTPUT] [options]` | Converts a recording. Without OUTPUT, the video goes next to it |
| `network [setup\|undo]` | Sets up or undoes the goggles USB network. With nothing after it, shows its state |
| `power [on\|off]` | Turns the power profile in the NVIDIA driver on or off. With nothing after it, shows its state |
| `--selftest` | Checks the program itself, without goggles or an NVIDIA card |
| `--version`, `--help` | The version, and every option of every command |

Some examples:

    goggles-utils-cli liveview --record flight.mp4
    goggles-utils-cli liveview --source dji --seconds 60 --output flight.h264
    goggles-utils-cli send                                     # monitor 0, 100 fps, 24 Mb/s, to Tinkerglass
    goggles-utils-cli send --window Liftoff --fps 60
    goggles-utils-cli send --target tinkerglass-n3             # to the Goggles N3, 120 fps, 30 Mb/s
    goggles-utils-cli send --target visor --pattern            # a moving bar, to see the pacing on the goggles
    goggles-utils-cli send --encoder windows                   # with the encoder of AMD and Intel cards
    goggles-utils-cli send --monitor 0 --seconds 30 --log times.csv --output sent.h264
    goggles-utils-cli dvr VISR_0001_UNPROCESSED.mp4
    goggles-utils-cli dvr VISR_0001_UNPROCESSED.mp4 flight.mp4 --image ai --max-size 10
    goggles-utils-cli dvr VISR_0001_UNPROCESSED.mp4 --marks    # only says what the file has

`send` tries again every second if the goggles are not ready, and reconnects by itself. The goggles take one transmitter at a
time, so stop VTX in the app before using it. The exit code is 2 for a wrong option, 1 for a failure and 0 for the rest.
`liveview` only gives 0 if video came and the files are whole, and `dvr`, if the video is whole. `send` stopped by Ctrl+C or by
`--seconds` gives 0 even if the goggles never answered.

## Testing without the goggles

The scripts in [`testing/`](../testing) play the part of the goggles, over the network of the PC itself. The ones below need Python 3.10
or newer. To generate or compare videos, they also need an ffmpeg with x264 and x265 in the PATH, such as the one from
`winget install Gyan.FFmpeg`.

[Build](#building) first. The commands are for PowerShell, from the root of the repository. In each test, start the script in one
terminal and the app in another.

**Exit the app before each test**, even the installed one: close the window and, if it goes to the tray, right-click its icon and
choose **Exit**. If a copy is open, the options go to it, and it ignores a new target while it transmits, and a new LiveView source
while it is connected.

VTX uses the graphics card here too. It sends the main screen, or the last source that you chose.

    # A video for LiveView, for the first and the last test
    python testing/fake_liveview.py generate video.h264 --seconds 12 --fps 30

    # Tinkerglass, with PC Display and Screen Cast at the same time. The script waits 30 seconds for the app
    python testing/fake_tinkerglass.py --port 9170 --output received.h264 --liveview video.h264 --fps 30 --seconds 30
    windows/build/goggles-utils.exe --target tinkerglass@127.0.0.1:9170 --transmit --liveview-source tinkerglass@127.0.0.1:9170 --connect

    # PC Sim, as Visor. For the one on the Goggles N3, use tinkerglass-n3. The script ends when the app stops transmitting
    python testing/pcsimtx.py receiver --port 19153 --output received.h264
    windows/build/goggles-utils.exe --target visor@127.0.0.1:19153 --transmit

    # LiveView from DJI
    python testing/fake_liveview.py send video.h264 --port 19003 --fps 30
    windows/build/goggles-utils.exe --liveview-source dji@127.0.0.1:19003 --connect

When you finish, delete the `.h264` files: `received.h264` has your screen. The app keeps the last
target, so choose yours again.

The command line takes the same addresses, in `send --target` and `liveview --source`. `fake_tinkerglass.py` serves one program at
a time: only the app does both at once, over the same connection. The scripts can also misbehave on purpose:
`fake_tinkerglass.py --fault` drops the USB, refuses the video or goes quiet, and `fake_liveview.py send` loses, repeats and
shuffles pieces. The header of each file lists the cases.

For the DVR, `fake_dvr.py` generates five recordings, in NTSC and in PAL, with the failures of the analog signal, and compares two
videos frame by frame. In the comparison below, `original.mp4` is the lossless video that you make from the same recording with the
original [dvr-decoder](https://github.com/Visor-Mods/dvr-decoder). Ours needs an NVIDIA card, because it is lossless too. The two
only match in every frame if they use the same version of ffmpeg: [the results](#dvr-2) say what changes.

    python testing/fake_dvr.py generate recordings
    windows/build/goggles-utils-cli.exe dvr recordings/VISR_0002_UNPROCESSED.mp4 ours.mp4 --image original --quality 0
    python testing/fake_dvr.py compare ours.mp4 original.mp4

And these need no goggles, no ffmpeg in the PATH and no NVIDIA card:

    windows/build/goggles-utils-cli.exe --selftest
    python testing/pcsimtx.py --selftest
    python testing/fake_liveview.py --selftest

The simulated goggles show that the app agrees with what is known of each protocol, and not how the real goggles behave.

## Building

You need PowerShell 7, the Visual Studio 2022 Build Tools with C++ and the Windows SDK and, only for the installer, Inno Setup 6.
You do not need an NVIDIA card to build or to run the self-test. These commands install all of that, and Git. They were not tested
on a clean machine:

    winget install Git.Git
    winget install Microsoft.PowerShell
    winget install JRSoftware.InnoSetup
    winget install Microsoft.VisualStudio.2022.BuildTools --override "--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 --add Microsoft.VisualStudio.Component.Windows11SDK.26100"

Microsoft licenses the Build Tools as a supplement to Visual Studio. Visual Studio Community is free for individuals and for
open-source projects. Then, in a new terminal:

    git clone https://github.com/vsserafim/goggles-utils
    cd goggles-utils
    pwsh windows/build.ps1                 # or, without the installer: pwsh windows/build.ps1 -NoInstaller

Everything goes to `windows/build/`: the two programs, with `ffmpeg/`, `ai/` and `licenses/` next to them, and the installer. The
script ends with the SHA-256 of each one. The version is in the [`VERSION`](../VERSION) file, shared with Android.

- **Versions in use**: Build Tools 17.14, MSVC 14.44 and Windows SDK 10.0.26100.
- **No other dependencies.** The code is C++17 and Win32, with the C++ runtime inside the programs (`/MT`). The NVIDIA libraries are
  the ones of the driver, loaded while running.
- **Reproducible programs.** The two programs come out the same, byte by byte, in any folder and from one build to the next, with
  the same versions of MSVC and of the Windows SDK. That is why the script uses `/Brepro` and the code has no anonymous namespaces,
  whose internal names MSVC derives from the path of the file. The installer is not reproducible, because Inno Setup writes the
  date in it.
- **`ffmpeg.exe` is not built here.** It is in [`ffmpeg/`](ffmpeg), with the [script](ffmpeg/build-windows-decoder-linux.sh) that
  builds it in a Linux container.

The comments in the code are in English, and many names are still in Portuguese. These are the main files:

| File | What it has |
|---|---|
| `window.cpp`, `theme.cpp`, `page_*.cpp` | The app: the window, the colors and controls, and each page |
| `cli.cpp` | The command line and the self-test |
| `liveview.h`, `video_view.h` | LiveView: the DJI protocol, the recording, and the picture in the window |
| `vtx.h`, `nvenc/` | VTX: capture, fit, pointer, NVENC, clock and power profile |
| `encoder.h`, `encoder_mf.h`, `h264.h` | What the encoders of VTX have in common, the one of Windows, and the H.264 headers |
| `tinkerglass.h`, `screencast.h`, `pcdisplay.h` | The USB connection with Tinkerglass, and its two mods |
| `output.h`, `visor.h` | What the VTX targets have in common, and PC Sim, on Visor and on the Goggles N3 |
| `usb_network.h` | The goggles USB network |
| `dvr_recording.h`, `dvr.h` | DVR: reading the recording and its marks, and the conversion |
| `dvr_gpu.h`, `dvr_ai.h`, their `.hlsl` files and `ai/` | The enhanced image, the neural network and its weights |
| `dvr_power.h` | The power limit of the conversion |
| `ffmpeg_process.h` | `ffmpeg.exe` as a separate process |
| `language.h`, `translations.ps1`, `translations/`, `text.h` | The translations and the text functions |
| `build.ps1`, `installer.iss` | The build and the installer |

## How it works

### LiveView

- **From Tinkerglass**, the app asks for Screen Cast to be opened on the goggles and gets a channel to it, over USB. Each record of
  the channel has one whole piece of the video, already in order. If it goes quiet for 5 seconds, the app opens it again. If Screen
  Cast refuses to start, or if someone closes it on the goggles, the app does not insist.
- **From DJI**, the app greets the goggles over UDP, from `192.168.60.1:12346` to `192.168.60.2:9003`, and they send the H.264 in
  small pieces, each with a 20-byte header. The app joins them into units, normally one picture each, accepts them out of order and
  repeated, acknowledges each unit when its last piece arrives, and drops the units that stay incomplete.
- **Decoding and recording** are two `ffmpeg.exe` processes. One returns the pictures, and the other only wraps the H.264 in an
  MP4. If the screen cannot keep up, the app drops pictures, and the recording stays whole.

### VTX

- **Capturing a screen** uses Desktop Duplication. If the screen did not change, the last picture is repeated. If the duplication
  drops, in a mode change or with a game in exclusive full screen, the app starts it again.
- **Capturing a window** uses Windows.Graphics.Capture, which works even with other windows on top and follows the size of the
  window. A minimized window repeats its last picture, and a closed one becomes black. Windows can draw a yellow border around the
  captured window. It appears only on the PC, and not on the goggles.
- **The pointer and the numbers** are drawn in a copy of the frame, by Direct2D. On a screen, the pointer comes separate from the
  picture, and goes through the same fit. One approximation: in the pointers that mix a color with the screen below, that color
  becomes a plain inversion.
- **Encoding** goes straight to NVENC, set for ultra-low latency: preset P1, constant bitrate with a buffer of one frame, a full
  picture every second and no B-frames. It is compatible with VisorSim, and the recommended bitrates, 0.24 Mb per frame, rounded up
  to the next option, follow the ratio that VisorSim uses at 100 fps. The colors go in BT.601 to PC Sim and in BT.709 to
  PC Display.
- **Without NVENC**, encoding goes through Media Foundation, to the hardware encoder that the driver of the card offers, with the
  same settings where it takes them. The video processor of the card converts the frame to NV12 first. Each frame is then put in the
  shape of the ones of NVENC, which is known to work on the goggles: the parameters before each full picture, with the same
  description of the colors and of the timing, and nothing but the slices. Before connecting, a few frames show how many the encoder
  holds inside, and which settings it refused goes to the log.
- **The clock** follows the monitor when its refresh rate is a multiple of the frames per second, and a high-resolution timer when
  it is not, or when the source is a window. Each frame leaves at the start of the next period, so that the encoding time does not
  become stutter on the goggles. This costs one period of latency, 10 ms at 100 fps.
- **The power profile** exists because, with little to do, the driver slows the card down, and encoding goes from about 1.3 ms to
  between 4 and 20 ms per frame, which shows as stutter. The profile sets "Power management mode" to "Prefer maximum performance",
  the same option of the NVIDIA control panel, only for the two Goggles Utils programs.
- **To Tinkerglass, on the Goggles 3**, the video goes over USB, without the network. Goggles with Tinkerglass have two equal USB
  interfaces, and each one serves a single program. The app takes the last one that is free and leaves the first to the
  Tinkerglass page in the browser, which can stay open. VTX and LiveView share the connection of the app. If USB cannot keep up,
  at most four frames wait, and the next ones are dropped until a full picture.
- **To Visor**, the video goes over TCP, to port 9153 of the goggles. The header of [`testing/pcsimtx.py`](../testing/pcsimtx.py)
  describes the protocol. The app also asks for the diagnostics that VisorSim shows, and displays them if the
  goggles send them. In the tests, Visor did not.
- **To the Goggles N3**, the protocol is the same, and the one who answers is the PC Sim N3 mod of Tinkerglass. It does send the
  diagnostics. DJI's specification says that the screen of these goggles is a 60 Hz one, and 50 and 100 do not divide evenly into
  60, so the app does not offer them. The 120 is there to lower the delay, because each picture is newer when the screen takes it.

### The goggles USB network

LiveView from DJI and VTX to PC Sim, on Visor or on the Goggles N3, use a network that the goggles create on the USB cable. They
are at `192.168.60.2` and do not hand out addresses, so the PC needs a fixed one: `192.168.60.1/30`, without a gateway. The `/30`
sends only four addresses through the cable. VisorSim uses `/24`, which also reaches the goggles but takes the whole
`192.168.60.x` range. The app shows that one as a network that needs setup.

The app finds the adapter by the USB device (`USB\VID_2CA3&PID_0020`), and not by its name. The only program that runs as
administrator is `netsh`, from Windows, with the command that the permission window shows:

    netsh interface ipv4 set address name=<index> source=static address=192.168.60.1 mask=255.255.255.252 gateway=none
    netsh interface ipv4 set address name=<index> source=dhcp

The first one sets up the network, and the second undoes it. DNS, gateway and firewall do not change. The address stays with the
adapter when you unplug the goggles. On another USB port, Windows may create another adapter, which has to be set up too.

### DVR

- **Reading.** Visor puts a mark in each picture, which says whether it is a top or a bottom field, its number, and whether it is a
  repeat, a black picture or the notice at the start. The app reads the marks from the MP4 and plans what goes in each period, so
  that top and bottom always alternate: the field as it came, shifted by half a line, inserted where one is missing, or black. The
  rules are those of [dvr-decoder](https://github.com/Visor-Mods/dvr-decoder), rewritten in C++.
- **Visor original** joins the fields in pairs, and ffmpeg removes the interlacing with `bwdif`.
- **Enhanced** runs on the graphics card, in Direct3D 11. The missing lines and the average that removes the noise come from the 10
  fields around each one, moved to where things are at that moment. The noise is measured in each region and range of brightness, so
  the cleaning is strong at night and light by day. Texture that the average erased, and that was not noise, is put back.
- **Enhanced with AI** passes the clean image through the `realesr-general-x4v3` network of
  [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN), with the DirectML of Windows. When it starts, it checks its own math on
  the card, and switches to a slower and more precise mode if needed.
- **Encoding** uses NVENC and, without it, the H.264 encoder of Windows. The four lossy qualities were chosen by measurement, to
  stay close to CRF 16, 20, 24 and 28 of the original tool, which uses x264.
- **The file** has `.partial` at the end of its name until it is complete, and is deleted if the conversion fails or stops.
- **The power limit** reads how much the NVIDIA card draws and slows the conversion down to stay within the limit. It also limits
  each of the two `ffmpeg.exe` processes to one eighth of the processor.

## Measured results

The times are from a PC with a high-end NVIDIA card. With another card, they change.

### On real goggles

The Tinkerglass tests used version 0.5.0-dev-965db8e0, with Screen Cast 0.6.1 and PC Display 0.7.0, on goggles with firmware
01.00.1600.

| Test | Result |
|---|---|
| LiveView, from Tinkerglass and from DJI | 1920 × 1080 at 30 pictures per second in both |
| LiveView from Tinkerglass for almost 7 minutes | 11,982 pictures, none lost |
| VTX to Tinkerglass, a Full HD screen at 100 fps, up to 50 Mb/s | 7,744 frames in two transmissions, none lost. Decoding took 2.7 ms, and 3.6 ms passed from sending to the screen of the goggles, with 95 % within 5 ms |
| LiveView and VTX together, through Tinkerglass | LiveView stayed at 30 pictures per second without losses, and VTX at 100 fps, with 4 to 6 ms from sending to the screen |
| Stopping VTX on the PC, and leaving PC Display on the goggles | Both work |
| VTX to the Goggles N3, a simulator at 120 fps, for 6 minutes at 30 Mb/s and 4 minutes at 50 Mb/s | 74,461 frames. The goggles reported about 120 received and handed to the screen per second, and no drops |
| VTX to the Goggles N3 at 60 fps, up to 50 Mb/s, for 11 minutes | 39,443 frames, and the goggles reported no drops |

The VTX times start when the frame leaves the PC. They do not include the capture, the encoding and the period of the clock. The
Screen Cast documentation mentions about 45 pictures per second without the drone and 50 with it, which was not seen here.

The Goggles N3 had firmware 01.00.0900. The test at 120 fps was made with version 0.4.0 and PC Sim N3 0.1.2. The one at 60 fps was
made with version 0.2.0, which had no target for them: it was sending as if to Visor, with the same protocol. The numbers are the
ones that the goggles count, and do not prove that every frame was seen. The delay was not measured on them. To the author, 120
was better than 60 to fly a simulator with.

The version of VTX that came before this app, pcsim-vtx 0.5.0, sent an entire screen to the PC Sim of real goggles at 100 fps, with
the pointer and the numbers.

### Only with simulated goggles

- VTX to Visor in this app.
- VTX through the encoder of Windows, and only with the one of the NVIDIA driver. With a test pattern, at 100 fps to Tinkerglass and
  at 120 fps to PC Sim, no frame was lost, and encoding took 1.5 to 1.6 ms on average, as with NVENC directly. With the same video,
  the quality was the same too, within 0.3 dB. AMD and Intel cards were not tested.
- Recording what comes from Screen Cast.
- Unplugging the cable during a transmission to Tinkerglass.
- LiveView at 60 pictures per second, recording, together with VTX at 100 fps.
- The integrity of LiveView: what `--output` saves is the same, byte by byte, as the video sent, even with pieces swapped and
  repeated and with the video stopping, and the MP4 has every frame that arrived.
- The Tinkerglass connection was also checked against its own programs, compiled for Linux and reached over TCP: `tinkerglass_link`
  0.5.0, `screencast_bridge` 0.5.0 and `pcdisplay_bridge` 0.7.0.

Drawing the pointer takes about 0.2 ms per frame, and the pointer with the numbers, about 0.3 ms.

### DVR

- **Real recordings**: two, from a Visor in NTSC, of 7 min 49 s and 6 min 36 s. The counts of the marks are the same as in the
  original tool, and half a minute of the Visor original image, lossless, is identical to its output.
- **Generated recordings**: with the same ffmpeg, 8.1, every frame is identical to the original tool, in NTSC and in PAL, with
  repeats, black pictures, jumps and no marks. With the 8.1.3 of the installer, a few lines of the first and last frames change,
  because `bwdif` itself changed.
- **Robustness**: 400 recordings damaged on purpose did not crash the reader, checked with AddressSanitizer.
- **Other graphics cards**: the enhanced images have not run on a card that is not from NVIDIA. On the software Direct3D of Windows,
  they give the same result.

| Image | One minute of recording takes | The 6 min 36 s recording, in High |
|---|---|---|
| Visor original | 4 to 8 s | 817 MB |
| Enhanced | About 14 s | 794 MB |
| Enhanced with AI | About 1 minute | About twice that |

These times are without a power limit. The default one, 250 W, doubles the time of Enhanced with AI.

### Power limit of the DVR

Measured on the card in Enhanced with AI, lossless: with the limit at 150, 200, 250 and 300 W, it drew 149, 199, 245 and 300 W on
average. The rest of the PC comes on top of that. With no limit, a high-end card can draw much more, enough for a UPS or a portable
battery to cut the power.

At 250 W, the conversion with AI takes twice as long as without a limit. The power climbs to the limit in about 10 s, and can pass
it by up to 5 % for a moment. The limit is for the average of one second, and not for the peaks of milliseconds. It covers only the
conversion: a game open at the same time adds to it. If the card does not say how much it draws, as with other brands, the
conversion runs at 60 fields per second, about the speed of the video itself. Visor original hardly uses the card, and only the
limit of the processor applies.

## Limits

- **VTX** only uses graphics card 0 of the PC, the one that `goggles-utils-cli list` shows. Screens connected to another card are not
  in the list. On a laptop with two cards, card 0 is normally the one of the processor, from Intel or AMD, and VTX uses the
  [experimental encoder](#amd-and-intel-cards) even if the other one is from NVIDIA.
- **VTX of a window** needs the whole window on the screen. Windows does not draw the part that is past the edge of the screen, and
  the goggles may show leftovers of other windows there.
- **VTX to Tinkerglass** only sends 2D H.264: no H.265, 3D or head tracking.
- **Screen Cast** only gives LiveView over USB. Its camera image without the OSD and its Wi-Fi mode are not used.
- **A 60 fps video sent at 100 fps** never matches frame by frame. What matches 100 is content at 25, 50 or 100 fps, such as a game
  limited to 100.
- **DVR**: no PAL recording from a real Visor has been converted yet, only generated ones. The other modes of the original tool and
  its HEVC output are not here.

## Third-party code

[`THIRD_PARTY_NOTICES.md`](../THIRD_PARTY_NOTICES.md) has the authors, the licenses and where each thing is. In short:

- LiveView derives from [Goggle 3 LiveView](https://github.com/knpuma/goggle-3-liveview), as it was under the MIT License.
- The reading and the plan of the DVR are a rewrite of [dvr-decoder](https://github.com/Visor-Mods/dvr-decoder), MIT.
- The weights of the neural network are from [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN), BSD 3-Clause, converted by
  [`ai/export.py`](ai/export.py).
- The motion search of the enhanced image follows equations and parameters of [OpenCV](https://opencv.org), BSD 3-Clause.
- `ffmpeg.exe` is [FFmpeg](https://ffmpeg.org) 8.1.3, LGPL 2.1 or later, as a separate program that you can replace.
- [`nvenc/nvEncodeAPI.h`](nvenc/nvEncodeAPI.h) and the NVAPI structures in `vtx.h` are from NVIDIA, MIT.
- The Tinkerglass and Visor protocols were implemented here, without code from those projects.
