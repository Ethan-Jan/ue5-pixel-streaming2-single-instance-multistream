param(
    [Parameter(Mandatory = $true)][string]$StreamId,
    [string]$SignallingUrl = '',
    [ValidateSet('Low', 'Medium')][string]$Quality = 'Medium',
    [int]$ResX = 1280,
    [int]$ResY = 720,
    [int]$Fps = 30,
    [string]$ExePath = ''
)

. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$cfg = Get-SessionsConfig -RepoRoot $root
$knownIds = @($cfg.streams | ForEach-Object { $_.id })
if ($knownIds -notcontains $StreamId) {
    Fail "Unknown StreamId '$StreamId'. Known: $($knownIds -join ', ')"
}

if ([string]::IsNullOrWhiteSpace($SignallingUrl)) {
    $SignallingUrl = "ws://127.0.0.1:$([int]$cfg.server.streamerPort)"
}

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
$pidFile = Join-Path $logs "stream-$StreamId.pid"
if (Test-Path -LiteralPath $pidFile) {
    $oldPid = [int](Get-Content -Raw -LiteralPath $pidFile)
    if (Get-Process -Id $oldPid -ErrorAction SilentlyContinue) { Fail "Stream $StreamId already running (pid $oldPid)" }
    Remove-Item -Force -LiteralPath $pidFile
}

$outLog = Join-Path $logs "stream-$StreamId.out.log"
$errLog = Join-Path $logs "stream-$StreamId.err.log"
$argsList = @(
    "-PixelStreamingSignallingURL=$SignallingUrl",
    "-PixelStreamingID=$StreamId",
    '-RenderOffScreen',
    '-Unattended',
    '-windowed',
    "-ResX=$ResX",
    "-ResY=$ResY",
    "-FactoryQuality=$Quality",
    "-FactoryFps=$Fps"
)
$proc = Start-Process -FilePath $ExePath -ArgumentList $argsList -WorkingDirectory (Split-Path -Parent $ExePath) -RedirectStandardOutput $outLog -RedirectStandardError $errLog -WindowStyle Hidden -PassThru
Set-Content -LiteralPath $pidFile -Value $proc.Id -Encoding ASCII
Write-Host "Started stream $StreamId (pid $($proc.Id)) -> $SignallingUrl quality=$Quality ${ResX}x${ResY}@${Fps}"
