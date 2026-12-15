<#
.SYNOPSIS
    Build the Donkey Kong Country: Tropical Freeze native C++ module for Windows x86_64
    (.dll + dktf_qa_host.exe for local Visual QA) and Android arm64-v8a (.so, staged into
    package/dualscreen/modules/), then compute SHA-256 hashes and update package JSONs.
#>
[CmdletBinding()]
param(
    [string]$EdenSourceRoot = "C:\Users\jhhar\OneDrive\Documents\Projects\eden-duo-build",
    [string]$BuildType = "Release",
    [switch]$WindowsOnly,
    [switch]$AndroidOnly
)

$ErrorActionPreference = "Stop"

$RepoRoot   = Split-Path -Parent $PSScriptRoot
$TitleId         = "0100C1F0051B6000"
$BuildIdUpdate64 = "F48BD40D89B529C114F17C7909FE6AA400000000000000000000000000000000"
$BuildIdBase64   = "0E7A480A50A0D3DDD935510E153D4D0C00000000000000000000000000000000"
$BuildRoot  = Join-Path $RepoRoot "build"
$WinBuild   = Join-Path $BuildRoot "windows-x86_64"
$AndBuild   = Join-Path $BuildRoot "android-arm64-v8a"

$PackageDir       = Join-Path $RepoRoot "package"
$PackageJsonPath  = Join-Path $PackageDir "package.json"
$ManifestJsonPath = Join-Path $PackageDir "dualscreen\manifest.json"
$AndroidStageDir  = Join-Path $PackageDir "dualscreen\modules\android-arm64-v8a"
$AndroidStageSo   = Join-Path $AndroidStageDir "$TitleId.so"

# Ensure package.json + manifest.json exist first
& python (Join-Path $PSScriptRoot "build_manifest.py")
if ($LASTEXITCODE -ne 0) { throw "build_manifest.py failed" }

# --- 1. Windows x86_64 DLL + QA Host ---
if (-not $AndroidOnly) {
    $VsWhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path -LiteralPath $VsWhere)) { throw "vswhere.exe not found at $VsWhere" }
    $VsPath = & $VsWhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $VsPath) { throw "Visual Studio Build Tools with C++ workload not found." }
    $VcVars64 = Join-Path $VsPath "VC\Auxiliary\Build\vcvars64.bat"
    if (-not (Test-Path -LiteralPath $VcVars64)) { throw "vcvars64.bat not found at $VcVars64" }

    Write-Host "==> Building Windows x86_64 DLL + QA Host ($BuildType)..." -ForegroundColor Cyan
    New-Item -ItemType Directory -Force -Path $WinBuild | Out-Null
    $WinCmd = "`"$VcVars64`" && cmake -S `"$RepoRoot`" -B `"$WinBuild`" -G Ninja -DCMAKE_BUILD_TYPE=$BuildType -DEDEN_SOURCE_ROOT=`"$EdenSourceRoot`" && cmake --build `"$WinBuild`" --target dsmod-dktf dktf_qa_host"
    cmd /c $WinCmd
    if ($LASTEXITCODE -ne 0) { throw "Windows x86_64 build failed with exit code $LASTEXITCODE" }

    $BuiltDll = Join-Path $WinBuild "$TitleId.dll"
    if (-not (Test-Path -LiteralPath $BuiltDll)) { throw "Expected Windows DLL not found: $BuiltDll" }
    Write-Host ("    Windows DLL: {0}" -f $BuiltDll) -ForegroundColor Green
}

# --- 2. Android arm64-v8a SO ---
if (-not $WindowsOnly) {
    $NdkHome = $env:ANDROID_NDK_HOME
    if (-not $NdkHome) { $NdkHome = [Environment]::GetEnvironmentVariable("ANDROID_NDK_HOME", "User") }
    if (-not $NdkHome -or -not (Test-Path -LiteralPath $NdkHome)) { $NdkHome = "C:\Android\ndk\android-ndk-r27d" }
    $AndroidToolchain = Join-Path $NdkHome "build\cmake\android.toolchain.cmake"
    if (-not (Test-Path -LiteralPath $AndroidToolchain)) { throw "Android NDK toolchain not found at $AndroidToolchain" }
    $LlvmStrip = Join-Path $NdkHome "toolchains\llvm\prebuilt\windows-x86_64\bin\llvm-strip.exe"
    if (-not (Test-Path -LiteralPath $LlvmStrip)) { throw "llvm-strip.exe not found at $LlvmStrip" }

    Write-Host "==> Building Android arm64-v8a SO ($BuildType)..." -ForegroundColor Cyan
    New-Item -ItemType Directory -Force -Path $AndBuild | Out-Null
    & cmake -S $RepoRoot -B $AndBuild -G Ninja `
        "-DCMAKE_TOOLCHAIN_FILE=$AndroidToolchain" `
        -DANDROID_ABI=arm64-v8a `
        -DANDROID_PLATFORM=android-24 `
        -DANDROID_STL=c++_static `
        "-DCMAKE_BUILD_TYPE=$BuildType" `
        "-DEDEN_SOURCE_ROOT=$EdenSourceRoot"
    if ($LASTEXITCODE -ne 0) { throw "Android CMake configure failed with exit code $LASTEXITCODE" }

    & cmake --build $AndBuild --target dsmod-dktf
    if ($LASTEXITCODE -ne 0) { throw "Android build failed with exit code $LASTEXITCODE" }

    $BuiltSo = Join-Path $AndBuild "$TitleId.so"
    if (-not (Test-Path -LiteralPath $BuiltSo)) { throw "Expected Android SO not found: $BuiltSo" }

    New-Item -ItemType Directory -Force -Path $AndroidStageDir | Out-Null
    Copy-Item -LiteralPath $BuiltSo -Destination $AndroidStageSo -Force
    & $LlvmStrip --strip-all $AndroidStageSo
    if ($LASTEXITCODE -ne 0) { throw "llvm-strip failed with exit code $LASTEXITCODE" }

    $SoHash = (Get-FileHash -LiteralPath $AndroidStageSo -Algorithm SHA256).Hash.ToLowerInvariant()
    $SoSize = (Get-Item -LiteralPath $AndroidStageSo).Length
    Write-Host ("    Android SO:  {0} ({1:N0} bytes, sha256={2})" -f $AndroidStageSo, $SoSize, $SoHash) -ForegroundColor Green

    $UpdateMetaPy = @'
import json, sys
from pathlib import Path

pkg_path, man_path, title_id, build_id_upd, build_id_base, so_hash = map(str, sys.argv[1:7])
module_block = {
    "abi": 1,
    "build_ids": [build_id_upd, build_id_base],
    "libraries": {
        "android-arm64-v8a": {
            "path": f"modules/android-arm64-v8a/{title_id}.so",
            "sha256": so_hash,
        }
    },
}
for p in (Path(pkg_path), Path(man_path)):
    data = json.loads(p.read_text(encoding="utf-8"))
    data["module"] = module_block
    p.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
'@
    $UpdateMetaPy | & python - $PackageJsonPath $ManifestJsonPath $TitleId $BuildIdUpdate64 $BuildIdBase64 $SoHash
    if ($LASTEXITCODE -ne 0) { throw "Failed to update JSON metadata" }
}

Write-Host "==> Module build complete." -ForegroundColor Green
