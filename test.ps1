# Builds the Core tests with AddressSanitizer and runs them.
# Usage: powershell -ExecutionPolicy Bypass -File test.ps1
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\scripts\Slipway.ps1"

Invoke-MSBuild -Project "$PSScriptRoot\tests\Tystie.Core.Tests\Tystie.Core.Tests.vcxproj" `
    -Configuration 'Debug' -Properties '-p:UseAsan=true'

$installation = Get-VisualStudioPath
$vstest = Join-Path $installation 'Common7\IDE\Extensions\TestPlatform\vstest.console.exe'
if (-not (Test-Path $vstest)) { throw "vstest.console.exe not found: $vstest" }

# The test host is not built by us, so it has to find the AddressSanitizer runtime through PATH.
$toolset = (Get-Content (Join-Path $installation 'VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt') -TotalCount 1).Trim()
$env:PATH = (Join-Path $installation "VC\Tools\MSVC\$toolset\bin\Hostx64\x64") + ";$env:PATH"

& $vstest "$PSScriptRoot\build\Debug-asan\Tystie.Core.Tests\Tystie.Core.Tests.dll" /Platform:x64 "/ResultsDirectory:$PSScriptRoot\build\TestResults"
if ($LASTEXITCODE -ne 0) { throw "Tests failed (exit code $LASTEXITCODE)." }
