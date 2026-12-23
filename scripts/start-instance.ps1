# 启动唯一一个 UE 进程，并用 -FactoryStreamIds 把 N 路独立流的槽位传进去。
# 一个进程 = 多个 StreamId = 多路独立视角；不是每用户起一个进程。
param(
    [int]$Streams = 0,
    [ValidateSet('Low', 'Medium')][string]$Quality = '',
    [int]$ResX = 0,
    [int]$ResY = 0,
    [int]$Fps = 0,
    [string]$SignallingUrl = '',
    [string]$ExePath = ''
)

. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
# 未显式传参时，路数/分辨率/帧率/信令地址从 Config\sessions.json 取默认值。
$cfg = Get-SessionsConfig -RepoRoot $root
if ($Streams -eq 0) { $Streams = [int]$cfg.instance.streams }
if ($ResX -eq 0) { $ResX = [int]$cfg.instance.width }
if ($ResY -eq 0) { $ResY = [int]$cfg.instance.height }
if ($Fps -eq 0) { $Fps = [int]$cfg.instance.fps }
if ([string]::IsNullOrWhiteSpace($Quality)) { $Quality = [string]$cfg.instance.quality }
# 8 组出生点序列化为 x,y,z|...；lookAt 为 x,y,z，UE 侧解析并做有限值校验。
$spawnArg = (@($cfg.spawnPoints | ForEach-Object { "$($_.x),$($_.y),$($_.z)" }) -join '|')
$lookAtArg = (@($cfg.instance.lookAt) -join ',')
if ($Streams -lt 1 -or $Streams -gt $cfg.streams.Count) {
    Fail "Streams must be between 1 and $($cfg.streams.Count) (configured slots in Config\sessions.json)"
}
if ([string]::IsNullOrWhiteSpace($SignallingUrl)) {
    $SignallingUrl = "ws://127.0.0.1:$([int]$cfg.server.streamerPort)"
}
# 取前 N 个槽位 ID，交给 UE 侧校验后逐个 CreateStreamer。
$slotIds = @($cfg.streams | Select-Object -First $Streams | ForEach-Object { $_.id })

if ([string]::IsNullOrWhiteSpace($ExePath)) {
    $exeFile = Join-Path $root 'Build\exe-path.txt'
    if (Test-Path -LiteralPath $exeFile) {
        $ExePath = (Get-Content -Raw -LiteralPath $exeFile).Trim()
    }
}
if ([string]::IsNullOrWhiteSpace($ExePath) -or -not (Test-Path -LiteralPath $ExePath)) {
    Fail 'Packaged UE executable not found. Run scripts\package.ps1 first or pass -ExePath.'
}

$logs = Join-Path $root 'logs'
New-Item -ItemType Directory -Force -Path $logs | Out-Null
$pidFile = Join-Path $logs 'instance.pid'
if (Test-Path -LiteralPath $pidFile) {
    $oldPid = [int](Get-Content -Raw -LiteralPath $pidFile)
    if (Get-Process -Id $oldPid -ErrorAction SilentlyContinue) { Fail "UE instance already running (pid $oldPid). Run stop-all.ps1 first." }
    Remove-Item -Force -LiteralPath $pidFile
}

$outLog = Join-Path $logs 'instance.out.log'
$errLog = Join-Path $logs 'instance.err.log'
# -RenderOffScreen / -Unattended 保证无人值守时采集不被最小化打断。
$argsList = @(
    "-FactoryStreams=$Streams",
    "-FactoryStreamIds=$($slotIds -join ',')",
    "-FactorySignallingURL=$SignallingUrl",
    "-FactoryResX=$ResX",
    "-FactoryResY=$ResY",
    "-FactoryFps=$Fps",
    "-FactoryQuality=$Quality",
    "-FactorySpawnPoints=$spawnArg",
    "-FactoryLookAt=$lookAtArg",
    '-RenderOffScreen',
    '-Unattended',
    '-windowed',
    "-ResX=$ResX",
    "-ResY=$ResY"
)
$proc = Start-Process -FilePath $ExePath -ArgumentList $argsList -WorkingDirectory (Split-Path -Parent $ExePath) -RedirectStandardOutput $outLog -RedirectStandardError $errLog -WindowStyle Hidden -PassThru
Set-Content -LiteralPath $pidFile -Value $proc.Id -Encoding ASCII
Write-Host "Started ONE UE instance (pid $($proc.Id)) with $Streams independent streams -> $SignallingUrl"
Write-Host "Slots: $($slotIds -join ', '); quality=$Quality ${ResX}x${ResY}@${Fps}"
