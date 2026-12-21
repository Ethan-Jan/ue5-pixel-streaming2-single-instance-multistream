# M2 准备官方 Pixel Streaming 基础设施：克隆 UE5.8 分支、构建信令与前端、放入口页。
# 官方源码零改动；唯一写入官方 www 目录的是本仓库的静态入口页与会话配置。
. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$infra = Join-Path $root 'third_party\PixelStreamingInfrastructure'
$branch = 'UE5.8'
# 官方分支按 UE 版本对齐；本仓库 UE 工程为 5.9，但官方基础设施最高分支仍是 UE5.8。

if (-not (Test-Path -LiteralPath (Join-Path $infra '.git'))) {
    Write-Step "Cloning PixelStreamingInfrastructure ($branch)"
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $infra) | Out-Null
    & git clone --depth 1 --branch $branch https://github.com/EpicGames/PixelStreamingInfrastructure.git $infra
    if ($LASTEXITCODE -ne 0) { Fail 'git clone failed (check GitHub access on this machine)' }
}

# 官方脚本自动下载便携 Node v22.14.0 并构建依赖与前端。
Write-Step 'Running official setup.bat --build (downloads portable Node v22.14.0, installs deps, builds frontend)'
Push-Location (Join-Path $infra 'SignallingWebServer\platform_scripts\cmd')
try {
    & cmd /c 'setup.bat --build'
    if ($LASTEXITCODE -ne 0) { Fail 'official setup.bat --build failed' }
} finally {
    Pop-Location
}

$sws = Join-Path $infra 'SignallingWebServer'
# 若官方 setup 未产出信令入口，则用随附的 npm 再构建一次。
$dist = Join-Path $sws 'dist\index.js'
if (-not (Test-Path -LiteralPath $dist)) {
    Write-Step 'dist\index.js missing; building SignallingWebServer with its bundled npm'
    $nodeDir = Join-Path $sws 'platform_scripts\cmd\node'
    $env:PATH = "$nodeDir;$env:PATH"
    Push-Location $sws
    try {
        & npm run build
        if ($LASTEXITCODE -ne 0) { Fail 'npm run build failed in SignallingWebServer' }
    } finally {
        Pop-Location
    }
}
if (-not (Test-Path -LiteralPath $dist)) { Fail "Signalling server build missing: $dist" }

# 校验前端产物，然后把入口页与 sessions.json 拷进官方静态目录。
$www = Join-Path $sws 'www'
if (-not (Test-Path -LiteralPath (Join-Path $www 'player.html'))) { Fail "Frontend build missing: $www\player.html" }

Write-Step 'Copying entry page into SignallingWebServer\www'
Copy-Item -Force -LiteralPath (Join-Path $root 'web\index.html') -Destination (Join-Path $www 'index.html')
Copy-Item -Force -LiteralPath (Join-Path $root 'web\app.js') -Destination (Join-Path $www 'app.js')
Copy-Item -Force -LiteralPath (Join-Path $root 'Config\sessions.json') -Destination (Join-Path $www 'sessions.json')

Write-Host 'Infra ready.'
