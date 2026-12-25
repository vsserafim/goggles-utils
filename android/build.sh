#!/usr/bin/env bash
# The maintainer's script: makes the test video, and tests, builds and signs Goggles Utils for Android in a container
# with JDK 21 and SDK 36. The image and the signing key are not in the repository: to just build, use Gradle, as the
# README says. In WSL, from any folder:
#   bash android/build.sh                  # the tests and the signed APK
#   bash android/build.sh --tests          # only the tests
#   bash android/build.sh --debug          # the debug APK, with the simulated goggles
#   bash android/build.sh --verification   # redoes the SHA-256 of the dependencies
#
# Everything is in ~/goggles-utils-app, on ext4: the copy of the source, the Gradle cache, the signing key and the
# config file, which sets IMAGE, the Docker image, and KEY_ALIAS, the name of the key inside app.keystore. The debug key
# is there too, so that one debug APK installs over another. The APK goes to android/build/, outside Git.
set -euo pipefail

AQUI="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CASA="$HOME/goggles-utils-app"
FONTE="$CASA/src"
GRADLE="$CASA/gradle"
CHAVE="$CASA/keystore"
VIDEO="$AQUI/src/main/assets/test_video.h264"
IMAGE="" KEY_ALIAS=""
[ ! -f "$CASA/config" ] || . "$CASA/config"

falta() {
  printf '%s\n' "$1" "This is the maintainer's script. To build without it, with JDK 21 and the Android SDK 36:" \
    "  cd android && ./gradlew testDebugUnitTest assembleDebug" "See \"Building\" in android/README.md." >&2
  exit 1
}

{ [ -n "$IMAGE" ] && docker image inspect "$IMAGE" >/dev/null 2>&1; } ||
  falta "Docker, or the image that IMAGE names in $CASA/config, is missing. The image is not in the repository."

no_conteiner() {
  docker run --rm --user "$(id -u):$(id -g)" \
    -e HOME=/tmp -e ANDROID_HOME=/opt/android-sdk -e GRADLE_USER_HOME=/project/gradle \
    -e ANDROID_USER_HOME=/project/gradle/android \
    -e GRADLE_OPTS=-Dorg.gradle.daemon=false \
    -v "$FONTE":/project/src -v "$GRADLE":/project/gradle -v "$CHAVE":/project/keystore:ro \
    --entrypoint /bin/bash "$IMAGE" -lc "$1"
}

# Ten seconds that loop: a bar that moves 16 pixels per frame, to see the pacing, and the noise, which makes the video
# weigh close to the 20 Mb/s asked for. The H.264 is that of testing/pcsimtx.py, which the goggles have already shown:
# this way, what is tested here is only the path to them. It is the Windows ffmpeg, with h264_nvenc.
gerar_video() {
  command -v ffmpeg.exe >/dev/null ||
    falta "The test video needs the Windows ffmpeg, with h264_nvenc, in the PATH. The app builds without that video, and then does not show its button."
  mkdir -p "$(dirname "$VIDEO")"
  local desenho="[0]noise=alls=30:allf=t[f];[f][1]overlay=x='mod(n*16,1920)':y=0,"
  desenho+="drawtext=fontfile='C\\:/Windows/Fonts/consola.ttf':text='Goggles Utils Android  frame %{n}':fontsize=64:"
  desenho+="fontcolor=yellow:box=1:boxcolor=black:boxborderw=16:x=(w-tw)/2:y=(h-th)/2"
  ffmpeg.exe -nostdin -hide_banner -loglevel error -y \
    -f lavfi -i 'testsrc2=s=1920x1080:r=60:d=10' -f lavfi -i 'color=c=white:s=40x1080:r=60:d=10' \
    -filter_complex "$desenho" -c:v h264_nvenc -preset p1 -tune ull -profile:v high \
    -rc cbr -b:v 20M -maxrate 20M -bufsize 333333 -g 60 -bf 0 -dpb_size 1 -delay 0 -aud 1 -pix_fmt yuv420p \
    -bsf:v 'filter_units=remove_types=6|12,h264_metadata=tick_rate=120' -f h264 "$(wslpath -w "$(dirname "$VIDEO")")\\test_video.h264"
}
[ -s "$VIDEO" ] || gerar_video

