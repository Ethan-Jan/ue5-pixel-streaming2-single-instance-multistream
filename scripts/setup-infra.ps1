. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$infra = Join-Path $root 'third_party\PixelStreamingInfrastructure'
$branch = 'UE5.8'

if (-not (Test-Path -LiteralPath (Join-Path $infra '.git'))) {
    Write-Step "Cloning PixelStreamingInfrastructure ($branch)"
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $infra) | Out-Null
    & git clone --depth 1 --branch $branch https://github.com/EpicGames/PixelStreamingInfrastructure.git $infra
    if ($LASTEXITCODE -ne 0) { Fail 'git clone failed (check GitHub access on this machine)' }
}

Write-Step 'Running official setup.bat --build (downloads portable Node v22.14.0, installs deps, builds frontend)'
Push-Location (Join-Path $infra 'SignallingWebServer\platform_scripts\cmd')
try {
    & cmd /c 'setup.bat --build'
    if ($LASTEXITCODE -ne 0) { Fail 'official setup.bat --build failed' }
} finally {
    Pop-Location
}

$sws = Join-Path $infra 'SignallingWebServer'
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

$www = Join-Path $sws 'www'
if (-not (Test-Path -LiteralPath (Join-Path $www 'player.html'))) { Fail "Frontend build missing: $www\player.html" }

Write-Step 'Copying entry page into SignallingWebServer\www'
Copy-Item -Force -LiteralPath (Join-Path $root 'web\index.html') -Destination (Join-Path $www 'index.html')
Copy-Item -Force -LiteralPath (Join-Path $root 'web\app.js') -Destination (Join-Path $www 'app.js')
Copy-Item -Force -LiteralPath (Join-Path $root 'Config\sessions.json') -Destination (Join-Path $www 'sessions.json')

Write-Host 'Infra ready.'
