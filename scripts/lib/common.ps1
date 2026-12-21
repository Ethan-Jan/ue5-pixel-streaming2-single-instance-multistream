# PowerShell 公共库：仓库定位、JSON 配置读取、UE 安装目录探测、日志与失败退出。
# 供 scripts/ 下所有脚本点号加载；失败统一打印 ERROR 并以非零码退出。
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

# 由 scripts/lib 目录反推仓库根目录。
function Get-RepoRoot {
    return (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
}

function Read-JsonFile {
    param([Parameter(Mandatory = $true)][string]$Path)
    return (Get-Content -Raw -Encoding UTF8 -LiteralPath $Path | ConvertFrom-Json)
}

# 读取 Config\sessions.json（端口、默认路数/分辨率/帧率、工位槽位）。
function Get-SessionsConfig {
    param([string]$RepoRoot = '')
    if ([string]::IsNullOrWhiteSpace($RepoRoot)) { $RepoRoot = Get-RepoRoot }
    return (Read-JsonFile -Path (Join-Path $RepoRoot 'Config\sessions.json'))
}

# 依次探测 -UERoot 覆盖值、UE_ROOT 环境变量与常见安装路径；以 RunUAT.bat 存在为准。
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

# 统一失败出口：不静默重试，直接终止脚本。
function Fail {
    param([string]$Message)
    Write-Host "ERROR: $Message" -ForegroundColor Red
    exit 1
}
