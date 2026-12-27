# Finds Slipway, the shared base of the program, and offers its build functions. Used by the other scripts.
$repository = Split-Path $PSScriptRoot
# Directory.Build.props chooses in the same way.
$slipway = Join-Path (Split-Path $repository) 'Slipway'
if (-not (Test-Path "$slipway\src\Slipway.Core")) {
    $slipway = "$repository\external\Slipway"
    if (-not (Test-Path "$slipway\src")) {
        if (-not (Test-Path "$repository\.git")) {
            throw "external\Slipway is empty. The source code downloads of GitHub do not contain it. Use: git clone --recurse-submodules https://github.com/xcruell/Tystie.git"
        }
        & git -C $repository submodule update --init
        if ($LASTEXITCODE -ne 0) { throw "Fetching Slipway failed (exit code $LASTEXITCODE)." }
    }
}
. "$slipway\scripts\VisualStudio.ps1"
