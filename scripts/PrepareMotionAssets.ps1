param([Parameter(Mandatory=$true)][string]$Root)
$ErrorActionPreference='Stop'
$Cache=Join-Path $Root 'Saved\Rocketbox'
if(!(Test-Path (Join-Path $Cache '.git'))){throw 'Rocketbox cache missing'}
$Tree=@(& git -C $Cache ls-tree -r --name-only HEAD)
if($LASTEXITCODE -ne 0){throw 'Cannot enumerate Rocketbox animation sources'}
$Wanted=@(
 @{profile=0;kind='walk';names=@('m_walk_neutral_01','m_walk_neutral_02')},
 @{profile=0;kind='idle';names=@('m_idle_neutral_01')},
 @{profile=2;kind='walk';names=@('m_walk_neutral_01')},
 @{profile=2;kind='idle';names=@('m_idle_neutral_01')},
 @{profile=3;kind='walk';names=@('f_walk_neutral_01')},
 @{profile=3;kind='idle';names=@('f_idle_neutral_01')}
)
$Manifest=@()
foreach($W in $Wanted){
    $Pick=$null
    foreach($N in $W.names){
        $Pick=$Tree | Where-Object {$_ -like 'Assets/Animations/*' -and [IO.Path]::GetFileNameWithoutExtension($_) -eq $N -and $_ -match '\.fbx$'} | Select-Object -First 1
        if($Pick){break}
    }
    if(!$Pick){Write-Warning "Missing motion $($W.profile) $($W.kind)";continue}
    # Fetch only this file, without altering the existing sparse avatar checkout.
    $Dir=Join-Path $Root 'Saved\MotionSources'
    New-Item -ItemType Directory -Force $Dir | Out-Null
    $Dest=Join-Path $Dir ([IO.Path]::GetFileName($Pick))
    if(!(Test-Path $Dest)){
        $Spec='HEAD:'+ $Pick
        # PowerShell 5 redirection corrupts binary stdout. Use cmd binary redirection.
        $Cmd='git -C "'+$Cache+'" show "'+$Spec+'" > "'+$Dest+'.tmp"'
        & cmd.exe /d /c $Cmd
        if($LASTEXITCODE -ne 0){throw "Motion fetch failed: $Pick"}
        Move-Item ($Dest+'.tmp') $Dest -Force
    }
    $Manifest+= @{profile=$W.profile;kind=$W.kind;fbx=$Dest;source=$Pick}
}
$Manifest | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 (Join-Path $Root 'Saved\MotionSources.json')
if($Manifest.Count -lt 6){throw "Only $($Manifest.Count)/6 native clips found"}
