param([string]$UE = $env:UE_ROOT, [switch]$BuildOnly, [switch]$Editor)
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$Project = Join-Path $Root 'NightShift.uproject'
if (-not $UE) {
    $Candidates = @(
        "$env:USERPROFILE\Epic Games\UE_5.8",
        "$env:ProgramFiles\Epic Games\UE_5.8",
        'D:\Epic Games\UE_5.8'
    )
    $UE = $Candidates | Where-Object { Test-Path (Join-Path $_ 'Engine\Build\BatchFiles\Build.bat') } | Select-Object -First 1
}
if (-not $UE) { throw 'Unreal Engine not found. Pass -UE "C:\path\UE_5.8" explicitly.' }
$Build = Join-Path $UE 'Engine\Build\BatchFiles\Build.bat'
$Exe = Join-Path $UE 'Engine\Binaries\Win64\UnrealEditor.exe'
if (!(Test-Path $Build) -or !(Test-Path $Exe)) { throw "Invalid Unreal directory: $UE" }
& $Build NightShiftEditor Win64 Development "-Project=$Project" -WaitMutex
if ($LASTEXITCODE -ne 0) { throw "Unreal build failed ($LASTEXITCODE)" }
if (!$BuildOnly) {
    if ($Editor) { & $Exe $Project '/Engine/Maps/Entry' -log }
    else { & $Exe $Project '/Engine/Maps/Entry' -game -windowed -ResX=1280 -ResY=720 -log }
}
