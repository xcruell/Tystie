# A comment
<#
.SYNOPSIS
Documentation
#>
param([string]$Name = 'Tystie', [switch]$Force)

function Get-Greeting {
    $text = "Hello $Name"
    foreach ($number in 1..3) {
        Write-Host $text -ForegroundColor Green
    }
    @"
Several "lines"
"@
}
Get-ChildItem | Where-Object { $_.Length -gt 1KB }
