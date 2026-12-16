param(
    [string]$StreamId = ''
)

. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$logs = Join-Path $root 'logs'

function Stop-FromPidFile {
    param([string]$PidFile, [string[]]$AllowedPatterns)
    if (-not (Test-Path -LiteralPath $PidFile)) { return }
    $procId = [int](Get-Content -Raw -LiteralPath $PidFile)
    $p = Get-Process -Id $procId -ErrorAction SilentlyContinue
    if ($p) {
        $allowed = $false
        foreach ($pattern in $AllowedPatterns) {
            if ($p.ProcessName -like $pattern) { $allowed = $true }
        }
        if ($allowed) {
            Stop-Process -Id $procId -Force
            Write-Host "Stopped $($p.ProcessName) pid $procId"
        } else {
            Write-Warning "Skipping pid $procId : process '$($p.ProcessName)' does not match $($AllowedPatterns -join '/')"
        }
    }
    Remove-Item -Force -LiteralPath $PidFile
}

if (-not (Test-Path -LiteralPath $logs)) {
    Write-Host 'No logs directory; nothing to stop.'
    exit 0
}

if (-not [string]::IsNullOrWhiteSpace($StreamId)) {
    $streamPid = Join-Path $logs "stream-$StreamId.pid"
    if (-not (Test-Path -LiteralPath $streamPid)) { Fail "No pid file for stream $StreamId" }
    Stop-FromPidFile -PidFile $streamPid -AllowedPatterns @('FactoryCloud*')
} else {
    Get-ChildItem -LiteralPath $logs -Filter 'stream-*.pid' -ErrorAction SilentlyContinue | ForEach-Object {
        Stop-FromPidFile -PidFile $_.FullName -AllowedPatterns @('FactoryCloud*')
    }
    Stop-FromPidFile -PidFile (Join-Path $logs 'server.pid') -AllowedPatterns @('node')
    Write-Host 'All stopped.'
}
