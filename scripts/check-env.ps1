. "$PSScriptRoot\lib\common.ps1"

$failed = $false

function Report {
    param([string]$Name, [bool]$Ok, [string]$Detail)
    if ($Ok) {
        Write-Host "PASS  $Name : $Detail"
    } else {
        Write-Host "FAIL  $Name : $Detail" -ForegroundColor Red
        $script:failed = $true
    }
}

$ue = Find-UE5Root
if ($ue) { $ueDetail = $ue } else { $ueDetail = 'not found; install UE 5.9 or set UE_ROOT' }
Report 'UE 5.9 (or 5.8)' ($null -ne $ue) $ueDetail
if ($ue) {
    $uat = Join-Path $ue 'Engine\Build\BatchFiles\RunUAT.bat'
    Report 'RunUAT.bat' (Test-Path -LiteralPath $uat) $uat
    $ps2Plugin = Join-Path $ue 'Engine\Plugins\Media\PixelStreaming2\PixelStreaming2.uplugin'
    Report 'PixelStreaming2 plugin' (Test-Path -LiteralPath $ps2Plugin) $ps2Plugin
}

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsPath = ''
if (Test-Path -LiteralPath $vswhere) {
    $vsPath = (& $vswhere -latest -products Microsoft.VisualStudio.Product.BuildTools Microsoft.VisualStudio.Product.Community Microsoft.VisualStudio.Product.Professional Microsoft.VisualStudio.Product.Enterprise -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1)
}
if ([string]::IsNullOrWhiteSpace($vsPath)) { $vsDetail = 'not found; install VS 2022 with game-dev C++ workload' } else { $vsDetail = $vsPath }
Report 'Visual Studio C++ tools' (-not [string]::IsNullOrWhiteSpace($vsPath)) $vsDetail

$gitCmd = Get-Command git -ErrorAction SilentlyContinue
if ($gitCmd) { $gitDetail = $gitCmd.Source } else { $gitDetail = 'not found' }
Report 'Git' ($null -ne $gitCmd) $gitDetail

$smi = Get-Command nvidia-smi -ErrorAction SilentlyContinue
$gpuInfo = 'not found'
if ($smi) {
    $gpuInfo = (& nvidia-smi --query-gpu=name,memory.total --format=csv,noheader | Select-Object -First 1)
}
Report 'NVIDIA GPU' ($null -ne $smi) $gpuInfo

$ramGB = [math]::Round((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB, 1)
Report 'RAM >= 24GB' ($ramGB -ge 24) "$ramGB GB"

$freeGB = [math]::Round((Get-PSDrive -Name C).Free / 1GB, 1)
Report 'C: free >= 150GB' ($freeGB -ge 150) "$freeGB GB"

if ($failed) {
    Write-Host 'ENV CHECK FAILED' -ForegroundColor Red
    exit 1
}
Write-Host 'ENV OK'
