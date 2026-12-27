# Builds Tystie and starts it.
# Usage: powershell -ExecutionPolicy Bypass -File run.ps1 [-Configuration Release]
param(
    [ValidateSet('Debug', 'Release')]
    [string]$Configuration = 'Debug'
)

$ErrorActionPreference = 'Stop'
& "$PSScriptRoot\build.ps1" -Configuration $Configuration

Start-Process -FilePath "$PSScriptRoot\build\$Configuration\Tystie.App\Tystie.exe"
