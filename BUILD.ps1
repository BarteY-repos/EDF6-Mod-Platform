param([ValidateSet('ModPlatform')][string]$Target='ModPlatform')
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSCommandPath
$Loader = Join-Path $Root 'SRC\ModPlatform'
$Build = Join-Path $Root '_BUILD'
$Output = Join-Path $Root 'OUTPUT_MOD_PLATFORM'
$ToolRoot = [string]$env:EDF6_TOOLING_ROOT
if ([string]::IsNullOrWhiteSpace($ToolRoot)) { $ToolRoot = 'D:\EDF\tooling' }
$Zig = [string]$env:EDF6_ZIG
if ([string]::IsNullOrWhiteSpace($Zig)) {
    $Known = Join-Path $ToolRoot 'zig\0.14.1\zig.exe'
    if (Test-Path -LiteralPath $Known -PathType Leaf) { $Zig = $Known }
}
if ([string]::IsNullOrWhiteSpace($Zig)) {$Found=Get-Command 'zig.exe' -ErrorAction SilentlyContinue;if($Found){$Zig=[string]$Found.Source}}
if ([string]::IsNullOrWhiteSpace($Zig) -or -not (Test-Path -LiteralPath $Zig -PathType Leaf)) {throw 'Brak Zig 0.14.1. Ustaw EDF6_ZIG lub umiesc zig.exe w D:\EDF\tooling\zig\0.14.1.'}
New-Item -ItemType Directory -Force -Path $Build | Out-Null
$ModBuild=Join-Path $Build 'Mod';New-Item -ItemType Directory -Force -Path $ModBuild|Out-Null
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $Build 'zig-global-cache';$env:ZIG_LOCAL_CACHE_DIR=Join-Path $Build 'zig-local-cache'
function Invoke-ZigBuild([string]$Name,[string[]]$Arguments){Write-Host "Building $Name...";& $Zig @Arguments;if($LASTEXITCODE -ne 0){throw "$Name failed, exit code $LASTEXITCODE"}}
$Runtime=Join-Path $Loader 'runtime';$Core=Join-Path $Loader 'core';$Generated=Join-Path $Runtime 'generated'
$Common=@('c++','-target','x86_64-windows-gnu','-std=c++20','-O2','-Wall','-Wextra','-U_WIN32_WINNT','-D_WIN32_WINNT=0x0601','-shared')
$WinMM=Join-Path $ModBuild 'winmm.dll'
Invoke-ZigBuild 'winmm.dll' (@($Common)+@('-I',(Join-Path $Runtime 'include'),(Join-Path $Runtime 'src\win32_runtime.cpp'),(Join-Path $Runtime 'asm\cri_hook.S'),(Join-Path $Runtime 'asm\configless_hooks.S'),(Join-Path $Runtime 'asm\mission_pack_compat.S'),(Join-Path $Runtime 'asm\lobby_safety_hooks.S'),(Join-Path $Runtime 'asm\session_hooks.S'),(Join-Path $Runtime 'asm\session_readywait_candidate.S'),(Join-Path $Generated 'winmm_proxy_dynamic.cpp'),(Join-Path $Generated 'winmm_proxy_stubs.S'),(Join-Path $Generated 'winmm_proxy.def'),'-Wl,--gc-sections','-Wl,--strip-all','-o',$WinMM,'-lkernel32'))
$Patcher=Join-Path $ModBuild 'Patcher.dll';Invoke-ZigBuild 'Patcher.dll' (@($Common)+@('-I',(Join-Path $Runtime 'include'),(Join-Path $Runtime 'src\patcher_plugin.cpp'),(Join-Path $Runtime 'patcher.def'),'-Wl,--gc-sections','-Wl,--strip-all','-o',$Patcher,'-lkernel32'))
$MLCore=Join-Path $ModBuild 'EDF6MLCore.dll';Invoke-ZigBuild 'EDF6MLCore.dll' (@($Common)+@('-I',(Join-Path $Core 'include'),(Join-Path $Core 'src\core_dll.cpp'),(Join-Path $Core 'core.def'),'-Wl,--gc-sections','-Wl,--strip-all','-o',$MLCore,'-lkernel32','-luser32'))
$PluginOut=Join-Path $Output 'Mods\Plugins';$CoreOut=Join-Path $Output 'Mods\.edf6ml';New-Item -ItemType Directory -Force -Path $PluginOut,$CoreOut|Out-Null
Copy-Item -LiteralPath $WinMM -Destination (Join-Path $Output 'winmm.dll');Copy-Item -LiteralPath $Patcher -Destination (Join-Path $PluginOut 'Patcher.dll');Copy-Item -LiteralPath $MLCore -Destination (Join-Path $CoreOut 'EDF6MLCore.dll')
Write-Host '';Write-Host "BUILD OK [ModPlatform]: output=OUTPUT_MOD_PLATFORM" -ForegroundColor Green
Get-ChildItem -LiteralPath $Output -File -Recurse|ForEach-Object{Write-Host "  $($_.FullName.Substring($Output.Length+1))"}
Write-Host 'Gra nie zostala zmodyfikowana przez build.'
