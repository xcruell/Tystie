# Restores the NuGet packages and builds Tystie for x64.
# Usage: powershell -ExecutionPolicy Bypass -File build.ps1 [-Configuration Release]
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug'
)

$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\scripts\Slipway.ps1"

Invoke-MSBuild -Project "$PSScriptRoot\src\Tystie.App\Tystie.App.vcxproj" -Configuration $Configuration
Write-Host "Build succeeded ($Configuration)." -ForegroundColor Green
