<#
.SYNOPSIS
    Package the TropicalFreeze v0.5.0 Eden Duo companion (.dsmod.zip) offline,
    and optionally deploy over ADB when an Android device is attached.
#>
[CmdletBinding()]
param(
    [switch]$BuildOnly,
    [string]$Serial = ""
)

$ErrorActionPreference = "Stop"

$RepoRoot    = Split-Path -Parent $PSScriptRoot
$TitleId     = "0100C1F0051B6000"
$PkgName     = "TropicalFreeze"
$Version     = "0.5.0"
$ArchiveName = "$TitleId-$PkgName-$Version.dsmod.zip"

$PackageDir   = Join-Path $RepoRoot "package"
$DistDir      = Join-Path $RepoRoot "dist"
$FinalArchive = Join-Path $DistDir $ArchiveName
$RemotePath   = "/sdcard/Download/$ArchiveName"

Write-Host "==> [1/3] Regenerating manifest.json..." -ForegroundColor Cyan
& python (Join-Path $PSScriptRoot "build_manifest.py")
if ($LASTEXITCODE -ne 0) { throw "build_manifest.py failed" }

Write-Host "==> [2/3] Packaging $ArchiveName (deterministic ZIP)..." -ForegroundColor Cyan
New-Item -ItemType Directory -Force -Path $DistDir | Out-Null

$ZipPy = @'
import sys, zipfile
from pathlib import Path

pkg_dir = Path(sys.argv[1])
out_zip = Path(sys.argv[2])
fixed_dt = (2026, 1, 1, 0, 0, 0)

with zipfile.ZipFile(out_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
    for p in sorted(pkg_dir.rglob("*")):
        if not p.is_file():
            continue
        rel = p.relative_to(pkg_dir).as_posix()
        zi = zipfile.ZipInfo(rel, date_time=fixed_dt)
        zi.compress_type = zipfile.ZIP_DEFLATED
        zf.writestr(zi, p.read_bytes())
print(f"[pack] Wrote {out_zip} ({out_zip.stat().st_size} bytes)")
'@
$ZipPy | & python - $PackageDir $FinalArchive
if ($LASTEXITCODE -ne 0) { throw "Packaging failed" }

$Hash = (Get-FileHash -LiteralPath $FinalArchive -Algorithm SHA256).Hash.ToLowerInvariant()
Write-Host ("    SHA256: {0}" -f $Hash) -ForegroundColor DarkGray

if ($BuildOnly) {
    Write-Host "==> Offline package build complete." -ForegroundColor Green
    exit 0
}

$AdbCmd = Get-Command adb -ErrorAction SilentlyContinue
if (-not $AdbCmd) {
    Write-Host "==> adb not found; skipping device deploy (offline package ready at $FinalArchive)." -ForegroundColor Yellow
    exit 0
}

$AdbLines = & adb devices 2>&1
$Connected = @()
foreach ($Line in $AdbLines) {
    if ("$Line".Trim() -match "^([^\s]+)\s+device$") { $Connected += $Matches[1] }
}
if ($Connected.Count -eq 0) {
    Write-Host "==> No ADB device connected; offline package ready at $FinalArchive." -ForegroundColor Yellow
    exit 0
}

$TargetSerial = if ($Serial) { $Serial } else { $Connected[0] }
Write-Host "==> [3/3] Pushing $ArchiveName -> $RemotePath ($TargetSerial)..." -ForegroundColor Cyan
& adb -s $TargetSerial push $FinalArchive $RemotePath
if ($LASTEXITCODE -ne 0) { throw "adb push failed" }
Write-Host "==> Deployed to $RemotePath" -ForegroundColor Green
