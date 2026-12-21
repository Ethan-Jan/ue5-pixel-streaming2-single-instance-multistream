# M3 打包：用 UAT BuildCookRun 产出 Win64 可执行文件，并记录其路径到 Build\exe-path.txt。
# exe 名由 Source\FactoryCloud.Target.cs 决定（FactoryCloud.exe），与 .uproject 文件名无关。
param(
    [ValidateSet('Development', 'Shipping')][string]$Config = 'Development',
    [string]$UERoot = '',
    [string]$Map = '/Game/Maps/Factory'
)

. "$PSScriptRoot\lib\common.ps1"

$root = Get-RepoRoot
$ue = Find-UE5Root -Override $UERoot
if (-not $ue) { Fail 'UE 5.9 (or 5.8) not found via Epic Launcher registry; set UE_ROOT or pass -UERoot' }

# 预览关卡必须存在：其中放置了场景 Actor 与两盏方向光。
$mapFile = Join-Path $root 'Content\Maps\Factory.umap'
if (-not (Test-Path -LiteralPath $mapFile)) {
    Fail 'Content\Maps\Factory.umap missing. In UE Editor create an Empty Level and save it as Content/Maps/Factory (see docs/windows-setup.md).'
}

$project = Join-Path $root 'PS2MultiStream.uproject'
$outDir = Join-Path $root 'Build'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$uat = Join-Path $ue 'Engine\Build\BatchFiles\RunUAT.bat'

# -build -cook -stage -pak -archive 一次完成编译、烘焙、暂存与归档。
Write-Step "Packaging $Config Win64 via $uat"
& $uat BuildCookRun "-project=$project" -noP4 -platform=Win64 "-clientconfig=$Config" -build -cook -stage -pak -archive "-archivedirectory=$outDir" "-map=$Map"
if ($LASTEXITCODE -ne 0) { Fail "UAT failed with exit code $LASTEXITCODE" }

# 先在默认位置找产物，找不到再递归搜索，兼容不同 UE 版本的归档目录布局。
$exe = Get-Item -LiteralPath (Join-Path $outDir 'Windows\FactoryCloud.exe') -ErrorAction SilentlyContinue
if (-not $exe) {
    $exe = Get-ChildItem -LiteralPath (Join-Path $outDir 'Windows') -Recurse -Filter 'FactoryCloud.exe' -ErrorAction SilentlyContinue |
        Sort-Object FullName | Select-Object -First 1
}
if (-not $exe) { Fail 'Packaged FactoryCloud.exe not found under Build\Windows' }

Set-Content -LiteralPath (Join-Path $outDir 'exe-path.txt') -Value $exe.FullName -Encoding UTF8
Write-Host "Packaged: $($exe.FullName)"
