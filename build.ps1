[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string]$CcsRoot,
    [Parameter(Mandatory)]
    [string]$SdkRoot,
    [string]$CompilerPath,
    [string]$SysConfigPath
)

$ErrorActionPreference = 'Stop'
$CcsRoot = (Resolve-Path -LiteralPath $CcsRoot).ProviderPath
$SdkRoot = (Resolve-Path -LiteralPath $SdkRoot).ProviderPath
if (Test-Path -LiteralPath (Join-Path $CcsRoot 'ccs\ccs_base') -PathType Container) {
    $CcsRoot = Join-Path $CcsRoot 'ccs'
}

if (!$CompilerPath) {
    $CompilerPath = Get-ChildItem -LiteralPath (Join-Path $CcsRoot 'tools\compiler') -Filter tiarmclang.exe -File -Recurse -ErrorAction SilentlyContinue |
        Select-Object -First 1 -ExpandProperty FullName
}
if (!$SysConfigPath) {
    $SysConfigPath = Get-ChildItem -LiteralPath (Join-Path $CcsRoot 'utils') -Filter sysconfig_cli.bat -File -Recurse -ErrorAction SilentlyContinue |
        Select-Object -First 1 -ExpandProperty FullName
}
if (!$CompilerPath -or !$SysConfigPath) {
    throw 'TI Arm Clang or SysConfig was not found. Check the CCS path or specify -CompilerPath and -SysConfigPath.'
}

$compiler = Get-Item -LiteralPath $CompilerPath
$sysconfig = Get-Item -LiteralPath $SysConfigPath
$product = Join-Path $SdkRoot '.metadata\product.json'
$startup = Join-Path $SdkRoot 'source\ti\devices\msp\m0p\startup_system_files\ticlang\startup_mspm0g350x_ticlang.c'
if (!(Test-Path -LiteralPath $product -PathType Leaf) -or !(Test-Path -LiteralPath $startup -PathType Leaf)) {
    throw 'Check -SdkRoot. It must contain .metadata\product.json and the MSPM0G350x TI Arm Clang startup file.'
}

function Invoke-TiTool([string]$Executable, [string[]]$Arguments) {
    & $Executable @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Executable failed with exit code $LASTEXITCODE." }
}

$stage = Join-Path $PSScriptRoot ('shadow-pet-build-' + [guid]::NewGuid().ToString('N'))
$sdkSource = (Join-Path $SdkRoot 'source').Replace('\', '/')
$compilerLib = (Join-Path $compiler.Directory.Parent.FullName 'lib').Replace('\', '/')
$options = @(
    '-I.', '@device.opt', "-I$sdkSource/third_party/CMSIS/Core/Include", "-I$sdkSource",
    '-mcpu=cortex-m0plus', '-march=thumbv6m', '-mfloat-abi=soft', '-mthumb',
    '-O2', '-g', '-Wall', '-Wextra', '-DSHADOW_PET_TJC', '-DSHADOW_PET_HCSR04'
)
$firmwareName = 'shadow_pet_hcsr04_petting'
$modules = @('main', 'pet', 'ti_msp_dl_config', 'tjc', 'breath', 'hcsr04', 'presence')
$elf = "$firmwareName.out"
$map = "$firmwareName.map"

New-Item -ItemType Directory -Path $stage | Out-Null
Push-Location -LiteralPath $stage
try {
    Copy-Item -Path (Join-Path $PSScriptRoot 'firmware\*') -Destination $stage
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'ccs\device_linker.cmd') -Destination $stage
    Invoke-TiTool $sysconfig.FullName @('--compiler', 'ticlang', '--product', $product, '--output', '.', 'shadow_pet.syscfg')
    $objects = foreach ($module in $modules) {
        Invoke-TiTool $compiler.FullName ($options + @('-c', "$module.c", '-o', "$module.obj"))
        "$module.obj"
    }
    Invoke-TiTool $compiler.FullName ($options + @('-c', $startup, '-o', 'startup.obj'))
    Invoke-TiTool $compiler.FullName (@('-Wl,-u,_c_int00') + $objects + @(
        'startup.obj', '-ldevice.cmd.genlibs', "-L$sdkSource", '-L.', 'device_linker.cmd',
        "-Wl,-m,$map", '-Wl,--rom_model', '-Wl,--warn_sections', "-L$compilerLib", '-llibc.a', '-o', $elf
    ))
    $output = Join-Path $PSScriptRoot 'build'
    New-Item -ItemType Directory -Path $output -Force | Out-Null
    Copy-Item -LiteralPath $elf, $map -Destination $output -Force
    Write-Output "Firmware: $(Join-Path $output $elf)"
} finally {
    Pop-Location
    $resolvedStage = (Resolve-Path -LiteralPath $stage).ProviderPath
    $resolvedRoot = (Resolve-Path -LiteralPath $PSScriptRoot).ProviderPath
    if ((Split-Path -Parent $resolvedStage) -ieq $resolvedRoot -and
        (Split-Path -Leaf $resolvedStage) -match '^shadow-pet-build-[a-f0-9]{32}$') {
        Remove-Item -LiteralPath $resolvedStage -Recurse -Force
    }
}