mkdir -p "$FONTE/android" "$GRADLE" "$CHAVE"; chmod 700 "$CHAVE"
rsync -a --delete --chmod=D755,F644 --exclude build/ --exclude .gradle/ --exclude .kotlin/ \
  --exclude .idea/ --exclude local.properties "$AQUI/" "$FONTE/android/"
cp "$AQUI"/../{VERSION,LICENSE,THIRD_PARTY_NOTICES.md} "$FONTE/"
chmod 755 "$FONTE/android/gradlew"

gradle() { no_conteiner "cd /project/src/android && ./gradlew --no-daemon --console=plain $*"; }
SAIDA="$FONTE/android/build/outputs/apk"
mkdir -p "$AQUI/build"

# Redoes the SHA-256 of the dependencies, and keeps the <configuration>. The Gradle cache is an empty one, only for this:
# with the usual one, Gradle does not reread everything, the file comes out incomplete, and the build fails for whoever
# downloads for the first time. The Android plugin only downloads the aapt2 of the system it runs on, which here is Linux:
# those of Windows and macOS are asked for separately.
refazer_verificacao() {
  local xml="$FONTE/android/gradle/verification-metadata.xml" versao
  GRADLE="$(mktemp -d "$CASA/verification.XXXXXX")"
  trap 'rm -rf "$GRADLE"' EXIT
  sed -i '/<components>/,/<\/components>/{//!d}' "$xml"
  gradle --write-verification-metadata sha256 testDebugUnitTest assembleDebug assembleRelease
  versao="$(sed -n 's/.*"aapt2-\(.*\)-linux\.jar".*/\1/p' "$xml")"
  cat > "$FONTE/android/build/aapt2.init.gradle" <<FIM
rootProject {
  configurations { aapt2DosOutros }
  dependencies { for (so in ["windows", "osx"]) aapt2DosOutros "com.android.tools.build:aapt2:$versao:\$so@jar" }
}
FIM
  gradle --write-verification-metadata sha256 --init-script build/aapt2.init.gradle help
  [ "$(grep -c "\"aapt2-$versao-\(linux\|windows\|osx\)\.jar\"" "$xml")" = 3 ] ||
    { echo "$xml does not have aapt2 for Linux, Windows and macOS" >&2; exit 1; }
}

case "${1:-}" in
  --tests) gradle testDebugUnitTest ;;
  --debug)
    gradle testDebugUnitTest assembleDebug
    cp "$SAIDA"/debug/*-debug.apk "$AQUI/build/goggles-utils-debug.apk" ;;
  --verification)
    refazer_verificacao
    cp "$FONTE/android/gradle/verification-metadata.xml" "$AQUI/gradle/"
    echo "Check the diff of android/gradle/verification-metadata.xml before committing it." ;;
  "")
    [ -f "$CHAVE/app.keystore" ] && [ -f "$CHAVE/password.txt" ] ||
      falta "There is no signing key in $CHAVE: app.keystore and password.txt. The maintainer's is not in the repository."
    gradle testDebugUnitTest assembleRelease
    no_conteiner "set -e
      zipalign -f -p 4 /project/src/android/build/outputs/apk/release/*-release-unsigned.apk /tmp/aligned.apk
      apksigner sign --ks /project/keystore/app.keystore --ks-pass file:/project/keystore/password.txt \
        --ks-key-alias $KEY_ALIAS --out /project/src/android/build/signed.apk /tmp/aligned.apk
      apksigner verify --print-certs /project/src/android/build/signed.apk | grep -E 'certificate (DN|SHA-256)'"
    APK="$AQUI/build/goggles-utils-$(cat "$FONTE/VERSION").apk"
    cp "$FONTE/android/build/signed.apk" "$APK"
    sha256sum "$APK" ;;
  *) echo "usage: $0 [--tests | --debug | --verification]" >&2; exit 2 ;;
esac
