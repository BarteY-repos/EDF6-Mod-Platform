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
# Version and commit shown in EDF6ModLoader.log (mod-platform version ...).
$Version=(Get-Content -LiteralPath (Join-Path $Loader 'VERSION.txt') -Raw).Trim();if($Version -notmatch '^[0-9A-Za-z.+-]{1,40}$'){throw "Bad VERSION.txt: $Version"}
$Commit='nogit';if(Get-Command git -ErrorAction SilentlyContinue){$c=[string](& git -C $Root rev-parse --short=12 HEAD 2>$null);if($LASTEXITCODE -eq 0 -and $c){$Commit=$c.Trim();if(& git -C $Root status --porcelain -- SRC BUILD.ps1){$Commit+='-dirty'}}}
$BuildId="$Version commit=$Commit"
$GenInclude=Join-Path $Build 'gen-include';New-Item -ItemType Directory -Force -Path $GenInclude|Out-Null
[IO.File]::WriteAllText((Join-Path $GenInclude 'edf6ml_build_id.h'),"#define EDF6ML_BUILD_ID `"$BuildId`"`n")
$Common=@('c++','-target','x86_64-windows-gnu','-std=c++20','-O2','-Wall','-Wextra','-U_WIN32_WINNT','-D_WIN32_WINNT=0x0601','-shared','-I',$GenInclude)
$WinMM=Join-Path $ModBuild 'winmm.dll'
$WaveLib=Join-Path $ModBuild 'early_wave.lib'
Invoke-ZigBuild 'early_wave.lib' @('dlltool','-m','i386:x86-64','-d',(Join-Path $Generated 'early_wave.def'),'-l',$WaveLib)
Invoke-ZigBuild 'winmm.dll' (@($Common)+@('-I',(Join-Path $Runtime 'include'),(Join-Path $Runtime 'src\win32_runtime.cpp'),(Join-Path $Runtime 'asm\cri_hook.S'),(Join-Path $Runtime 'asm\configless_hooks.S'),(Join-Path $Runtime 'asm\mission_pack_compat.S'),(Join-Path $Runtime 'asm\dialog_list_hook.S'),(Join-Path $Runtime 'asm\lobby_safety_hooks.S'),(Join-Path $Runtime 'asm\session_hooks.S'),(Join-Path $Runtime 'asm\session_readywait_candidate.S'),(Join-Path $Generated 'winmm_proxy_dynamic.cpp'),(Join-Path $Generated 'winmm_proxy_stubs.S'),(Join-Path $Generated 'winmm_proxy.def'),$WaveLib,'-Wl,--gc-sections','-Wl,--strip-all','-o',$WinMM,'-lkernel32'))
$Patcher=Join-Path $ModBuild 'Patcher.dll';Invoke-ZigBuild 'Patcher.dll' (@($Common)+@('-I',(Join-Path $Runtime 'include'),(Join-Path $Runtime 'src\patcher_plugin.cpp'),(Join-Path $Runtime 'patcher.def'),'-Wl,--gc-sections','-Wl,--strip-all','-o',$Patcher,'-lkernel32'))
$MLCore=Join-Path $ModBuild 'EDF6MLCore.dll';Invoke-ZigBuild 'EDF6MLCore.dll' (@($Common)+@('-DEDF6ML_CNG_SHA256','-lbcrypt','-I',(Join-Path $Core 'include'),(Join-Path $Core 'src\core_dll.cpp'),(Join-Path $Core 'core.def'),'-Wl,--gc-sections','-Wl,--strip-all','-o',$MLCore,'-lkernel32','-luser32'))
$PluginOut=Join-Path $Output 'Mods\Plugins';$CoreOut=Join-Path $Output 'Mods\.edf6ml';New-Item -ItemType Directory -Force -Path $PluginOut,$CoreOut|Out-Null
Copy-Item -LiteralPath $WinMM -Destination (Join-Path $Output 'winmm.dll');Copy-Item -LiteralPath $Patcher -Destination (Join-Path $PluginOut 'Patcher.dll');Copy-Item -LiteralPath $MLCore -Destination (Join-Path $CoreOut 'EDF6MLCore.dll')
[ordered]@{version=$Version;commit=$Commit;zig=[string](& $Zig version);files=[ordered]@{'winmm.dll'=(Get-FileHash -LiteralPath $WinMM -Algorithm SHA256).Hash.ToLowerInvariant();'Mods/Plugins/Patcher.dll'=(Get-FileHash -LiteralPath $Patcher -Algorithm SHA256).Hash.ToLowerInvariant();'Mods/.edf6ml/EDF6MLCore.dll'=(Get-FileHash -LiteralPath $MLCore -Algorithm SHA256).Hash.ToLowerInvariant()}}|ConvertTo-Json -Depth 4|Set-Content -LiteralPath (Join-Path $Build 'BUILD_INFO.json') -Encoding UTF8
Write-Host '';Write-Host "Version: $BuildId";Write-Host "BUILD OK [ModPlatform]: output=OUTPUT_MOD_PLATFORM" -ForegroundColor Green
Get-ChildItem -LiteralPath $Output -File -Recurse|ForEach-Object{Write-Host "  $($_.FullName.Substring($Output.Length+1))"}
Write-Host 'Gra nie zostala zmodyfikowana przez build.'
