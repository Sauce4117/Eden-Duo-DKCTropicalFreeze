<#
.SYNOPSIS
    Build, verify, and launch the TropicalFreeze v0.4.0 Eden Duo companion popup for testing.
#>
[CmdletBinding()]
param(
    [switch]$SkipBuild,
    [switch]$Probe,
    [switch]$EnableCmd,
    [switch]$EnableTas,
    [switch]$Stage200Pct
)

$ErrorActionPreference = "Stop"

if (-not $SkipBuild) {
    Write-Host "==> Building Windows QA DLL & running Visual QA (v0.4.0)..." -ForegroundColor Cyan
    & python (Join-Path $PSScriptRoot "run_visual_qa.py")
    if ($LASTEXITCODE -ne 0) {
        throw "run_visual_qa.py failed with exit code $LASTEXITCODE"
    }
}

Write-Host "==> Launching Eden Duo companion window (TropicalFreeze-0.4.0)..." -ForegroundColor Cyan
& (Join-Path $PSScriptRoot "launch_interactive.ps1") `
    -AuxWindow `
    -Probe:$Probe `
    -EnableCmd:$EnableCmd `
    -EnableTas:$EnableTas `
    -Stage200Pct:$Stage200Pct
