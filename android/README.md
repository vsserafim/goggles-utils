# Goggles Utils for Android

**English** · [Português](README.pt-BR.md)

One app for the DJI Goggles 3 on the USB-C port of a phone or tablet, with no root and no DJI Fly:

| | What it does |
|---|---|
| **LiveView** | Shows and records on the device what the goggles show |
| **VTX** | Shows the screen of the device inside the goggles, and the device's own screen can go black and work as a touchpad |

**This app is experimental.** With Tinkerglass, it already worked on real goggles. LiveView from DJI and VTX to Visor worked there in two
earlier, separate apps, and in this one only against simulated goggles. [What has been tested](#what-has-been-tested) has the details,
and [an issue](https://github.com/vsserafim/goggles-utils/issues) telling how it went on your goggles is a great help.

**Never use VTX while flying**: it replaces the flight view in the goggles with your screen. Read
[Before you use it](../README.md#before-you-use-it) first.

## Requirements

- Android 10 or newer. The touchpad needs Android 14 or newer.
- DJI Goggles 3 and a USB-C cable that carries data. No other goggles were tested.
- For LiveView, [Tinkerglass](https://tinkerglass.org) with its **Screen Cast** mod, or nothing beyond DJI's own firmware.
- For VTX, Tinkerglass with its **PC Display** mod, or the Visor mod with **More > PC Sim** open.

The versions of Tinkerglass and of its mods are the same [as on Windows](../README.md#what-you-need): 0.5.0 or newer.

The layout follows the width of the window, so it also fits a tablet, in portrait, in
landscape or in split screen.

The interface follows the language of the device: English, Portuguese, Spanish, French, Italian, Polish or German. On Android 13 or
newer, you can choose another one just for this app, in the Android settings.

## Install

Download `goggles-utils-<version>.apk` from the [releases](https://github.com/vsserafim/goggles-utils/releases) and check that its
SHA-256 matches `SHA256SUMS.txt`. Then install it over adb, with USB or wireless debugging on. On Samsung devices, turn off Auto
Blocker first.

    adb install -r goggles-utils-<version>.apk

If you want the touchpad, one more command lets the app turn its accessibility service on and off by itself:

    adb shell pm grant --user 0 br.eti.serafim.gogglesutils android.permission.WRITE_SECURE_SETTINGS

It lasts until the app is uninstalled. Without it everything still works, but you turn the service on in the Accessibility settings
before each transmission with the touchpad.

From a file manager, Android may refuse it: Google Play Protect blocked one of the earlier apps that way. Over adb, it installed. An APK
that you [built](#building) is signed with another key: uninstall one before installing the other.

The first time, Android asks a few things. When you plug the goggles in, it asks whether to open the app: choose to **always** open it,
and from then on it reconnects without asking. When you transmit, it asks to allow the screen capture and, only for Visor, the VPN.

## Use

**The order matters.** Connect the goggles to the device with the cable first and then, with the cable in, turn on **OTG Wired
Connection** on them, in Settings > About. Close DJI Fly and any other app that uses the goggles, and also the Tinkerglass page in the
browser, if it is connected to them.

When you plug the goggles in, the app opens by itself on the last function you used, and Back leads to the start screen, with the
other one. **The cable serves one function at a time**: during a transmission, LiveView offers to stop it first. With a function
running, unplugging and plugging the cable in does not change the screen: it comes back by itself.

### LiveView

**With Tinkerglass**, Screen Cast opens by itself on the goggles, and there is nothing to turn on. If it is not installed, refuses
the connection or does not answer three times in a row, the app says why and goes on with the LiveView of DJI, below, until the cable
is unplugged. If whoever is wearing the goggles closes Screen Cast, the app stops and waits for you to tap **Connect**.

**Without Tinkerglass**, on the goggles, push the 5D button back and turn on **Share Liveview to Mobile Device via Wi-Fi**: the
video comes over the cable, but only with it on. With no drone linked, also turn on **Camera View Recording**, in Settings >
Camera > Advanced Camera Settings.

The video takes the whole screen, and a tap shows the controls. On a phone, the screen stays in landscape. On a tablet with Android 16
or newer, which does not let the app choose, it can also be in portrait, with the record button below the video. With no video, the
screen says what is missing. Leaving the screen ends the session and saves the recording, and coming back connects again.

**Record** makes an MP4 in Movies/Goggles Utils, in the gallery:

- One minute takes up to about 230 MB. Before 4 GB, the limit of Android's MP4 writer, one file ends and another begins, with no
  frame lost. That is about every 15 minutes.
- If the connection drops, the file is saved, and the recording goes on in another one if the video comes back within 30 seconds.
- It does not start with less than 500 MB free. If the free space falls to 200 MB, it stops by itself and is saved.
- A device that cannot encode as fast as the goggles send records fewer frames, and the app says how many are missing.

The goggles can also be the USB host, with OTG Wired Connection off, as with DJI Fly. The app speaks to them that way too, but this
side has not shown the video of real goggles yet.

### VTX

**Destination**, at the top, is where the screen goes: **Tinkerglass (PC Display)**, which is the default and opens by itself on the
goggles, or **Visor (PC Sim)**, for which you open **More > PC Sim** on them first. Then choose:

- **Transmit the screen**: allow the capture of the whole screen, and open what you want to see in the goggles.
- **Transmit with the screen black, as a touchpad**: the same, but the screen of the device goes dark, and touching it moves a
  cursor that only the goggles show.
- **Transmit the test video**: to find out whether a problem comes from the cable or from the screen capture. A white bar crosses the
  picture, with the frame number in the middle. The video is not in the repository, and only builds that have it show the button.

If you did not give the permission over adb, the touchpad button first takes you to the Accessibility settings. Turn on **Goggles
Utils: the black screen, as a touchpad** there, come back and tap the button again. If Android does not let you turn it on, open the
app info, the three dots and **Allow restricted settings**.

When Android asks what to capture for the touchpad, a single app or the whole screen, both work:

| | A single app | The whole screen |
|---|---|---|
| In the goggles | All the colors, but only that app | Everything, with fewer shades |
| On the device | Truly black | Almost black |

| Gesture | What it does |
|---|---|
| One finger | Moves the cursor. A tap clicks, and holding still for half a second is a long press |
| Two fingers | Scroll. A tap with both goes back |
| Three fingers | Show the screen of the device again. **Back to the touchpad**, in the app, darkens it once more |

The cursor hides after 5 seconds without a touch. Its color is in **Touchpad cursor color**, on the same screen.

During the transmission, the screen shows the rate and, with Tinkerglass, what the goggles say: the frames they showed, how long they
took to decode them, the delay from sending to the screen, and the frames lost.

Limits:

- **No sound**, and only 1080p at 60 fps and 20 Mb/s.
- **What an app protects from capture comes out black.** In one test, Netflix and Disney+ were black, and YouTube worked.
- **Locking the device ends the capture**, and the transmission stops. The screen stays on, dimmed, while the app transmits. Each
  start asks for the capture again.
- **Android allows one VPN at a time**, and the transmission to Visor uses one. To Tinkerglass, it does not.
- **Some banking apps do not open while the accessibility service of the touchpad is on.** The app turns it off when the transmission
  ends.

## Diagnostics

**Share diagnostics** copies the log of the two functions to Download/Goggles Utils and offers it to another app. It has the model of
the device and its Android version, and no serial numbers or Ethernet addresses. Until you tap that button, it stays in the private
storage of the app, up to about 1 MB. If the app crashes, it says so the next time it opens, and the log has the reason.

The same lines come out of `adb logcat -s GogglesUtils`. The goggles take the USB port of the device, so with them connected use
wireless debugging. The log is always in English:

| Line | What it says |
|---|---|
| `The goggles showed up on USB` or `showed up as the USB host` | Which side of the cable the device is on, and what the app opened |
| `interface 0 free` or `taken from the system driver` | Whether the Android kernel had taken the network of the goggles |
| `Tinkerglass link on interface …` | The app is talking to Tinkerglass, and by which of its two interfaces |
| `LiveView: Going on without Tinkerglass` | The line before says why. From there on, it is the LiveView of DJI |
| `LiveView: Screen Cast is open, and has sent no picture so far` | Screen Cast opened, but the goggles have no picture to give it |
| `LiveView: … pictures received, and … did not fit through USB` | The whole session of Screen Cast |
| `LiveView: The goggles confirmed the session and sent no video` | The network works. Sharing is probably off on the goggles |
| `LiveView: The video stopped arriving` | Two seconds without video. The app asked for it again |
| `LiveView: Reception: … incomplete units so far` | The rate, and the video lost before it got to the app. If it grows, the USB reading is slow |
| `LiveView: First image from <decoder>` | Which decoder opened the video, and how long it took |
| `LiveView: <decoder> took … pictures and showed no image` | That decoder did not work, and the app tries the next one |
| `LiveView: Video: … from the cable to the screen, … ms on average` | From the arrival of a frame over USB to its delivery to the screen |
| `LiveView: Goggles-….mp4: … images, … of them whole` | What is in the file, and how many points of it a player can jump to |
| `VTX: the goggles are ready, transmitting, … s after the drop` | The goggles accepted, and how long it took to come back |
| `VTX: bad second at … s` | A second with fewer than 57 frames, with its longest gap and largest frame, and what Tinkerglass measured on the goggles |
| `VTX: the goggles showed … frames and lost …` | The whole transmission, as told by PC Display |
| `VTX: Cable: …` or `VTX: PC Sim: …` | Why the transmission is not running, and on which of the two it stopped |
| `VTX: … CRITERION MET` | Ten minutes without a drop or a bad second, with an average of 59.4 fps or more |

## How it works

The code is in `src/main/kotlin/br/eti/serafim/gogglesutils/`, one folder for the cable, one for Tinkerglass and one for each
function. Outside them is what the functions share: the start screen (`HomeActivity.kt`), the licenses (`LicensesActivity.kt`),
the look (`Visual.kt`), the log (`DiagnosticLog.kt`) and the texts, which the screen shows translated and the log keeps in English
(`UiText.kt`). The comments are in English, and many names are still in Portuguese.

### The cable, for both functions

The goggles are the USB device `2CA3:0020`, and the app takes them over the Android USB API. There are two ways to talk to them:

- **The link of Tinkerglass**, two interfaces of class `FF/54/01`, equal to each other. The app takes the last one that is free.
- **The network of the goggles**, for Visor and for the LiveView of DJI: an RNDIS card, class `E0/01/03`. The common Android kernel does
  not have the driver for it, and an ordinary app cannot give an address to a network card either. So the app speaks RNDIS, ARP and IP
  by itself.

| `cable/` | What it has |
|---|---|
| `UsbGoggles.kt` | Android's USB: finding the goggles, opening them for one function at a time, and eight reads always queued |
| `UsbLinkPipe.kt` | The interfaces of the link of Tinkerglass |
| `UsbCablePipe.kt` | The interfaces of the network |
| `Rndis.kt` | RNDIS: Ethernet frames in and out |
| `NetworkLink.kt` | ARP and IP between `192.168.60.1`, the device, and `192.168.60.2`, the goggles |

Only one function opens the cable, and the other waits for it to close. `PlugInActivity.kt` is the activity that Android calls when the
goggles are plugged in, and it has no screen: during a transmission it just steps aside, and otherwise it opens the last function
used. Opened this way, the app already has the USB permission.

### Tinkerglass

| `tinkerglass/` | What it has |
|---|---|
| `LinkPipe.kt`, `Framing.kt`, `Proto.kt` | The frames of the link, the records of the mods, and the little of Protocol Buffers that they use |
| `Link.kt` | The conversation with Tinkerglass: the introduction, starting a mod on the goggles and opening a channel to it |
| `PcDisplay.kt`, `DisplayStats.kt` | VTX to PC Display, and what it says it showed |
| `ScreenCast.kt` | LiveView from Screen Cast |

It was written from the description of the protocols, without code from Tinkerglass, which is under the AGPL.
[`windows/tinkerglass.h`](../windows/tinkerglass.h), [`pcdisplay.h`](../windows/pcdisplay.h) and
[`screencast.h`](../windows/screencast.h) describe them, for the Windows app, which is the same on the wire.

### LiveView

| `liveview/` | What it has |
|---|---|
| `VideoSource.kt` | Which side of the cable the video comes from |
| `GogglesUdp.kt`, `LiveProtocol.kt`, `LiveSession.kt` | The UDP, from `192.168.60.1:12346` to `192.168.60.2:9003`, and the session, up to the complete H.264 units |
| `AndroidAccessoryPipe.kt`, `LogicLink.kt`, `Duml.kt`, `AccessorySession.kt` | The other side of the cable, with the goggles as the USB host: the tunnel, the messages, the registration and the video |
| `H264.kt`, `StreamOpening.kt`, `Preroll.kt` | The frames of the video, and where a decoder can start in a video with a single IDR |
| `H264Codecs.kt`, `H264Player.kt` | Which decoder to use, and the live picture |
| `Recompressor.kt`, `Recording.kt` | The same video with one whole frame per second, in an MP4 in the gallery |
| `ViewerSession.kt`, `ViewerStage.kt`, `ViewerActivity.kt`, `ViewerScreen.kt` | The connection, how far it got, and the screen |

**The recording compresses the video again.** The goggles send one whole frame, an IDR, when they start, and from then on refresh the
picture in strips. A file with the video as it came would be valid, but the only point where a player can enter it is the first frame,
which is also what the gallery would use as the cover. So a second decoder takes the frames straight to the encoder of the device, at
about 31 Mb/s for 1080p at 50 fps, and the live picture goes through none of this. To start a recording, or the picture on the screen,
in the middle of the video, the app keeps the IDR and the most recent frames.

### VTX

| `pcsim/` | What it has |
|---|---|
| `TransmissionService.kt` | The transmission, to either destination. For Visor, a local VPN that gives `192.168.60.1` to the device: the TCP is Android's own |
| `PcSim.kt`, `Transmitter.kt`, `TransmissionStats.kt` | The protocol, compatible with Visor's VisorSim, with the frames at a fixed pace, and the measurements |
| `LiveScreen.kt`, `FramePainter.kt` | The screen capture, scaled and centered in 1920 x 1080, drawn every 1/60 s |
| `ScreenEncoder.kt`, `H264.kt` | The encoder of the device: 20 Mb/s constant, no B-frames, High profile, BT.601 for Visor and BT.709 for Tinkerglass |
| `Touchpad.kt`, `FingerTracker.kt` | The black screen, and what the fingers do |
| `PcSimSettings.kt` | The destination and the color of the cursor |

- **The VPN** carries only `192.168.60.2`, and only for this app: no other traffic of the device goes through it. It stays up when the
  connection drops, while the cable, RNDIS and TCP start over. A send stuck for 2 s counts as a drop.
- **The pace**: a frame more than one period late restarts the clock, so a delay does not turn into a burst. Drawing, encoding and
  sending are on the same thread: with TCP stuck, it stops drawing.
- **The H.264**: for Visor, only the first frame of each connection is an IDR, and the next ones refresh the picture little by little,
  once a second. For Tinkerglass, there is an IDR per second, as on Windows. The app puts an AUD in every frame and the SPS and PPS in
  the IDR, and takes out the SEI and the filler.
- **The touchpad** is an accessibility service that does not ask to read the screen. The touches of the cursor go to the virtual
  display of the goggles, and Android takes them from there to the app: on the screen of the device, the black window would get them.
- **The service is only on during the transmission**, and turns itself off at the end. With the `WRITE_SECURE_SETTINGS` permission,
  the app adds itself to Android's list of enabled services, and leaves the services of other apps there.
- **When the whole screen is captured, Android sends the black window along**, and an ordinary app cannot take it out. So the window
  lets 1/12 of what is under it through, at the lowest brightness, and `FramePainter.kt` multiplies it back: 21 shades of each color are
  left, and it smooths the bands. The `TONS` constant, in `Touchpad.kt`, trades a darker device for more shades. Two other ways did
  not work, on Android 16: an accessibility overlay attached to the display, which the capture also takes, and a floating-point
  capture, which Android still composes in 8 bits.
- **Large frames go as they are.** When the picture changes a lot, a frame got to 562 KB in the tests, against an average of 42 KB,
  and makes a bad second. Limiting them would cost sharpness at each change of scene.

## Building

You need JDK 21 and the Android SDK, with platform 36 and build-tools 36.0.0. The SDK Manager of Android Studio installs both, and so
does `sdkmanager "platforms;android-36" "build-tools;36.0.0"`. Gradle downloads itself. It finds the SDK by the `ANDROID_HOME`
variable, or by a `local.properties` file in `android/`, with a line such as `sdk.dir=C:/Users/you/AppData/Local/Android/Sdk`.

    git clone https://github.com/vsserafim/goggles-utils
    cd goggles-utils/android
    ./gradlew testDebugUnitTest assembleDebug

On Windows, the last line is `.\gradlew.bat testDebugUnitTest assembleDebug`. The APK is
`build/outputs/apk/debug/goggles-utils-debug.apk`. It has not been built on macOS yet.

- **To install it**, `adb install -r build/outputs/apk/debug/goggles-utils-debug.apk`.
- **The debug APK** also has the [simulated goggles](#testing-without-the-goggles), and is signed with the debug key of your computer.
  Android does not install an APK over another signed with a different key: uninstall the old one first. The recordings stay.
- **The version** is in the [`VERSION`](../VERSION) file, at the root of the repository, shared with Windows.
- **The only library in the APK** is Kotlin's standard one, with the annotations it depends on. The tests on the JVM use JUnit.
- **The licenses** that the app shows under **Licenses** are `LICENSE` and `THIRD_PARTY_NOTICES.md`, from the root of the repository,
  and the texts in [`licenses/`](licenses). The build copies them into the APK.
- **The checksums** of all the dependencies of the build are in `gradle/verification-metadata.xml`. If you change a dependency, run
  `./gradlew --write-verification-metadata sha256 testDebugUnitTest assembleDebug assembleRelease` with `GRADLE_USER_HOME` pointing to
  an empty folder, and check the difference: with a full cache, Gradle leaves some of them out. The `aapt2` file is different on
  Linux, Windows and macOS, and Gradle only adds the one of your system. The script below adds the three.

### Signing with your own key

The release APK comes out unsigned. Create a key once, and keep it: only an APK signed with it updates the one you installed.
`zipalign` and `apksigner` are in the `build-tools/36.0.0` folder of the SDK:

    keytool -genkeypair -keystore my.keystore -alias goggles -keyalg RSA -keysize 4096 -validity 10000
    ./gradlew assembleRelease
    zipalign -f -p 4 build/outputs/apk/release/goggles-utils-release-unsigned.apk aligned.apk
    apksigner sign --ks my.keystore --out goggles-utils.apk aligned.apk

### The maintainer's script

`build.sh` makes the test video, and tests, builds and signs in a Docker container, from WSL. It is not for everyone: the Docker
image and the signing key are not in the repository, and the video needs a Windows ffmpeg with `h264_nvenc`. It says what is missing.

    bash android/build.sh                  # the tests and the signed APK
    bash android/build.sh --tests          # only the tests
    bash android/build.sh --debug          # the tests and the debug APK
    bash android/build.sh --verification   # the checksums of the dependencies, for the three systems

The APKs signed by the maintainer have the certificate with this SHA-256, which `apksigner verify --print-certs` shows:

    cc5832378814ba2e1ed89839ce2e737df61852325b96e3e8a8c3c9884ed64f4f

## Testing without the goggles

The commands are from the root of the repository, and need `python` and the `adb` of the SDK.

**On the USB of Android itself**, with any APK: `testing/usb_goggles/` makes the goggles inside the kernel of an emulator, with
RNDIS, LiveView, PC Sim and the link of Tinkerglass, and the app does not know that they are simulated. Without real goggles, it
is the only way to test the USB code, the plugging in and the switch between the two functions. It needs Go, an ffmpeg with x264
in the PATH, and an AVD with a `google_apis` image, which gives root, such as `system-images;android-37.0;google_apis;x86_64`.
Start the emulator with `emulator -avd <name> -writable-system -no-snapshot`, install the app on it and, in Git Bash:

    python testing/fake_liveview.py generate video.h264 --seconds 12
    bash testing/usb_goggles/emulator.sh prepare            # once per AVD: turns on USB in its Android, and restarts it
    bash testing/usb_goggles/emulator.sh plug video.h264    # plugs the cable in
    bash testing/usb_goggles/emulator.sh unplug             # unplugs it

These goggles have no Tinkerglass. To add it, leave `testing/fake_tinkerglass.py` running on the computer, and plug them in with its
address, as the emulator sees it:

    python testing/fake_tinkerglass.py --liveview video.h264 --fps 30 --output received.h264 --seconds 600
    TINKERGLASS=10.0.2.2:9170 bash testing/usb_goggles/emulator.sh plug

With no arguments, it lists the rest: turning sharing off on the goggles, seeing their log, and getting the video that PC Sim received.
It refuses a device that is not an emulator. Its USB carries one packet per millisecond, and is no good for measuring performance.

**Skipping the USB**, only with the debug APK. These commands are for PowerShell: Git Bash changes the `/sdcard` path.

- **LiveView**: `SimulatorActivity` is the same screen, with simulated goggles that send an H.264 file, such as the `video.h264` above. With
  `--ez accessory true`, they are the USB host:

      adb push video.h264 /sdcard/Android/data/br.eti.serafim.gogglesutils/files/stream.h264
      adb shell am start -n br.eti.serafim.gogglesutils/.liveview.SimulatorActivity

- **PC Sim**: `testing/fake_goggles.py` plays the goggles from RNDIS down, with the TCP and ARP of Linux, and `testing/pcsimtx.py` as the
  receiver. It runs as root, in WSL. Stopping and starting it is unplugging and plugging the cable. The second command goes in another
  terminal:

      wsl -u root -- python3 testing/fake_goggles.py
      adb shell am start -n br.eti.serafim.gogglesutils/.pcsim.PcSimActivity --es fake_goggles 10.0.2.2:9160

- **Tinkerglass**: with the same `fake_tinkerglass.py`, one command for LiveView and another for VTX. Its `--fault` option misbehaves on
  purpose:

      adb shell am start -n br.eti.serafim.gogglesutils/.liveview.SimulatorActivity --es fake_tinkerglass 10.0.2.2:9170
      adb shell am start -n br.eti.serafim.gogglesutils/.pcsim.PcSimActivity --es fake_tinkerglass 10.0.2.2:9170

The simulated goggles show that the app agrees with what is known of the goggles, and not how the real ones behave.

## What has been tested

### This app, on real goggles

On December 25, 2026, with Tinkerglass, on a tablet with Android 17, the author used it and everything worked. Nothing was measured, and
there are no notes of each step.

### This app, on the emulator

On Android 17, with the simulated goggles on USB. **With Tinkerglass**, on December 25, 2026, with the debug APK of the current code:

- **VTX**: the test video at 60 fps, with every frame shown and none lost, the screen, and the touchpad on the whole screen.
- **LiveView** at 30 fps, with a recording, which was decoded from start to end.
- **The cable** unplugged and plugged in during a transmission, which came back by itself, and the switch between the two functions, both
  ways, in less than a second.
- **What can go wrong**: the mod missing, another version of the protocol, a refusal, the mod closed on the goggles, silence, a drop, a
  mod that dies, a pause and no picture at all. The app says the reason or comes back by itself, and LiveView goes on with the one
  of DJI when Tinkerglass does not serve.

**With the network of the goggles**, with a signed APK that was never released, before the interface was translated. The USB code
changed after that, and with the current one only LiveView, with a recording, and the screen sent to PC Sim were seen again:

- **LiveView** at 30 and 50 fps, with no incomplete unit and no lost frame. With the cable unplugged during a recording, the file is
  saved, and when it is back the video and the recording come back by themselves, in another file. The four MP4 files were decoded
  from start to end. With sharing off, the screen says what to do, and the video comes back when it is turned on. With the goggles as
  the USB host, only through `SimulatorActivity`.
- **VTX to PC Sim**: the test video arrived the same, byte by byte. The screen, the touchpad on the whole screen, with a click of the
  cursor, and the touchpad on a single app were checked in the frames that arrived. With the cable unplugged and plugged in, the
  transmission comes back by itself, 5.6 and 6.7 s after the drop, including the time without the cable.
- **A tablet screen**: LiveView in portrait and in landscape, with a recording, and the touchpad on the whole
  screen, with a click in the right place.
- **Stopping and starting** the transmission, six times in a row. **Switching** between the functions, both ways, in about 1 s.
  **Plugging in** with each function active, with the VPN request on the screen, with the app closed, and on the first use.
- **Refusals**: a denied capture, a locked device and a crash of the app show up as a message.
- **The touchpad service** turns on with the transmission and off at its end, and leaves the service of another app on. It does not
  stay on after a crash, an update or a forced stop.

The emulator says nothing about performance: there, VTX stays between 12 and 60 fps, depending on the picture, and a recording at
50 fps loses more than a third of the frames, and says so.

The tests on the JVM pass on the current code. One of them checks that the seven languages have the same texts.

### The earlier apps, on real goggles, with a recent phone

- **LiveView**: 1920 x 1080 at 50 fps, no frame lost, 9 ms on average from the cable to the screen. The recording of that version was
  no good. The current one passed on the encoder of the same phone, with the same video: all the frames, in order. But the goggles
  were not connected.
- **VTX**: the test video met the 10-minute criterion. The live screen ran for 10 min 11 s without a drop, with an average of 59.72 fps
  and 15 seconds below 57 frames, and about 30 ms from the screen to the finished H.264.
- **The touchpad**, with a single app captured, and the cursor.

### Still missing, on real goggles

- The numbers: the frame rate, the delay, the frames lost and how long it goes on without a drop.
- LiveView from DJI and VTX to Visor, in this app: the USB code was redone.
- Whether Tinkerglass needs OTG Wired Connection to be on.
- What the recording costs the live picture, and one long enough to change files.
- The touchpad on the whole screen: how dark the device gets, and whether it keeps 60 fps.
- Whether OTG Wired Connection stays on with the cable unplugged.
- The goggles as the USB host.
