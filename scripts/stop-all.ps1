# 按 logs 下的 pid 文件停止 UE 实例与信令服务器；先校验进程名再 kill，避免误杀。
. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$logs = Join-Path $root 'logs'

# 单个 pid 文件的处理逻辑：进程名匹配白名单才 Stop-Process，随后删除 pid 文件。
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

# UE 进程名来自打包产物 FactoryCloud.exe；信令服务器进程名为 node。
Stop-FromPidFile -PidFile (Join-Path $logs 'instance.pid') -AllowedPatterns @('FactoryCloud*')
Stop-FromPidFile -PidFile (Join-Path $logs 'server.pid') -AllowedPatterns @('node')
Write-Host 'Instance and signalling server stopped.'
