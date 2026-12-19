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
    Remove-Item -Force -LiteralPath $pidFile
}

if (-not (Test-Path -LiteralPath $logs)) {
    Write-Host 'No logs directory; nothing to stop.'
    exit 0
}

Stop-FromPidFile -PidFile (Join-Path $logs 'instance.pid') -AllowedPatterns @('FactoryCloud*')
Stop-FromPidFile -PidFile (Join-Path $logs 'server.pid') -AllowedPatterns @('node')
Write-Host 'Instance and signalling server stopped.'
