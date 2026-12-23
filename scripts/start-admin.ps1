# 启动开发机后管服务：用官方 setup-infra 下载的便携 Node 跑 admin\server.mjs。
. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$cfg = Get-SessionsConfig -RepoRoot $root
# 端口唯一来源是 Config/sessions.json 的 admin.port；不提供 -Port 覆盖（server.mjs 也只读该配置）。
$AdminPort = [int]$cfg.admin.port

$node = Join-Path $root 'third_party\PixelStreamingInfrastructure\SignallingWebServer\platform_scripts\cmd\node\node.exe'
$entry = Join-Path $root 'admin\server.mjs'
foreach ($required in @($node, $entry)) {
    if (-not (Test-Path -LiteralPath $required)) { Fail "Missing $required; run scripts\setup-infra.ps1 first" }
}

$logs = Join-Path $root 'logs'
New-Item -ItemType Directory -Force -Path $logs | Out-Null
$pidFile = Join-Path $logs 'admin.pid'
if (Test-Path -LiteralPath $pidFile) {
    $oldPid = [int](Get-Content -Raw -LiteralPath $pidFile)
    $old = Get-Process -Id $oldPid -ErrorAction SilentlyContinue
    if ($old -and $old.ProcessName -eq 'node') { Fail "Admin server already running (pid $oldPid). Stop it first." }
    Remove-Item -Force -LiteralPath $pidFile
}

$outLog = Join-Path $logs 'admin.out.log'
$errLog = Join-Path $logs 'admin.err.log'
# 仅监听环回；server.mjs 内部也固定 127.0.0.1。
$proc = Start-Process -FilePath $node -ArgumentList @($entry) -WorkingDirectory $root -RedirectStandardOutput $outLog -RedirectStandardError $errLog -WindowStyle Hidden -PassThru
Set-Content -LiteralPath $pidFile -Value $proc.Id -Encoding ASCII

$ok = $false
for ($i = 0; $i -lt 20; $i++) {
    Start-Sleep -Milliseconds 500
    if ($proc.HasExited) { break }
    $ok = Test-NetConnection -ComputerName 127.0.0.1 -Port $AdminPort -InformationLevel Quiet -WarningAction SilentlyContinue
    if ($ok) { break }
}
if (-not $ok) {
    Get-Content -LiteralPath $errLog -ErrorAction SilentlyContinue | Select-Object -Last 20
    Fail "Admin server did not listen on $AdminPort; see logs\admin.err.log"
}
Write-Host "Admin server running (pid $($proc.Id)): http://127.0.0.1:$AdminPort/admin.html"
