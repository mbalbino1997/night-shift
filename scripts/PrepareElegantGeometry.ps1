param([Parameter(Mandatory=$true)][string]$Root)
$ErrorActionPreference='Stop'
$Out=Join-Path $Root 'Saved\ElegantClean'
New-Item -ItemType Directory -Force $Out | Out-Null
$Blender=$null
$Command=Get-Command blender.exe -ErrorAction SilentlyContinue
if($Command){$Blender=$Command.Source}
if(!$Blender){
    $Installed=Join-Path $env:ProgramFiles 'Blender Foundation'
    if(Test-Path $Installed){$Blender=Get-ChildItem $Installed -Filter blender.exe -Recurse -File | Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName}
}
if(!$Blender){
    # Official portable Blender, no system-wide installation.
    $Tools=Join-Path $Root 'Saved\Tools'
    New-Item -ItemType Directory -Force $Tools | Out-Null
    $Version='blender-4.5.3-windows-x64'
    $Blender=Join-Path $Tools ($Version+'\blender.exe')
    if(!(Test-Path $Blender)){
        $Zip=Join-Path $Tools ($Version+'.zip')
        $Base='https://download.blender.org/release/Blender4.5/'
        $Checks=(Invoke-WebRequest -UseBasicParsing -Uri ($Base+'blender-4.5.3.sha256') -TimeoutSec 60).Content
        $Line=($Checks -split "\r?\n") | Where-Object {$_ -match 'blender-4\.5\.3-windows-x64\.zip$'} | Select-Object -First 1
        if(!$Line -or $Line -notmatch '^([a-fA-F0-9]{64})\s+'){throw 'Official Blender checksum missing'}
        $Hash=$Matches[1]
        if(!(Test-Path $Zip) -or (Get-FileHash $Zip -Algorithm SHA256).Hash -ne $Hash){
            Write-Host 'Downloading official portable Blender (about 400 MB) for one-time asset cleanup.'
            Invoke-WebRequest -UseBasicParsing -Uri ($Base+$Version+'.zip') -OutFile ($Zip+'.tmp') -TimeoutSec 900
            if((Get-FileHash ($Zip+'.tmp') -Algorithm SHA256).Hash -ne $Hash){throw 'Blender checksum mismatch'}
            Move-Item ($Zip+'.tmp') $Zip -Force
        }
        Expand-Archive -Path $Zip -DestinationPath $Tools -Force
    }
}
if(!(Test-Path $Blender)){throw 'Blender executable not found'}
Remove-Item (Join-Path $Out 'geometry.json') -ErrorAction SilentlyContinue
& $Blender -b --factory-startup --python-exit-code 1 --python (Join-Path $PSScriptRoot 'CleanElegantGeometry.py') -- $Root
if($LASTEXITCODE -ne 0){throw 'Blender geometry preprocessing failed; see Saved\ElegantClean\geometry.json'}
$Report=Get-Content (Join-Path $Out 'geometry.json') -Raw | ConvertFrom-Json
if($Report.status -ne 'ready' -or !(Test-Path (Join-Path $Out 'ElegantClean.fbx'))){throw 'Clean geometry not ready'}
Write-Host "Elegant clean mesh: $($Report.selected_mesh), $($Report.selected_vertices) vertices"
