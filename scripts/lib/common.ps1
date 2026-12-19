Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Get-RepoRoot {
    return (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
}

function Read-JsonFile {
    param([Parameter(Mandatory = $true)][string]$Path)
    return (Get-Content -Raw -Encoding UTF8 -LiteralPath $Path | ConvertFrom-Json)
}

function Get-SessionsConfig {
    param([string]$RepoRoot = '')
    if ([string]::IsNullOrWhiteSpace($RepoRoot)) { $RepoRoot = Get-RepoRoot }
    return (Read-JsonFile -Path (Join-Path $RepoRoot 'Config\sessions.json'))
}

function Find-UE5Root {
    param([string]$Override = '')
    $candidates = @()
    if (-not [string]::IsNullOrWhiteSpace($Override)) { $candidates += $Override }
    if (-not [string]::IsNullOrWhiteSpace($env:UE_ROOT)) { $candidates += $env:UE_ROOT }
    $candidates += 'C:\Program Files\Epic Games\UE_5.9'
    $candidates += 'D:\UEReal\UE_5.9'
    $candidates += 'C:\Program Files\Epic Games\UE_5.8'
    foreach ($candidate in $candidates) {
        $uat = Join-Path $candidate 'Engine\Build\BatchFiles\RunUAT.bat'
        if (Test-Path -LiteralPath $uat) { return $candidate }
    }
    return $null
}

function Write-Step {
    param([string]$Message)
    Write-Host "==> $Message"
}

function Fail {
    param([string]$Message)
    Write-Host "ERROR: $Message" -ForegroundColor Red
    exit 1
}
