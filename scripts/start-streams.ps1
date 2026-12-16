param(
    [int]$Count = 2,
    [ValidateSet('Low', 'Medium')][string]$Quality = 'Medium',
    [int]$ResX = 1280,
    [int]$ResY = 720,
    [int]$Fps = 30,
    [int]$LaunchDelaySec = 8
)

. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$cfg = Get-SessionsConfig -RepoRoot $root
if ($Count -lt 1 -or $Count -gt $cfg.streams.Count) {
    Fail "Count must be between 1 and $($cfg.streams.Count) (configured streams)"
}

$smi = Get-Command nvidia-smi -ErrorAction SilentlyContinue
if ($smi) {
    $line = (& nvidia-smi --query-gpu=memory.total,memory.used --format=csv,noheader,nounits | Select-Object -First 1)
    $parts = $line -split ','
    $totalMB = [int]$parts[0].Trim()
    $usedMB = [int]$parts[1].Trim()
    $freeMB = $totalMB - $usedMB
    $needMB = 2048 * $Count
    if ($freeMB -lt $needMB) {
        Write-Warning "VRAM free ${freeMB}MB < estimated ${needMB}MB for $Count streams; consider -Quality Low, fewer streams, or another GPU node"
    }
}

$freeRamGB = [math]::Round((Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory / 1MB, 1)
if ($freeRamGB -lt (4 * $Count)) {
    Write-Warning "Free RAM ${freeRamGB}GB < estimated $(4 * $Count)GB for $Count streams"
}

for ($i = 0; $i -lt $Count; $i++) {
    $id = $cfg.streams[$i].id
    & (Join-Path $PSScriptRoot 'start-stream.ps1') -StreamId $id -Quality $Quality -ResX $ResX -ResY $ResY -Fps $Fps
    if ($LASTEXITCODE -ne 0) { Fail "Failed to start stream $id" }
    if ($i -lt ($Count - 1)) { Start-Sleep -Seconds $LaunchDelaySec }
}

$ids = @($cfg.streams | Select-Object -First $Count | ForEach-Object { $_.id })
Write-Host "Started $Count stream(s): $($ids -join ', ')"
