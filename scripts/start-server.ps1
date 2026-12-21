# 启动官方 wilbur 信令服务器（HTTP + WebSocket），并把本仓库入口页挂到官方 www 目录。
# 信令只做撮合，不参与渲染与编码；因此不需要 GPU。
param(
    [int]$PlayerPort = 0,
    [int]$StreamerPort = 0
)

. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$cfg = Get-SessionsConfig -RepoRoot $root
if ($PlayerPort -eq 0) { $PlayerPort = [int]$cfg.server.playerPort }
if ($StreamerPort -eq 0) { $StreamerPort = [int]$cfg.server.streamerPort }

$infra = Join-Path $root 'third_party\PixelStreamingInfrastructure'
$sws = Join-Path $infra 'SignallingWebServer'
$node = Join-Path $sws 'platform_scripts\cmd\node\node.exe'
$serverJs = Join-Path $sws 'dist\index.js'
$www = Join-Path $sws 'www'

# 前置校验：便携 Node、信令入口与官方前端播放器必须已由 setup-infra.ps1 生成。
foreach ($required in @($node, $serverJs, (Join-Path $www 'player.html'))) {
    if (-not (Test-Path -LiteralPath $required)) { Fail "Missing $required; run scripts\setup-infra.ps1 first" }
}

$logs = Join-Path $root 'logs'
New-Item -ItemType Directory -Force -Path $logs | Out-Null
$pidFile = Join-Path $logs 'server.pid'
if (Test-Path -LiteralPath $pidFile) {
    $oldPid = [int](Get-Content -Raw -LiteralPath $pidFile)
    $old = Get-Process -Id $oldPid -ErrorAction SilentlyContinue
    if ($old -and $old.ProcessName -eq 'node') { Fail "Signalling server already running (pid $oldPid). Run stop-all.ps1 first." }
    Remove-Item -Force -LiteralPath $pidFile
}

# 用本仓库入口页覆盖 / 首页；--homepage 仍指向官方 player.html 供 ?StreamerId 使用。
Copy-Item -Force -LiteralPath (Join-Path $root 'web\index.html') -Destination (Join-Path $www 'index.html')
Copy-Item -Force -LiteralPath (Join-Path $root 'web\app.js') -Destination (Join-Path $www 'app.js')
Copy-Item -Force -LiteralPath (Join-Path $root 'Config\sessions.json') -Destination (Join-Path $www 'sessions.json')

$outLog = Join-Path $logs 'signalling.out.log'
$errLog = Join-Path $logs 'signalling.err.log'
# player_port=8080 提供 HTTP 与玩家 WebSocket；streamer_port=8888 供 UE 实例连接。
$argsList = @(
    $serverJs,
    '--serve',
    '--console_messages=verbose',
    '--log_config',
    '--player_port', "$PlayerPort",
    '--streamer_port', "$StreamerPort",
    "--http_root=`"$www`"",
    '--homepage', 'player.html'
)
$proc = Start-Process -FilePath $node -ArgumentList $argsList -WorkingDirectory $sws -RedirectStandardOutput $outLog -RedirectStandardError $errLog -WindowStyle Hidden -PassThru
Set-Content -LiteralPath $pidFile -Value $proc.Id -Encoding ASCII

# 轮询端口直到监听成功，失败时打印日志尾部再退出。
$ok = $false
for ($i = 0; $i -lt 20; $i++) {
    Start-Sleep -Milliseconds 500
    if ($proc.HasExited) { break }
    $ok = Test-NetConnection -ComputerName 127.0.0.1 -Port $PlayerPort -InformationLevel Quiet -WarningAction SilentlyContinue
    if ($ok) { break }
}
if (-not $ok) {
    Write-Host '--- signalling.err.log tail ---'
    Get-Content -LiteralPath $errLog -ErrorAction SilentlyContinue | Select-Object -Last 20
    Write-Host '--- signalling.out.log tail ---'
    Get-Content -LiteralPath $outLog -ErrorAction SilentlyContinue | Select-Object -Last 20
    Fail "Server did not listen on port $PlayerPort; see logs\signalling.out.log and logs\signalling.err.log"
}

$ip = (Get-NetIPAddress -AddressFamily IPv4 -ErrorAction SilentlyContinue |
    Where-Object { $_.IPAddress -notlike '127.*' -and $_.IPAddress -notlike '169.254.*' } |
    Select-Object -First 1).IPAddress
Write-Host "Signalling server running (pid $($proc.Id))"
Write-Host "Local:  http://localhost:$PlayerPort/"
if ($ip) { Write-Host "LAN:    http://${ip}:$PlayerPort/" }
