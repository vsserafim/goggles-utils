# Contributing

Reports, translations and code are welcome, in English or in Portuguese. This is a one-person project done in spare time, so
answers may take some days.

## Reporting a problem

Open an [issue](https://github.com/vsserafim/goggles-utils/issues) with the version, the goggles firmware, the Tinkerglass or
Visor version, and what you did and saw. On Windows, the **Diagnostics** page has **Copy the log**. On Android, use **Share
diagnostics**. Read the log before posting: issues are public.

A recording of the goggles screen may show serial numbers, maps and places. Do not attach one without looking at it first.

## Keeping Visor working

The author moved to Tinkerglass and no longer has Visor on the goggles, so nobody is testing VTX to Visor, on Windows
or on Android, and the DVR conversion with the new versions of Visor. If you use it, you can help even without programming:

- When a version of Visor comes out, try what you use and open an issue with the version of Visor, the firmware of the goggles and
  what happened. "It still works" is worth reporting too.
- If something broke, attach the log. For the DVR, a short recording that you do not mind making public helps a lot.
- If you can fix it, send a pull request. The header of [`testing/pcsimtx.py`](testing/pcsimtx.py)
  describes the protocol of PC Sim, and `python testing/pcsimtx.py receiver` is a simulated PC Sim, to test without the
  goggles.

## Trying VTX on AMD and Intel cards

VTX on these cards is experimental, and the author has none of them. If you do, try it and open an issue, even if it worked, with:

- the card, the version of its driver, and whether it is a laptop with two cards;
- the goggles, the target, the frames per second and the bitrate;
- what you saw: whether the picture was smooth, with the right colors and without delay;
- the log, from **Diagnostics > Copy the log**. It has the encoder, how many frames it holds and its times.

Without the goggles, `python testing/fake_tinkerglass.py --port 9170` and, in another terminal,
`goggles-utils-cli send --target tinkerglass@127.0.0.1:9170 --pattern --seconds 20` already show if the encoder works.

## Translations

You do not need to know how to program.

- **Windows**: the `windows/translations/<language>.po` files, in the gettext format, which [Poedit](https://poedit.net) opens. The
  `%s`, `%d` and similar marks have to stay; if their order changes, number them: `%2$s … %1$s`. `pwsh windows/translations.ps1`
  checks them. The installer has a few sentences of its own, in `windows/installer.iss`.
- **Android**: `android/src/main/res/values-<language>/strings.xml`, with the same names as `values/strings.xml`.
- **READMEs**: the `README.<language>.md` files.

To add a language, open an issue first: it also has to enter the lists in `windows/translations.ps1`, `windows/installer.iss`,
`android/build.gradle.kts` and `android/src/main/res/xml/locales_config.xml`.

The names of the menus of the goggles, such as **OTG Wired Connection**, stay in English.

## Code

[windows/README.md](windows/README.md#building) and [android/README.md](android/README.md#building) say how to build. Before
sending a pull request, run what applies:

    pwsh windows/build.ps1 -NoInstaller
    windows/build/goggles-utils-cli.exe --selftest
    python testing/pcsimtx.py --selftest
    python testing/fake_liveview.py --selftest

    cd android
    ./gradlew testDebugUnitTest assembleDebug

None of these needs the goggles. The simulated goggles in `testing/` test the rest: the guides say how. If you could test on real
goggles, say so in the pull request, and say it too if you could not.

- Comments, file names and commit messages are in English. Many names in the code are still in Portuguese: write new ones in
  English.
- Every text the user sees is in English in the code, inside `tr()` on Windows and in `strings.xml` on Android. After adding
  one on Windows, run `pwsh windows/translations.ps1 -Update`: what is not translated shows up in English. On Android, a test asks for
  every text in every language, so put the English one where you do not know the language, and say so in the pull request.
- The project avoids new dependencies. Talk about it in an issue before adding one.
- Keep a pull request to one subject.

### Where code cannot come from

- **AGPL and GPL projects**: do not copy or port code from [FPV Studio](https://github.com/knpuma/goggle-3-liveview) (Goggle 3
  LiveView 0.6.0 or newer), from the Tinkerglass repositories or from OF_DIS. Describing a protocol and writing your own code
  for it is fine.
- **DJI and Visor**: no code, firmware, keys, images or decompiled material.
- Anything whose license you cannot point to. New third-party code goes into [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Contributions are made under the [MIT License](LICENSE) of the project.

## Releases, for the maintainer

1. Change `VERSION`, close the version in [CHANGELOG.md](CHANGELOG.md), and build from a clean clone.
2. Attach the installer, the APK, `SHA256SUMS.txt` and, for the FFmpeg license, the source of the `ffmpeg.exe` that goes in it:
   `ffmpeg-8.1.3.tar.xz` and `nv-codec-headers-13.0.19.1.tar.gz`, with the hashes that
   `windows/ffmpeg/build-windows-decoder-linux.sh` checks. The text of the release has to mention FFmpeg.
3. The APK has to be signed with the same key as the previous ones, or it does not update them.
