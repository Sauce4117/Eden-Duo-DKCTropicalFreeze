<#
.SYNOPSIS
    Launch interactive Eden Duo (eden-cli.exe) for Donkey Kong Country: Tropical Freeze:
      - Forces Vulkan (backend=1) and disables gdbstub in sdl2-config.ini
      - Verifies Switch Pro / SDL controller bindings (engine:sdl) are present
      - Stages local/saves/base/200pct/save.bin into NAND if not already present
      - Syncs package/ + local QA Windows DLL into local/eden/user/load/0100C1F0051B6000/
      - Launches with --aux-virtual (or --aux-window) and EDEN_DSMOD_NO_GUEST_BRIDGE=1
      - Optional -Probe runs scripts/probe_1_1_live.py --attach in the background
#>
[CmdletBinding()]
param(
    [switch]$AuxWindow,
    [switch]$Probe,
    [switch]$EnableCmd,
    [switch]$EnableTas,
    [switch]$Stage200Pct
)

$ErrorActionPreference = "Stop"

$RepoRoot = Split-Path -Parent $PSScriptRoot
$EdenExe  = Join-Path $RepoRoot "local\eden\eden-cli.exe"
$BaseNsp  = Join-Path $RepoRoot "local\eden\games\Donkey Kong Country™꞉ Tropical Freeze [0100C1F0051B6000][v0][Base].nsp"
$IniPath  = Join-Path $RepoRoot "local\eden\user\config\sdl2-config.ini"
$CmdDir   = Join-Path $RepoRoot "local\captures\scan"
$CmdFile  = Join-Path $CmdDir "live_1_1_cmd.in"

if (-not (Test-Path -LiteralPath $EdenExe)) {
    throw "eden-cli.exe not found at $EdenExe"
}
if (-not (Test-Path -LiteralPath $BaseNsp)) {
    throw "Base NSP not found at $BaseNsp"
}

# 1. Safeguard sdl2-config.ini: Vulkan backend, no gdbstub, check SDL controller
if (Test-Path -LiteralPath $IniPath) {
    $ini = Get-Content -LiteralPath $IniPath -Raw -Encoding UTF8
    $ini = [regex]::Replace($ini, '(?m)^backend=.*$', 'backend=1')
    $ini = [regex]::Replace($ini, '(?m)^use_gdbstub=true$', 'use_gdbstub=false')
    $ini = [regex]::Replace($ini, '(?m)^log_filter\\default=.*$', 'log_filter\default=false')
    $ini = [regex]::Replace($ini, '(?m)^log_filter=.*$', 'log_filter="*:Warning"')
    if ($EnableTas) {
        $ini = [regex]::Replace($ini, '(?m)^tas_enable=.*$', 'tas_enable=true')
    }
    Set-Content -LiteralPath $IniPath -Value $ini -NoNewline -Encoding UTF8
    if ($ini -notmatch 'engine:sdl') {
        Write-Warning "player_0 in sdl2-config.ini is not bound to an SDL controller (engine:sdl)."
    }
}

# 2. Sync latest package + Windows QA DLL and stage 200pct save
Push-Location $RepoRoot
$probeProc = $null
try {
    if ($Stage200Pct) {
        & python -c "import sys; sys.path.insert(0, 'scripts'); from run_visual_qa import sync_package; sync_package(); from scan_runtime_state import stage_save; stage_save()"
    } else {
        & python -c "import sys; sys.path.insert(0, 'scripts'); from run_visual_qa import sync_package; sync_package()"
    }
    if ($LASTEXITCODE -ne 0) {
        throw "sync_package / stage_save failed with exit code $LASTEXITCODE"
    }

    # 3. Launch Eden Duo interactively with Sample() enabled
    $env:EDEN_DSMOD_NO_GUEST_BRIDGE = "1"
    Remove-Item Env:SDL_VIDEODRIVER -ErrorAction SilentlyContinue
    if ($Probe -or $EnableCmd) {
        New-Item -ItemType Directory -Force -Path $CmdDir | Out-Null
        if (Test-Path -LiteralPath $CmdFile) { Remove-Item -LiteralPath $CmdFile -Force }
        $outFile = "$CmdFile.out"
        if (Test-Path -LiteralPath $outFile) { Remove-Item -LiteralPath $outFile -Force }
        $env:EDEN_DSMOD_CMD = $CmdFile
    }
    if ($Probe) {
        $probeProc = Start-Process -FilePath "python" -ArgumentList @("scripts/probe_1_1_live.py", "--attach") -WorkingDirectory $RepoRoot -PassThru -NoNewWindow
        Write-Host "==> Started background HEAP probe (PID=$($probeProc.Id))..." -ForegroundColor Yellow
    }

    $auxFlag = if ($AuxWindow) { "--aux-window" } else { "--aux-virtual" }
    Write-Host "==> Launching eden-cli.exe ($auxFlag, Vulkan, EDEN_DSMOD_NO_GUEST_BRIDGE=1)..." -ForegroundColor Cyan
    & $EdenExe $auxFlag -g $BaseNsp
} finally {
    if ($probeProc -and -not $probeProc.HasExited) {
        Stop-Process -Id $probeProc.Id -Force -ErrorAction SilentlyContinue
    }
    Pop-Location
}
