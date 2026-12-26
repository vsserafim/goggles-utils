#!/usr/bin/env bash
# Plugs the simulated goggles into the USB of an Android emulator, and unplugs them. In Git Bash, from any folder, with
# Go and the adb of the SDK; how to set up the emulator is in android/README.md, under "Testing without the goggles".
#
#   bash testing/usb_goggles/emulator.sh prepare             # once per AVD: turns on USB in its Android, and restarts it
#   bash testing/usb_goggles/emulator.sh plug [video.h264]   # plugs the cable in; the video is kept for the next times
#   bash testing/usb_goggles/emulator.sh unplug              # unplugs the cable
#   bash testing/usb_goggles/emulator.sh share off           # turns LiveView off on the goggles, with the cable in; on turns it back on
#   bash testing/usb_goggles/emulator.sh log                 # what the goggles saw
#   bash testing/usb_goggles/emulator.sh received a.h264     # gets the last video that their PC Sim received
#
# In the environment: EMULATOR, the one in adb (emulator-5554); FPS, pictures per second (30); MIDSTREAM=1, so that the
# video does not restart from the IDR in every session; and TINKERGLASS=10.0.2.2:9170, so that the goggles also have the
# link of Tinkerglass, with testing/fake_tinkerglass.py, on this computer, behind it.
set -euo pipefail
export MSYS_NO_PATHCONV=1

AQUI="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
EMULATOR="${EMULATOR:-emulator-5554}"
PASTA=/data/local/tmp/usb_goggles
ADB="$(command -v adb || echo "${LOCALAPPDATA:-}/Android/Sdk/platform-tools/adb.exe")"

# What is done here changes the system of the device: only on an emulator, and only on the one asked for.
[[ "$EMULATOR" == emulator-* ]] || { echo "EMULATOR has to be an emulator-N, and not $EMULATOR" >&2; exit 2; }
adb() { "$ADB" -s "$EMULATOR" "$@"; }
do_windows() { cygpath -w "$1" 2>/dev/null || echo "$1"; }

esperar() {
  local i
  for i in $(seq 60); do
    [ "$(adb shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" = 1 ] && return
    sleep 3
  done
  echo "$EMULATOR did not start" >&2; exit 1
}
# The old Android still answers for a while after being told to restart: what tells the new one apart is its number.
reiniciar() {
  local antes agora i
  antes="$(adb shell cat /proc/sys/kernel/random/boot_id)"
  adb reboot
  for i in $(seq 60); do
    sleep 3
    agora="$(adb shell cat /proc/sys/kernel/random/boot_id 2>/dev/null || true)"
    [ -z "$agora" ] || [ "$agora" = "$antes" ] || { esperar; return; }
  done
  echo "$EMULATOR did not come back" >&2; exit 1
}
como_root() {
  adb root >/dev/null; sleep 1; adb wait-for-device
  [ "$(adb shell id -u | tr -d '\r')" = 0 ] || { echo "$EMULATOR does not give root: use a google_apis image, without the Play Store" >&2; exit 1; }
}

case "${1:-}" in
  prepare)
    esperar; como_root
    adb remount || { echo "/vendor did not open for writing: start the emulator with -writable-system" >&2; exit 1; }
    reiniciar; como_root; adb remount >/dev/null
    # Without this, the Android of the emulator does not start the USB service, and there is no UsbManager.
    adb shell "cat > /vendor/etc/permissions/usb_goggles.xml; chmod 644 /vendor/etc/permissions/usb_goggles.xml" <<'XML'
