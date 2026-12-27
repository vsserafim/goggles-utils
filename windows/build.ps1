#Requires -Version 7.0
# Compiles Goggles Utils with the MSVC of the Visual Studio 2022 Build Tools, into build/ next to it: the
# app (goggles-utils.exe), the command line (goggles-utils-cli.exe) and, if Inno Setup 6 is found,
# the installer (goggles-utils-<version>.exe).
# Usage, from any folder: pwsh build.ps1 [-NoInstaller]
param([switch]$NoInstaller)
$ErrorActionPreference = 'Stop'
$aqui = $PSScriptRoot
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path $vswhere)) { throw 'vswhere not found: install the Visual Studio 2022 Build Tools, with C++' }
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'the Visual Studio Build Tools have no x64 MSVC' }
$env:PATH = (Split-Path $vswhere) + ';' + $env:PATH  # VsDevCmd calls vswhere through the PATH
Import-Module (Join-Path $vs 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
Enter-VsDevShell -VsInstallPath $vs -DevCmdArguments '-arch=x64 -host_arch=x64' -SkipAutomaticLocation | Out-Null
$saida = Join-Path $aqui 'build'
New-Item -ItemType Directory -Force $saida | Out-Null
# Without the previous ones, a build that fails does not leave an old executable in place of the new one.
Remove-Item (Join-Path $saida 'goggles-utils*.exe') -ErrorAction SilentlyContinue
# The LiveView ffmpeg goes next to the executable, as in the installation.
Copy-Item (Join-Path $aqui 'ffmpeg') $saida -Recurse -Force -Exclude '*.sh', '*.md', 'COPYING*'
# The licenses, which the button on the diagnostics page opens, with a name that Windows knows how to open.
$licencas = New-Item -ItemType Directory -Force (Join-Path $saida 'licenses')
foreach ($l in @{ '..\LICENSE' = 'LICENSE.txt'; '..\THIRD_PARTY_NOTICES.md' = 'THIRD_PARTY_NOTICES.txt'; 'ffmpeg\COPYING.LGPLv2.1' = 'ffmpeg-LGPL-2.1.txt'
        'ffmpeg\FFmpeg-LICENSE.md' = 'ffmpeg-LICENSE.txt'; 'ffmpeg\COPYING.MinGW-w64-runtime.txt' = 'mingw-w64-runtime.txt' }.GetEnumerator()) {
    Copy-Item (Join-Path $aqui $l.Key) (Join-Path $licencas $l.Value) -Force
}
# And the neural network of the DVR too.
Copy-Item (Join-Path $aqui 'ai') $saida -Recurse -Force -Exclude '*.py'
# There is a single version for Windows and Android, in the VERSION file at the root.
$versao = (Get-Content (Join-Path $aqui '..\VERSION') -Raw).Trim()
if ($versao -notmatch '^\d+\.\d+\.\d+$') { throw "the version in the VERSION file is not like 1.2.3: $versao" }
Set-Content (Join-Path $saida 'version.h') @"
#pragma once
#define GOGGLES_UTILS_VERSAO "$versao"
#define GOGGLES_UTILS_VERSAO_NUM $($versao -replace '\.', ', '), 0
"@
# The translations, from translations/*.po.
& (Join-Path $aqui 'translations.ps1') -Gerar (Join-Path $saida 'translation_tables.h')
# /MT: the C++ runtime goes inside the executable, which runs without the redistributable. The manifest
# comes from goggles-utils.rc, not from the linker. /Brepro: with no date in the executable, the same source
# gives the same binary, and the SHA256 matches from one build to another.
# /await:strict: the coroutines of C++20 in C++17. Without it, the WinRT headers use the experimental ones, which Visual
# Studio 2026 no longer has.
$cl = @('/nologo', '/std:c++17', '/await:strict', '/permissive-', '/O2', '/W4', '/EHsc', '/utf-8', '/MT', '/DNDEBUG', '/DUNICODE', '/D_UNICODE', '/Brepro', "/I$aqui", "/I$saida")
Push-Location $saida
try {
    # The DVR passes on the graphics card: each function of the .hlsl files with [numthreads] becomes a step_<name>.h.
    $fxc = (Get-Command fxc.exe).Source
    foreach ($h in 'dvr_gpu', 'dvr_ai') {
        $hlsl = Join-Path $aqui "$h.hlsl"
        $passos = [regex]::Matches((Get-Content $hlsl -Raw), '\[numthreads[^\]]*\]\s*void (\w+)') | ForEach-Object { $_.Groups[1].Value }
        $falhas = $passos | ForEach-Object -ThrottleLimit 8 -Parallel {
            $r = & $using:fxc /nologo /T cs_5_0 /O3 /E $_ /Vn "passo_$_" /Fh "step_$_.h" $using:hlsl 2>&1
            if ($LASTEXITCODE) { "${_}: $($r -join "`n")" }
        }
        if ($falhas) { throw "fxc failed on $h.hlsl: $($falhas -join "`n")" }
        Set-Content "${h}_steps.h" (@('#pragma once') + ($passos | ForEach-Object { "#include `"step_$_.h`"" }))
    }
    foreach ($alvo in @(
            @{ Fontes = @('window.cpp', 'theme.cpp', 'page_liveview.cpp', 'page_vtx.cpp', 'page_dvr.cpp'); Exe = 'goggles-utils.exe'; Res = 'app.res'; Rc = @(); Sub = 'WINDOWS' },
            @{ Fontes = @('cli.cpp'); Exe = 'goggles-utils-cli.exe'; Res = 'cli.res'; Rc = @('/d', 'CLI'); Sub = 'CONSOLE' })) {
        & rc.exe /nologo /i $saida @($alvo.Rc) /fo $alvo.Res (Join-Path $aqui 'goggles-utils.rc')
        if ($LASTEXITCODE) { throw "rc failed on $($alvo.Exe) ($LASTEXITCODE)" }
        $fontes = @($alvo.Fontes | ForEach-Object { Join-Path $aqui $_ })
        # Media Foundation, which the N editions of Windows do not have, is only loaded if VTX needs it.
        & cl.exe @cl @fontes $alvo.Res /Fe:$($alvo.Exe) /link "/SUBSYSTEM:$($alvo.Sub)" /MANIFEST:NO /Brepro /DELAYLOAD:mfplat.dll delayimp.lib
        if ($LASTEXITCODE) { throw "$($alvo.Exe) did not compile ($LASTEXITCODE)" }
    }
} finally {
    Pop-Location
}
$arquivos = @('goggles-utils.exe', 'goggles-utils-cli.exe') | ForEach-Object { Join-Path $saida $_ }
if (-not $NoInstaller) {
    $iscc = @((Get-Command ISCC.exe -ErrorAction SilentlyContinue).Source,
        (Join-Path $env:LOCALAPPDATA 'Programs\Inno Setup 6\ISCC.exe'),
        (Join-Path ${env:ProgramFiles(x86)} 'Inno Setup 6\ISCC.exe'),
        (Join-Path $env:ProgramFiles 'Inno Setup 6\ISCC.exe')) | Where-Object { $_ -and (Test-Path $_) } | Select-Object -First 1
    if (-not $iscc) { throw 'Inno Setup 6 (ISCC.exe) not found: install it, or build with -NoInstaller' }
    & $iscc /Q (Join-Path $aqui 'installer.iss')
    if ($LASTEXITCODE) { throw "the installer did not compile ($LASTEXITCODE)" }
    $arquivos += Join-Path $saida "goggles-utils-$versao.exe"
}
foreach ($a in $arquivos) { Write-Output ("{0}  {1}" -f (Get-FileHash $a -Algorithm SHA256).Hash.ToLower(), $a) }
