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

# 枚举注册表登记的 UE 安装目录（Launcher 安装与源码编译安装），按版本偏好排序。
function Get-RegisteredUERoots {
    param([string]$PreferredVersion = '')

    # 从 Epic Launcher 的注册表登记项读取已安装引擎目录，不假设任何盘符或安装位置。
    # HKLM\SOFTWARE\EpicGames\Unreal Engine\<版本> 下 InstalledDirectory 为安装根目录。
    $entries = @()
    # 同时检查 64/32 位注册表视图，兼容不同安装器写入的位置。
    $launcherKeys = @(
        'HKLM:\SOFTWARE\EpicGames\Unreal Engine',
        'HKLM:\SOFTWARE\WOW6432Node\EpicGames\Unreal Engine'
    )
    foreach ($launcherKey in $launcherKeys) {
        if (Test-Path -LiteralPath $launcherKey) {
            foreach ($versionKey in (Get-ChildItem -LiteralPath $launcherKey -ErrorAction SilentlyContinue)) {
                $props = Get-ItemProperty -LiteralPath $versionKey.PSPath -ErrorAction SilentlyContinue
                if ($props -and $props.PSObject.Properties.Name -contains 'InstalledDirectory') {
                    $entries += [pscustomobject]@{ Version = $versionKey.PSChildName; Path = $props.InstalledDirectory }
                }
            }
        }
    }

    # 源码编译/自定义安装由 HKCU\Software\Epic Games\Unreal Engine\Builds 以 GUID -> 路径登记。
    $buildsKey = 'HKCU:\Software\Epic Games\Unreal Engine\Builds'
    if (Test-Path -LiteralPath $buildsKey) {
        $props = Get-ItemProperty -LiteralPath $buildsKey -ErrorAction SilentlyContinue
        if ($props) {
            foreach ($name in $props.PSObject.Properties.Name) {
                if ($name -like 'PS*') { continue }
                $entries += [pscustomobject]@{ Version = $name; Path = $props.$name }
            }
        }
    }

    # 优先使用与 .uproject EngineAssociation 相同的版本，其余按版本号降序兜底。
    $ordered = @()
    if (-not [string]::IsNullOrWhiteSpace($PreferredVersion)) {
        $ordered += @($entries | Where-Object { $_.Version -eq $PreferredVersion })
    }
    $ordered += @($entries | Where-Object { $_.Version -ne $PreferredVersion } | Sort-Object -Property Version -Descending)
    return $ordered
}

function Find-UE5Root {
    param([string]$Override = '')

    # 优先级：显式 -UERoot / UE_ROOT > 注册表登记的引擎安装目录。
    # 任何候选都必须含 RunUAT.bat 才算有效；找不到时返回 $null 由调用方提示用户指定路径。
    $candidates = @()
    if (-not [string]::IsNullOrWhiteSpace($Override)) { $candidates += $Override }
    if (-not [string]::IsNullOrWhiteSpace($env:UE_ROOT)) { $candidates += $env:UE_ROOT }

    $preferredVersion = ''
    $projectFile = Join-Path (Get-RepoRoot) 'PS2MultiStream.uproject'
    if (Test-Path -LiteralPath $projectFile) {
        $project = Read-JsonFile -Path $projectFile
        if ($project.PSObject.Properties.Name -contains 'EngineAssociation') {
            $preferredVersion = [string]$project.EngineAssociation
        }
    }
    foreach ($entry in (Get-RegisteredUERoots -PreferredVersion $preferredVersion)) {
        $candidates += $entry.Path
    }

    foreach ($candidate in $candidates) {
        if ([string]::IsNullOrWhiteSpace($candidate)) { continue }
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
