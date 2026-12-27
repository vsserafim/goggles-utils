# Third-party code and components

Goggles Utils is released under the MIT License, in [`LICENSE`](LICENSE). This file covers what comes from other
people. The Windows installer puts it, with the license texts it mentions, in the `licenses` folder of the application;
the Android app shows it under Licenses.

| Component | Where | License |
|---|---|---|
| [FFmpeg](https://ffmpeg.org) 8.1.3 | Windows, as a separate program | LGPL 2.1 or later |
| [Goggle 3 LiveView](https://github.com/knpuma/goggle-3-liveview), up to 0.3.2 | Windows and Android | MIT |
| [dvr-decoder](https://github.com/Visor-Mods/dvr-decoder) | Windows | MIT |
| [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) weights | Windows | BSD 3-Clause |
| [OpenCV](https://opencv.org) equations and parameters | Windows | BSD 3-Clause |
| NVIDIA [NVENC header](https://github.com/FFmpeg/nv-codec-headers) and [NVAPI](https://github.com/NVIDIA/nvapi) structures | Windows | MIT |
| [third-eye](https://github.com/wllm-rbnt/third-eye) messages | Android | MIT |
| [Kotlin](https://kotlinlang.org) standard library 2.4.0 | Android | Apache 2.0 |
| [Gradle](https://gradle.org) wrapper | Only in the repository, to build the Android app | [Apache 2.0](android/licenses/apache-2.0.txt) |

## FFmpeg 8.1.3, on Windows

This software uses code of [FFmpeg](https://ffmpeg.org), licensed under the
[GNU Lesser General Public License, version 2.1 or later](windows/ffmpeg/COPYING.LGPLv2.1).
Copyright (c) 2000-2026 the FFmpeg developers.

Goggles Utils decodes and records LiveView, and converts the DVR recordings, with a separate `ffmpeg.exe`. It has no GPL
or non-free components and no external libraries. The H.264 of the conversion comes from NVENC, in the NVIDIA driver, or
from Media Foundation, in Windows.

- **Source code**, complete and unmodified: `ffmpeg-8.1.3.tar.xz`, SHA-256
  `7138d28c96d9d3e3af4ee3d8cad72741f8ffb40da90c1112235dea3ecd3178a3`, checked against the signature of the FFmpeg release
  key, and `nv-codec-headers-13.0.19.1.tar.gz`. Both go next to the installer in the
  [releases](https://github.com/vsserafim/goggles-utils/releases) of this repository, and FFmpeg also publishes its own at
  https://ffmpeg.org/releases/ffmpeg-8.1.3.tar.xz.
- **How it was built**: [`windows/ffmpeg/build-windows-decoder-linux.sh`](windows/ffmpeg/build-windows-decoder-linux.sh),
  with llvm-mingw 20261006 and NASM. `ffmpeg -buildconf` also prints the exact configuration.
- **Replacing it**: it is the `ffmpeg\ffmpeg.exe` file in the application folder, and any compatible build can take its
  place. Nothing in the license of Goggles Utils restricts modifying or debugging it to use a modified version.

This software is based in part on the work of the Independent JPEG Group. FFmpeg's `libavcodec/jfdctfst.c`,
`libavcodec/jfdctint_template.c` and `libavcodec/jrevdct.c` come from the IJG's libjpeg and were modified by the FFmpeg
developers; Goggles Utils makes no further changes. FFmpeg also contains files under other permissive licenses, such as
`libavutil/adler32.c` (zlib license, Copyright (C) 1995 Mark Adler), `libavutil/avsscanf.c` (MIT, Copyright (c) 2005-2014
Rich Felker, et al.) and `libavutil/x86/x86inc.asm` (ISC, Copyright (C) 2005-2024 x264 project). Their notices are in the
FFmpeg source and in its [`LICENSE.md`](windows/ffmpeg/FFmpeg-LICENSE.md).

`ffmpeg.exe` is statically linked against the MinGW-w64 runtime, from llvm-mingw 20261006, whose notices are in
[`COPYING.MinGW-w64-runtime.txt`](windows/ffmpeg/COPYING.MinGW-w64-runtime.txt), and contains a small part of LLVM
compiler-rt, under the Apache License 2.0 with LLVM Exceptions.

## Goggle 3 LiveView

LiveView derives from [knpuma/goggle-3-liveview](https://github.com/knpuma/goggle-3-liveview) as it was under the MIT
License, up to its commit `4926262eb8368fd76efe74db4ec6cb05c012b5c4`, of 12 November 2026 (tag `mac-intel-v0.3.2`). The
Android protocol code is a modified port to Kotlin, and the Windows one a rewrite in C++. Copyright (c) 2026 Goggle 3
LiveView contributors, with the MIT text in [`LICENSE`](LICENSE).

On 13 December 2026 that project became FPV Studio and changed its license to AGPL-3.0-only, from version 0.6.0 on. Its
`LICENSING.md` states that the MIT releases distributed before keep their original terms. No code from version 0.6.0 or
later is used here.

## dvr-decoder

The DVR conversion, in `windows/dvr_recording.h` and `windows/dvr.h`, is a C++ rewrite of
[Visor-Mods/dvr-decoder](https://github.com/Visor-Mods/dvr-decoder): of `python/dvr_deinterlace.py` and of the TypeScript
files in `src/core`. The test cases in `windows/cli.cpp` come from the self-test of the Python script and from
`test/unit.test.ts`, and `testing/fake_dvr.py` follows the recordings of that self-test. Copyright (c) 2026 nuuls, under the [MIT License](#the-mit-license).

## Real-ESRGAN

The "Enhanced with AI" image of the DVR runs the `realesr-general-x4v3` network of
[xinntao/Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN), with code written here. The file
`windows/ai/realesr-general-x4v3.bin` is a modified copy of its weights: converted to 16-bit floats, with the last layer
reduced from 4x to 2x output, by `windows/ai/export.py`.

The weights come from release v0.2.5.0 of that project, which states no separate license for them, and are redistributed
here under the BSD 3-Clause License of its repository. Its documentation says that the project's models were trained with
the DIV2K, Flickr2K and OST datasets, and the DIV2K images are offered for academic research only. No training image is
included here.

> BSD 3-Clause License
>
> Copyright (c) 2021, Xintao Wang
> All rights reserved.
>
> Redistribution and use in source and binary forms, with or without
> modification, are permitted provided that the following conditions are met:
>
> 1. Redistributions of source code must retain the above copyright notice, this
>    list of conditions and the following disclaimer.
>
> 2. Redistributions in binary form must reproduce the above copyright notice,
>    this list of conditions and the following disclaimer in the documentation
>    and/or other materials provided with the distribution.
>
> 3. Neither the name of the copyright holder nor the names of its
>    contributors may be used to endorse or promote products derived from
>    this software without specific prior written permission.
>
> THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
> AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
> IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
> DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
> FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
> DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
> SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
> CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
> OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
> OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

## OpenCV

The refinement of the motion search in `windows/dvr_gpu.hlsl` was written here in HLSL, following the equations and
default parameters of OpenCV's `VariationalRefinement` and `DISOpticalFlow`:

> Copyright (C) 2000-2008, Intel Corporation, all rights reserved.
> Copyright (C) 2009, Willow Garage Inc., all rights reserved.
> Third party copyrights are property of their respective owners.
>
> Redistribution and use in source and binary forms, with or without modification,
> are permitted provided that the following conditions are met:
>
> * Redistribution's of source code must retain the above copyright notice,
>   this list of conditions and the following disclaimer.
>
> * Redistribution's in binary form must reproduce the above copyright notice,
>   this list of conditions and the following disclaimer in the documentation
>   and/or other materials provided with the distribution.
>
> * The name of the copyright holders may not be used to endorse or promote products
>   derived from this software without specific prior written permission.
>
> This software is provided by the copyright holders and contributors "as is" and
> any express or implied warranties, including, but not limited to, the implied
> warranties of merchantability and fitness for a particular purpose are disclaimed.
> In no event shall the Intel Corporation or contributors be liable for any direct,
> indirect, incidental, special, exemplary, or consequential damages
> (including, but not limited to, procurement of substitute goods or services;
> loss of use, data, or profits; or business interruption) however caused
> and on any theory of liability, whether in contract, strict liability,
> or tort (including negligence or otherwise) arising in any way out of
> the use of this software, even if advised of the possibility of such damage.

The first estimate of the missing lines, in the same file, follows the shape and the limits of FFmpeg's yadif and bwdif
filters, by Michael Niedermayer, James Darnley and Thomas Mundt, and of Martin Weston's three-field deinterlacer, from the
BBC. The code and the coefficients are from this project.

## NVIDIA headers, on Windows

- `windows/nvenc/nvEncodeAPI.h`, from [FFmpeg/nv-codec-headers](https://github.com/FFmpeg/nv-codec-headers), tag
  `n13.0.19.1`: Copyright (c) 2010-2024 NVIDIA Corporation. `ffmpeg.exe` was compiled with it and with the `dynlink_*.h`
  headers of the same package: Copyright (c) 2010-2024 NVIDIA Corporation, and Copyright (c) 2016.
- The driver profile structures, function IDs and constants in `windows/vtx.h`, adapted from
  [NVIDIA/nvapi](https://github.com/NVIDIA/nvapi): Copyright (c) 2019-2026 NVIDIA CORPORATION & AFFILIATES. All rights
  reserved.

Both are under the [MIT License](#the-mit-license). The NVENC, NVAPI and NVML libraries are the ones of the installed NVIDIA
driver, and DirectML is the one of Windows. None of them is distributed here.

## Microsoft, on Windows

The executables are statically linked against the Microsoft Visual C++ runtime, under the Visual Studio license terms, and
include code from C++/WinRT, Copyright (c) Microsoft Corporation, under the MIT License.

## third-eye

The Android LiveView with the goggles as the USB host follows the protocol description of
[wllm-rbnt/third-eye](https://github.com/wllm-rbnt/third-eye). The few bytes of the registration messages, in
`AccessorySession.kt` and in its test, `AccessorySessionTest.kt`, come from that description and from the captures the
project publishes, three of them in the test. None of its code is included. Copyright (c) 2026 William Robinet
willi@mrobi.net, under the [MIT License](#the-mit-license).

## Kotlin, on Android

The APK includes, unmodified, the Kotlin standard library 2.4.0, Copyright 2010-2024 JetBrains s.r.o. and Kotlin
Programming Language contributors, and org.jetbrains:annotations 13.0, by JetBrains, both under the Apache License 2.0,
whose text goes in the app. The library has parts derived from GWT, (C) 2007-08 Google Inc., and Guava, (C) 2011 The Guava
Authors, both under the Apache License 2.0; from Boost, Copyright Eric Ford & Hubert Holin 2001, under the Boost Software
License 1.0; and from ThreeTenBP:

> Copyright (c) 2007-present, Stephen Colebourne & Michael Nascimento Santos.
>
> All rights reserved.
>
> Redistribution and use in source and binary forms, with or without
> modification, are permitted provided that the following conditions are met:
>
> * Redistributions of source code must retain the above copyright notice,
>   this list of conditions and the following disclaimer.
>
> * Redistributions in binary form must reproduce the above copyright notice,
>   this list of conditions and the following disclaimer in the documentation
>   and/or other materials provided with the distribution.
>
> * Neither the name of JSR-310 nor the names of its contributors
>   may be used to endorse or promote products derived from this software
>   without specific prior written permission.
>
> THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
> "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
> LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
> A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
> CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
> EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
> PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR
> PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
> LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
> NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
> SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

## Tinkerglass

`windows/tinkerglass.h`, `windows/pcdisplay.h`, `windows/screencast.h`, the `tinkerglass` package of the Android app, in
`android/src/main/kotlin/br/eti/serafim/gogglesutils/tinkerglass/`, and `testing/fake_tinkerglass.py` are independent
implementations of the protocols spoken by [Tinkerglass](https://github.com/tinkerglass-org) and by its PC Display and
Screen Cast mods. Those programs are under the AGPL-3.0-or-later. None of their code or schema files is included here, and
they are not distributed with Goggles Utils.

- The control link was written from `contract/tinkerglass-control.proto`, which its authors also offer under the MIT
  License, Copyright (c) 2026 Zuim.
- PC Display and Screen Cast were written from the protocol descriptions in `docs/protocol/bridge.md`, of eyepiece-pc, and
  in `bridge/bridge.h`, of the Screen Cast mod. Both are AGPL-3.0-or-later, and only the facts needed to interoperate are
  used.

## Protocols, for interoperability

- The PC Sim protocol of Visor, in `windows/visor.h` and in the Android app, was documented for interoperability by studying
  how VisorSim talks to the goggles, and checked against a test receiver and the goggles.
- [samuelsadok/dji_protocol](https://github.com/samuelsadok/dji_protocol) describes an earlier DJI UDP protocol. It has no
  license, and no code from it is included. The opening message and the acknowledgement that the goggles require, which
  reached this project through Goggle 3 LiveView, are the same ones documented there.

No code, firmware, key or image from DJI or Visor is included here.

## Codec patents

Goggles Utils is distributed free of charge. It includes FFmpeg's H.264 and HEVC decoders, and can use the H.264
encoders of the driver of the graphics card, of Windows or of Android. H.264 and HEVC may be covered by patents in some countries. The
software licenses in this repository grant no rights under third-party codec patents. If you redistribute this software or
use it commercially, checking whether you need a patent license is up to you.

## Trademarks

Goggles Utils is an independent, unofficial community project. This work has not been authorized, sponsored, or otherwise
approved by DJI, and it is not affiliated with or endorsed by DJI, Visor, the Tinkerglass project or NVIDIA. DJI and DJI
product names are trademarks of SZ DJI Technology Co., Ltd. NVIDIA is a trademark and/or registered trademark of NVIDIA
Corporation in the U.S. and other countries. All other names belong to their respective owners, and are used here only to
say what this software works with.

## The MIT License

The components above under the MIT License, each with its copyright notice, are under these terms:

> Permission is hereby granted, free of charge, to any person obtaining a copy
> of this software and associated documentation files (the "Software"), to deal
> in the Software without restriction, including without limitation the rights
> to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
> copies of the Software, and to permit persons to whom the Software is
> furnished to do so, subject to the following conditions:
>
> The above copyright notice and this permission notice shall be included in all
> copies or substantial portions of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
> IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
> FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
> AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
> LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
> OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
> SOFTWARE.
