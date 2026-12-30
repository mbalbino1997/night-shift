param([string]$UE = $env:UE_ROOT, [switch]$BuildOnly, [switch]$Editor, [switch]$RegenerateArt, [switch]$SkipCustomerAssets, [switch]$ShelfHand)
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
    $Art = Join-Path $Root 'Saved\ProductArt'
    $Stamp = Join-Path $Art 'build.sha'
    $Inputs = @('art\ProductCatalog.json','scripts\GenerateProductArt.ps1','scripts\ImportProductArt.py')
    $Fingerprint = ($Inputs | ForEach-Object { (Get-FileHash (Join-Path $Root $_)).Hash }) -join ':'
    $MaterialDir = Join-Path $Root 'Content\GeneratedProducts'
    $Expected = (Get-Content (Join-Path $Root 'art\ProductCatalog.json') -Raw | ConvertFrom-Json)
    $Missing = @($Expected | Where-Object { !(Test-Path (Join-Path $MaterialDir ('M_'+$_.id+'.uasset'))) })
    if ($RegenerateArt -or $Missing.Count -gt 0 -or !(Test-Path $Stamp) -or (Get-Content $Stamp -Raw).Trim() -ne $Fingerprint) {
        & (Join-Path $PSScriptRoot 'GenerateProductArt.ps1') -Root $Root
        $Ready = Join-Path $Art 'ready.txt'
        Remove-Item $Ready -ErrorAction SilentlyContinue
        $Cmd = Join-Path $UE 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
        $Py = Join-Path $PSScriptRoot 'ImportProductArt.py'
        $Args = '"' + $Project + '" -run=pythonscript -script="' + $Py + '" -unattended -nop4 -nosplash -stdout -FullStdOutLogOutput'
        $Proc = Start-Process -FilePath $Cmd -ArgumentList $Args -Wait -PassThru -NoNewWindow
        if ($Proc.ExitCode -ne 0 -or !(Test-Path $Ready)) { throw 'Product asset import failed; inspect Saved\Logs\NightShift.log.' }
        $Fingerprint | Set-Content $Stamp
    }
    $DecorStamp=Join-Path $Root 'Saved\DecorArt\ready.txt'
    $DecorVersion=Join-Path $Root 'Saved\DecorArt\build.sha'
    $DecorInputs=@('scripts\GenerateDecorArt.ps1','scripts\ImportDecorArt.py')
    $DecorHash=$Fingerprint+':'+(($DecorInputs | ForEach-Object { (Get-FileHash (Join-Path $Root $_)).Hash }) -join ':')
    $DecorNames=@('wall','glass','lamp','sale','pegboard','gravel','rust','coffee','milk','chips','ramen','pasta')
    $DecorNames+=@($Expected | ForEach-Object {'tag_'+$_.id})
    $MissingDecor=@($DecorNames | Where-Object {!(Test-Path (Join-Path $Root ('Content\GeneratedDecor\M_'+$_+'.uasset')))})
    if($RegenerateArt -or $MissingDecor.Count -or !(Test-Path $DecorVersion) -or (Get-Content $DecorVersion -Raw).Trim() -ne $DecorHash -or !(Test-Path $DecorStamp)) {
        & (Join-Path $PSScriptRoot 'GenerateDecorArt.ps1') -Root $Root
        Remove-Item $DecorStamp -ErrorAction SilentlyContinue
        $Cmd=Join-Path $UE 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
        $Py=Join-Path $PSScriptRoot 'ImportDecorArt.py'
        $Args='"'+$Project+'" -run=pythonscript -script="'+$Py+'" -unattended -nop4 -nosplash -stdout'
        $Proc=Start-Process -FilePath $Cmd -ArgumentList $Args -Wait -PassThru -NoNewWindow
        if($Proc.ExitCode -ne 0 -or !(Test-Path $DecorStamp)){throw 'Decor asset import failed.'}
        $DecorHash | Set-Content $DecorVersion
    }
    $FinishStamp=Join-Path $Root 'Saved\finishes.sha'
    $FinishReady=Join-Path $Root 'Saved\finishes.ready'
    $FinishHash=(@('ImportFinishes.py','StoreFinish.usf') | ForEach-Object { (Get-FileHash (Join-Path $PSScriptRoot $_)).Hash }) -join ':'
    $MissingFinish=@('tile','plaster','dado','ceiling','brushed','laminate','louver') | Where-Object {
        !(Test-Path (Join-Path $Root ('Content\GeneratedDecor\M_'+$_+'.uasset')))
    }
    if ($RegenerateArt -or $MissingFinish -or !(Test-Path $FinishStamp) -or !(Test-Path $FinishReady) -or (Get-Content $FinishStamp -Raw).Trim() -ne $FinishHash) {
        Remove-Item -LiteralPath $FinishReady -ErrorAction SilentlyContinue
        $Cmd=Join-Path $UE 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
        $Py=Join-Path $PSScriptRoot 'ImportFinishes.py'
        $Args='"'+$Project+'" -run=pythonscript -script="'+$Py+'" -unattended -nullrhi -nosound -nop4 -nosplash -stdout'
        $Proc=Start-Process -FilePath $Cmd -ArgumentList $Args -Wait -PassThru -NoNewWindow
        if($Proc.ExitCode -ne 0 -or !(Test-Path $FinishReady)){throw 'Store material setup failed. See Saved\Logs\NightShift.log.'}
        $FinishHash | Set-Content $FinishStamp
    }
    if (!$SkipCustomerAssets) {
        $CustomerDir=Join-Path $Root 'Content\GeneratedCustomers'
        $MissingCustomers=@(0..5 | Where-Object {!(Test-Path (Join-Path $CustomerDir ('SK_Customer_'+$_+'.uasset')))})
        if($MissingCustomers.Count -gt 0) {
            try {
                & (Join-Path $PSScriptRoot 'PrepareCustomerAssets.ps1') -Root $Root
                $Ready=Join-Path $Root 'Saved\customers-ready.txt'
                Remove-Item $Ready -ErrorAction SilentlyContinue
                $Cmd=Join-Path $UE 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
                $Py=Join-Path $PSScriptRoot 'ImportCustomerAssets.py'
                $Args='"'+$Project+'" -run=pythonscript -script="'+$Py+'" -unattended -nop4 -nosplash -stdout -FullStdOutLogOutput -Interchange.FeatureFlags.Import.FBX=0'
                $Proc=Start-Process -FilePath $Cmd -ArgumentList $Args -Wait -PassThru -NoNewWindow
                if($Proc.ExitCode -ne 0 -or !(Test-Path $Ready)){throw 'Customer asset import did not complete.'}
                Write-Host "Human assets imported: $(Get-Content $Ready)/6"
            } catch {
                Write-Warning "Customer art unavailable: $_. The game will use the fallback bodies."
            }
        }
    }
    if (!$SkipCustomerAssets) {
        $RepairStamp=Join-Path $Root 'Saved\customer-materials-v13.txt'
        if($RegenerateArt -or !(Test-Path $RepairStamp)) {
            try {
                if(!(Test-Path (Join-Path $Root 'Saved\CustomerSources.json'))) { & (Join-Path $PSScriptRoot 'PrepareCustomerAssets.ps1') -Root $Root }
                $Cmd=Join-Path $UE 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
                $Py=Join-Path $PSScriptRoot 'RepairCustomerMaterials.py'
                Remove-Item $RepairStamp -ErrorAction SilentlyContinue
                $Args='"'+$Project+'" -run=pythonscript -script="'+$Py+'" -unattended -nop4 -nosplash -stdout'
                $Proc=Start-Process -FilePath $Cmd -ArgumentList $Args -Wait -PassThru -NoNewWindow
                if($Proc.ExitCode -ne 0 -or !(Test-Path $RepairStamp)){throw 'Avatar material repair incomplete; inspect logs.'}
            } catch { Write-Warning $_ }
        }
    }
    if (!$SkipCustomerAssets) {
        $MotionStamp=Join-Path $Root 'Saved\native-motion-v1.txt'
        if($RegenerateArt -or !(Test-Path $MotionStamp)){
            try{
                & (Join-Path $PSScriptRoot 'PrepareMotionAssets.ps1') -Root $Root
                Remove-Item $MotionStamp -ErrorAction SilentlyContinue
                $Cmd=Join-Path $UE 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
                $Py=Join-Path $PSScriptRoot 'ImportMotionAssets.py'
                $Args='"'+$Project+'" -run=pythonscript -script="'+$Py+'" -unattended -nop4 -nosplash -stdout -Interchange.FeatureFlags.Import.FBX=0'
                $Proc=Start-Process -FilePath $Cmd -ArgumentList $Args -Wait -PassThru -NoNewWindow
                if($Proc.ExitCode -ne 0 -or !(Test-Path $MotionStamp)){throw 'Native motion setup incomplete; procedural fallback remains available.'}
            }catch{Write-Warning $_}
        }
    }
    if (!$SkipCustomerAssets) {
        $ElegantStamp=Join-Path $Root 'Saved\elegant-v6-ready.txt'
        $ElegantMesh=Join-Path $Root 'Content\GeneratedCustomers\ElegantV6\SK_ElegantV6.uasset'
        if($RegenerateArt -or !(Test-Path $ElegantStamp) -or (Get-Content $ElegantStamp -Raw) -ne 'raw-source-9-watcher' -or !(Test-Path $ElegantMesh) -or !(Test-Path (Join-Path $Root 'Saved\ElegantRaw\elegant-source.bin'))){
            try{
                # The facial rig has its own pinned sources, independent of the six-avatar manifest.
                & (Join-Path $PSScriptRoot 'PrepareElegantRaw.ps1') -Root $Root
                Remove-Item $ElegantStamp -ErrorAction SilentlyContinue
                $Cmd=Join-Path $UE 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
                $Py=Join-Path $PSScriptRoot 'ImportElegantV6.py'
                $Args='"'+$Project+'" -run=pythonscript -script="'+$Py+'" -unattended -nop4 -nosplash -stdout -Interchange.FeatureFlags.Import.FBX=0'
                $Proc=Start-Process -FilePath $Cmd -ArgumentList $Args -Wait -PassThru -NoNewWindow
                if($Proc.ExitCode -ne 0 -or !(Test-Path $ElegantStamp)){throw 'Elegant V6 asset import failed. See Saved\elegant-v6-report.json.'}
                Remove-Item (Join-Path $Root 'Saved\elegant-motion-v6.txt') -ErrorAction SilentlyContinue
                Write-Host 'Elegant V6 rig and opaque materials ready.'
            }catch{
                $Report=Join-Path $Root 'Saved\elegant-v6-report.json'
                if(Test-Path $Report){Get-Content $Report | Write-Host}
                throw "Elegant V6 setup failed; refusing to launch the old broken avatar. $_"
            }
        }
        Write-Host 'Night Shift: Elegant V6 asset required and present.'
        # The close-up hand shares the E6 skin atlas but has its own materials.
        $ClerkFiles = @('scripts\ImportClerk.py','scripts\ClerkSkin.usf','scripts\ClerkSleeve.usf')
        $ClerkHash = ($ClerkFiles | ForEach-Object { (Get-FileHash (Join-Path $Root $_)).Hash }) -join ':'
        $ClerkStamp = Join-Path $Root 'Saved\clerk-materials.sha'
        $ClerkDir = Join-Path $Root 'Content\GeneratedCustomers\ElegantV6'
        if ($RegenerateArt -or !(Test-Path $ClerkStamp) -or (Get-Content $ClerkStamp -Raw).Trim() -ne $ClerkHash -or
            !(Test-Path (Join-Path $ClerkDir 'M_ClerkSkin.uasset')) -or !(Test-Path (Join-Path $ClerkDir 'M_ClerkSleeve.uasset'))) {
            $Cmd = Join-Path $UE 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
            $Py = Join-Path $Root 'scripts\ImportClerk.py'
            $Args = '"' + $Project + '" -run=pythonscript -script="' + $Py + '" -unattended -nop4 -nosplash -stdout'
            $Proc = Start-Process -FilePath $Cmd -ArgumentList $Args -Wait -PassThru -NoNewWindow
            if ($Proc.ExitCode -ne 0) { throw 'Clerk materials failed to import. See Saved\Logs\NightShift.log.' }
            $ClerkHash | Set-Content $ClerkStamp
        }
        $ElegantMotionStamp=Join-Path $Root 'Saved\elegant-motion-v6.txt'
        if($RegenerateArt -or !(Test-Path $ElegantMotionStamp)){
            try{
                if(!(Test-Path (Join-Path $Root 'Saved\MotionSources.json'))){ & (Join-Path $PSScriptRoot 'PrepareMotionAssets.ps1') -Root $Root }
                Remove-Item $ElegantMotionStamp -ErrorAction SilentlyContinue
                $Cmd=Join-Path $UE 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
                $Py=Join-Path $PSScriptRoot 'ImportElegantMotion.py'
                $Args='"'+$Project+'" -run=pythonscript -script="'+$Py+'" -unattended -nop4 -nosplash -stdout -Interchange.FeatureFlags.Import.FBX=0'
                $Proc=Start-Process -FilePath $Cmd -ArgumentList $Args -Wait -PassThru -NoNewWindow
                if($Proc.ExitCode -ne 0 -or !(Test-Path $ElegantMotionStamp)){throw 'Clean-rig native motion setup incomplete.'}
            }catch{Write-Warning "Elegant V6 will use procedural locomotion: $_"}
        }
    }
    if ($Editor) { & $Exe $Project '/Engine/Maps/Entry' -log }
    else {
        $Options=@('-game','-windowed','-ResX=1280','-ResY=720','-log')
        if($ShelfHand) { $Options+='-ShelfHand' }
        & $Exe $Project '/Engine/Maps/Entry' @Options
    }
}
