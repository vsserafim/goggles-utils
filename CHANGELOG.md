# Changelog

One version for Windows and Android, the one in the `VERSION` file. Versions 0.1.0 and 0.2.0, only
for Windows, came before this repository, and their installers are not here.

## 0.5.0 - 2026-12-27

VTX on AMD and Intel graphics cards, still experimental. The Android app is the same as in 0.3.0, with the new number.

**New**

- Windows, **experimental**: **VTX** on AMD and Intel graphics cards, through the H.264 encoder that the driver of the card offers to
  Windows. It was only tested with the one of the NVIDIA driver and with simulated goggles: if you have one of these cards,
  [tell us how it went](https://github.com/vsserafim/goggles-utils/issues). On NVIDIA cards, VTX goes on using NVENC, and only tries the other encoder if
  NVENC does not open.
- Windows: `--encoder nvidia` or `windows`, in the app and in `goggles-utils-cli send`, to choose the encoder of VTX.

**Changed**

- Windows: in the CSV of `goggles-utils-cli send --log`, the columns with the encoding times are now `prepare_ms`, `encoder_ms` and
  `fetch_ms`.

## 0.4.0 - 2026-12-26

VTX to the Goggles N3. The Android app is the same as in 0.3.0, with the new number.

**New**

- Windows: **VTX** sends to the **Goggles N3**, with Tinkerglass and the [PC Sim N3](https://github.com/vsserafim/tinkerglass-mod-pcsim-n3)
  mod, by the same author. It is a target of its own, **Goggles N3: Tinkerglass (PC Sim)**, or `--target tinkerglass-n3`, at 120
  frames per second and 30 Mb/s by default, or at 60. Its frames per second and bitrate are kept apart from those of the Goggles 3.

**Changed**

- Windows: the names in the **Target** list start with the goggles: **Goggles 3: Tinkerglass (PC Display)**,
  **Goggles N3: Tinkerglass (PC Sim)** and **Goggles 3: Visor (PC Sim)**. The saved target stays.

**Fixed**

- Windows: with PC Sim closed on the goggles, VTX said that they did not answer. Now it says what to open on them.

## 0.3.0 - 2026-12-25

The first version published here, and the first one with the Android app.

**New**

- The interface in English, Spanish, French, Italian, Polish and German, besides Portuguese, on Windows, in the installer, on the
  command line and on Android. On Windows, it follows the language of the system, and the box at the top right corner or
  `--lang` changes it.
- The commands and options of the command line, and the options of the app, have English names. The Portuguese ones still work.
- Android: **VTX**, the new name of PCSim VTX there too, sends to **Tinkerglass**, through its PC Display mod, or to **Visor**,
  through PC Sim, and **LiveView** comes from Tinkerglass, through its Screen Cast mod, or from DJI. It is
  still experimental, but it already worked with Tinkerglass on real goggles.
- **Licenses**, in Diagnostics on Windows and on the start screen on Android.
- Documentation in English, with pictures and the versions tested, a guide for contributors and automatic builds.

**Changed**

- The self-test is `--selftest`, and ends with `SELFTEST_OK` or `SELFTEST_FAILED`. The columns of the `send --log` file have
  English names.
- The diagnostics files are now `diagnostics.txt` and `diagnostics-previous.txt`, and no longer have window titles or the name of
  the user's folder.
- The installer is now `goggles-utils-<version>.exe`, without the word "instalador".
- Android: the touchpad service is only on while transmitting, because some banking apps do not open while it is on.

**Fixed**

- Windows 11: a line no longer crosses the text of the empty DVR list.
- Android: the steps shown while waiting for LiveView come in the order that works: cable, OTG, sharing.
- The installer now has all the license notices of FFmpeg, of what is inside it and of the NVIDIA headers.

## 0.2.0 - 2026-12-25

**New**

- **VTX**, the new name of PCSim VTX, sends to **Tinkerglass**, through its PC Display mod, or to **Visor**, through PC Sim.
- **LiveView** comes from **Tinkerglass**, through its Screen Cast mod, or from **DJI**, through the USB network.
- With Tinkerglass there is no network to set up, and LiveView and VTX work at the same time.
- **DVR**: a power limit for the NVIDIA card during the conversion, 250 W by default, so that a
  conversion with AI does not overload a UPS or a portable battery.

**Changed**

- Command line: `enviar --destino H:P` became `enviar --destino visor@H:P`, and `liveview --destino H:P` became
  `liveview --fonte dji@H:P`. In the app, `--destino H:P` became `--destino visor@H:P`, and `--destino-liveview H:P` became
  `--fonte-liveview dji@H:P`.

## 0.1.0 - 2026-12-24

The first version, for Windows: it joins Goggle 3 LiveView and pcsim-vtx in one app, and converts the recordings of the Visor
analog DVR, with the Enhanced, Enhanced with AI and Visor original images.
