<#
.SYNOPSIS
    Launch interactive Eden Duo (eden-cli.exe) with the companion popup window (--aux-window)
    for Donkey Kong Country: Tropical Freeze.
#>
[CmdletBinding()]
param(
    [switch]$Probe,
    [switch]$EnableCmd,
    [switch]$EnableTas
)

$ErrorActionPreference = "Stop"
& (Join-Path $PSScriptRoot "launch_interactive.ps1") -AuxWindow -Probe:$Probe -EnableCmd:$EnableCmd -EnableTas:$EnableTas