<permissions><feature name="android.hardware.usb.host" /><feature name="android.hardware.usb.accessory" /></permissions>
XML
    adb shell 'setprop sys.boot_completed 0; stop; start'; esperar
    adb shell 'pm list features' | grep usb.host ;;

  plug)
    esperar; como_root
    [ "$(adb shell 'pgrep -x usb_goggles || true')" = "" ] || { echo "the cable is already plugged in" >&2; exit 1; }
    EXE="$(mktemp -d)/usb_goggles"
    trap 'rm -rf "$(dirname "$EXE")"' EXIT
    (cd "$AQUI" && GOOS=linux GOARCH="$(adb shell uname -m | tr -d '\r' | sed 's/x86_64/amd64/; s/aarch64/arm64/')" \
      CGO_ENABLED=0 go build -o "$(do_windows "$EXE")" .)
    adb shell "mkdir -p $PASTA; rm -f $PASTA/share $PASTA/carry.txt"
    adb push "$(do_windows "$EXE")" $PASTA/usb_goggles >/dev/null
    [ -z "${2:-}" ] || adb push "$(do_windows "$2")" $PASTA/video.h264 >/dev/null
    # The USB device is in the kernel of the emulator: configfs describes it, FunctionFS hands it to the program, and
    # dummy_udc connects it to Android itself, in place of the one of adb, which here goes over the network.
    adb shell "FPS=${FPS:-30} MIDSTREAM=${MIDSTREAM:-} TINKERGLASS=${TINKERGLASS:-} sh -s" <<SH
set -e
G=/config/usb_gadget/oculos
mkdir -p \$G; cd \$G
echo 0x2ca3 > idVendor; echo 0x0020 > idProduct; echo 0x0200 > bcdUSB
mkdir -p strings/0x409 configs/c.1/strings/0x409 functions/ffs.oculos
echo DJI > strings/0x409/manufacturer; echo 'DJI Goggles 3' > strings/0x409/product; echo 0123456789 > strings/0x409/serialnumber
echo rndis > configs/c.1/strings/0x409/configuration
[ -e configs/c.1/ffs.oculos ] || ln -s \$G/functions/ffs.oculos configs/c.1/
mkdir -p /dev/usb-ffs/oculos; mount -t functionfs oculos /dev/usb-ffs/oculos
cd $PASTA; chmod 755 usb_goggles
[ -f video.h264 ] && VIDEO=video.h264 || VIDEO=
[ -z "\$TINKERGLASS" ] || { nohup ./usb_goggles carry "\$TINKERGLASS" > carry.txt 2>&1 < /dev/null & sleep 0.5; }
GODEBUG=asyncpreemptoff=1 nohup unshare -n ./usb_goggles \$VIDEO > log.txt 2>&1 < /dev/null &
for i in 1 2 3 4 5 6 7 8 9 10; do grep -q ready $PASTA/log.txt && break; sleep 0.5; done
grep -q ready $PASTA/log.txt || { cat $PASTA/log.txt; umount /dev/usb-ffs/oculos; exit 1; }
for outro in /config/usb_gadget/*/UDC; do [ "\$outro" = \$G/UDC ] || echo > \$outro 2>/dev/null || true; done
echo dummy_udc.0 > \$G/UDC
cat $PASTA/log.txt
SH
    ;;

  unplug)
    como_root
    # The program first: releasing the device while it is sending hangs the kernel on that write.
    adb shell 'pkill -9 -x usb_goggles; sleep 1; echo > /config/usb_gadget/oculos/UDC; umount /dev/usb-ffs/oculos; true' ;;

  share)
    case "${2:-}" in on | off) ;; *) echo "share on or off" >&2; exit 2 ;; esac
    adb shell "echo $2 > $PASTA/share" ;;

  log) adb shell "cat $PASTA/log.txt; cat $PASTA/carry.txt 2>/dev/null; true" ;;

  received)
    [ -n "${2:-}" ] || { echo "the name of the file is missing" >&2; exit 2; }
    ULTIMO="$(adb shell "ls -t $PASTA/pcsim-*.h264 | head -1" | tr -d '\r')"
    adb pull "$ULTIMO" "$(do_windows "$2")" ;;

  *) sed -n '2,17s/^# \{0,1\}//p' "${BASH_SOURCE[0]}" >&2; exit 2 ;;
esac
