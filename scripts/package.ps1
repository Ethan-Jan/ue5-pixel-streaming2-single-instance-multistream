param(
    [ValidateSet('Development', 'Shipping')][string]$Config = 'Development',
    [string]$UERoot = '',
    [string]$Map = '/Game/Maps/Factory'
)

. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$ue = Find-UE5Root -Override $UERoot
if (-not $ue) { Fail 'UE 5.9 (or 5.8) not found; install it or set UE_ROOT / pass -UERoot' }

$mapFile = Join-Path $root 'Content\Maps\Factory.umap'
if (-not (Test-Path -LiteralPath $mapFile)) {
    Fail 'Content\Maps\Factory.umap missing. In UE Editor create an Empty Level and save it as Content/Maps/Factory (see docs/windows-setup.md).'
}

$project = Join-Path $root 'PS2MultiStream.uproject'
$outDir = Join-Path $root 'Build'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$uat = Join-Path $ue 'Engine\Build\BatchFiles\RunUAT.bat'

Write-Step "Packaging $Config Win64 via $uat"
& $uat BuildCookRun "-project=$project" -noP4 -platform=Win64 "-clientconfig=$Config" -build -cook -stage -pak -archive "-archivedirectory=$outDir" "-map=$Map"
if ($LASTEXITCODE -ne 0) { Fail "UAT failed with exit code $LASTEXITCODE" }

$exe = Get-Item -LiteralPath (Join-Path $outDir 'Windows\FactoryCloud.exe') -ErrorAction SilentlyContinue
if (-not $exe) {
    $exe = Get-ChildItem -LiteralPath (Join-Path $outDir 'Windows') -Recurse -Filter 'FactoryCloud.exe' -ErrorAction SilentlyContinue |
        Sort-Object FullName | Select-Object -First 1
}
if (-not $exe) { Fail 'Packaged FactoryCloud.exe not found under Build\Windows' }

Set-Content -LiteralPath (Join-Path $outDir 'exe-path.txt') -Value $exe.FullName -Encoding UTF8
Write-Host "Packaged: $($exe.FullName)"
