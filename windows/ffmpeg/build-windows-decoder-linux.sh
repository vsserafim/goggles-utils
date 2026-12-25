#!/bin/bash
# Builds the Windows x64 FFmpeg inside a Linux container, with the llvm-mingw
# cross toolchain and NASM, so the x86 SIMD code is included. LiveView needs the
# H.264 decoder and the MP4 muxer; the DVR converter needs the MP4 demuxer, the
# HEVC decoder, bwdif and an H.264 encoder: NVENC, or the one in Windows. No GPL
# component: that is why the encoder is not x264.
#
#   docker run --rm -v "$PWD:/src" -v g3lv-ffmpeg-work:/work ubuntu:24.04 \
#     bash /src/windows/ffmpeg/build-windows-decoder-linux.sh
#
# Run from the repository root. Downloads are cached in /work and verified
# against the pinned SHA-256 values below; the FFmpeg tarball SHA-256 was taken
# after checking its signature with the FFmpeg release signing key
# (FCF9 86EA 15E6 E293 A564 4F10 B432 2F04 D676 58D8). The NVENC headers are
# the release whose nvEncodeAPI.h is also in windows/nvenc, and that is checked.
set -euo pipefail

ffmpeg_version=8.1.3
ffmpeg_sha256=7138d28c96d9d3e3af4ee3d8cad72741f8ffb40da90c1112235dea3ecd3178a3
nvenc_version=13.0.19.1
nvenc_sha256=eab9d02d461035a4baded23d4f2e2834e5b17934820b79cea45baaf0c85383eb
toolchain=llvm-mingw-20261006-ucrt-ubuntu-22.04-x86_64
toolchain_sha256=5f9c6ed95b2d4bdb2869a488c5fd5857fbdabcf288a0aa3eb1da43f6a08d8ab4
target=x86_64-w64-mingw32

src=/src
work=/work
[[ -f "$src/windows/liveview.h" ]] || { echo "Mount the repository at $src." >&2; exit 1; }

if ! command -v nasm >/dev/null || ! command -v make >/dev/null || ! command -v pkg-config >/dev/null; then
  apt-get update -qq
  DEBIAN_FRONTEND=noninteractive apt-get install -y -qq --no-install-recommends \
    ca-certificates curl xz-utils make nasm gcc libc6-dev pkgconf >/dev/null
fi

fetch() { # url file sha256
  if [[ ! -f "$work/$2" ]]; then
    curl -fsSL "$1" -o "$work/$2.part"
    mv "$work/$2.part" "$work/$2"
  fi
  echo "$3  $work/$2" | sha256sum -c --quiet - || { echo "Checksum mismatch: $2" >&2; exit 1; }
}
mkdir -p "$work"
fetch "https://github.com/mstorsjo/llvm-mingw/releases/download/20261006/$toolchain.tar.xz" "$toolchain.tar.xz" "$toolchain_sha256"
fetch "https://ffmpeg.org/releases/ffmpeg-$ffmpeg_version.tar.xz" "ffmpeg-$ffmpeg_version.tar.xz" "$ffmpeg_sha256"
fetch "https://github.com/FFmpeg/nv-codec-headers/releases/download/n$nvenc_version/nv-codec-headers-$nvenc_version.tar.gz" "nv-codec-headers-$nvenc_version.tar.gz" "$nvenc_sha256"

# Fresh trees on every run, at fixed paths, so the result does not depend on
# leftovers and two runs can be compared byte for byte.
rm -rf "$work/toolchain" "$work/ffmpeg-src" "$work/ffmpeg-build" "$work/nvenc-src" "$work/nvenc"
mkdir -p "$work/toolchain" "$work/ffmpeg-src" "$work/ffmpeg-build" "$work/nvenc-src"
tar -xJf "$work/$toolchain.tar.xz" -C "$work/toolchain" --strip-components=1
tar -xJf "$work/ffmpeg-$ffmpeg_version.tar.xz" -C "$work/ffmpeg-src" --strip-components=1
tar -xzf "$work/nv-codec-headers-$nvenc_version.tar.gz" -C "$work/nvenc-src" --strip-components=1
cmp "$work/nvenc-src/include/ffnvcodec/nvEncodeAPI.h" "$src/windows/nvenc/nvEncodeAPI.h"
make -C "$work/nvenc-src" PREFIX="$work/nvenc" install >/dev/null
export PKG_CONFIG_LIBDIR="$work/nvenc/lib/pkgconfig"
bin="$work/toolchain/bin"

cd "$work/ffmpeg-build"
"$work/ffmpeg-src/configure" --target-os=mingw32 --arch=x86_64 --enable-cross-compile \
  --cross-prefix="$bin/$target-" --cc="$bin/$target-clang" --cxx="$bin/$target-clang++" \
  --host-cc=gcc --pkg-config=pkg-config --x86asmexe=nasm --enable-x86asm --extra-ldflags=-Wl,--no-insert-timestamp \
  --disable-everything --disable-autodetect --disable-network --disable-doc --disable-debug \
  --disable-shared --enable-static --disable-ffplay --disable-ffprobe --enable-ffmpeg \
  --enable-ffnvcodec --enable-nvenc --enable-mediafoundation --enable-d3d11va \
  --enable-decoder=h264,hevc,rawvideo --enable-parser=h264,hevc \
  --enable-demuxer=h264,mov,rawvideo --enable-muxer=rawvideo,mp4 \
  --enable-encoder=mpeg4,rawvideo,h264_nvenc,h264_mf \
  --enable-bsf=extract_extradata \
  --enable-protocol=pipe,file --enable-filter=scale,format,bwdif,setfield,setsar --enable-swscale --enable-w32threads \
  >/dev/null
make -j"$(nproc)" >/dev/null

out="$src/windows/ffmpeg"
cp ffmpeg.exe "$out/ffmpeg.exe"
cp "$work/ffmpeg-src/COPYING.LGPLv2.1" "$out/"
cp "$work/ffmpeg-src/LICENSE.md" "$out/FFmpeg-LICENSE.md"
cp "$work/toolchain/$target/share/mingw32/COPYING.MinGW-w64-runtime.txt" "$out/"
sha256sum "$out/ffmpeg.exe"
echo "FFmpeg $ffmpeg_version for Windows x64 built with $toolchain and $(nasm -v)."
