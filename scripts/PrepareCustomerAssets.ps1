param([Parameter(Mandatory=$true)][string]$Root)
$ErrorActionPreference='Stop'
$Cache=Join-Path $Root 'Saved\Rocketbox'
$Manifest=Join-Path $Root 'Saved\CustomerSources.json'
# Git sparse checkout downloads only the selected source assets, not the entire library.
if (!(Test-Path (Join-Path $Cache '.git'))) {
    if(Test-Path $Cache){throw "Incomplete Rocketbox cache at $Cache. Remove it and rerun."}
    & git -c core.longpaths=true clone --depth 1 --filter=blob:none --no-checkout https://github.com/microsoft/Microsoft-Rocketbox.git $Cache
    if($LASTEXITCODE -ne 0){throw 'Rocketbox source download failed.'}
}
$Folders=@(& git -C $Cache ls-tree -r --name-only HEAD | Where-Object {$_ -match '/Export/[^/]+\.fbx$' -and $_ -notmatch 'facial|animation'} | ForEach-Object {$_ -replace '/Export/[^/]+\.fbx$',''} | Sort-Object -Unique)
if($LASTEXITCODE -ne 0 -or $Folders.Count -lt 6){throw 'Rocketbox avatar catalog unavailable.'}
$Patterns=@(
    @('(?i)/(Truck|Mechanic|Worker).*Male','/Male_Adult_04$','/Male_Adult_01$'),
    @('/Female_Adult_07$','/Female_Adult_02$'),
    @('/Business_Male_01$','/Male_Adult_09$'),
    @('(?i)/(Female_.*(Old|Senior|Elder)|.*(Old|Senior|Elder).*Female)','/Female_Adult_15$','/Female_Adult_01$'),
    @('/Female_Adult_04$','/Female_Adult_17$'),
    @('/Male_Adult_09$','/Male_Adult_06$')
)
$Selected=@()
foreach($Profile in $Patterns){
    $Pick=$null
    foreach($Pattern in $Profile){
        $Pick=$Folders | Where-Object { $_ -match $Pattern -and $_ -notin $Selected } | Select-Object -First 1
        if($Pick){break}
    }
    if(!$Pick){$Pick=$Folders | Where-Object {$_ -match '/Adults/' -and $_ -notin $Selected} | Select-Object -First 1}
    if(!$Pick){throw 'Could not select six distinct adult characters.'}
    $Selected+= $Pick
}
& git -C $Cache sparse-checkout init --cone
if($LASTEXITCODE -ne 0){throw 'Sparse checkout initialization failed.'}
& git -C $Cache sparse-checkout set -- $Selected
if($LASTEXITCODE -ne 0){throw 'Sparse checkout selection failed.'}
& git -C $Cache checkout --quiet HEAD
if($LASTEXITCODE -ne 0){throw 'Rocketbox asset checkout failed.'}
# A cleaned cache can retain its sparse index while losing the files on disk.
# Checking out the current branch preserves those deletions. Fill only missing
# entries from the index, leaving existing files and local edits untouched.
$Missing=@(& git -C $Cache ls-files --deleted)
if($LASTEXITCODE -ne 0){throw 'Cannot inspect the Rocketbox cache.'}
if($Missing.Count -gt 0){
    Write-Host "Restoring $($Missing.Count) missing Rocketbox files..."
    & git -C $Cache -c core.longpaths=true checkout-index -- $Missing
    if($LASTEXITCODE -ne 0){throw 'Cannot restore missing Rocketbox source files.'}
}
$Items=@()
for($I=0;$I -lt $Selected.Count;$I++){
    $Dir=Join-Path $Cache $Selected[$I]
    $Name=Split-Path -Leaf $Dir
    $Fbx=Join-Path $Dir ("Export\"+$Name+".fbx")
    if(!(Test-Path $Fbx) -and (Test-Path (Join-Path $Dir 'Export') -PathType Container)){
        $Fbx=Get-ChildItem (Join-Path $Dir 'Export') -Filter *.fbx | Where-Object {$_.Name -notmatch 'facial|animation'} | Select-Object -First 1 -ExpandProperty FullName
    }
    if(!$Fbx -or !(Test-Path $Fbx)){throw "No FBX for $Name"}
    # Old FBX references may be absolute; provide local texture files beside the FBX.
    $Textures=Join-Path $Dir 'Textures'
    if(Test-Path $Textures){
        Get-ChildItem $Textures -File -Recurse | Where-Object {$_.Extension -match '^\.(png|jpg|jpeg|tga|bmp|dds|tif|tiff)$'} | ForEach-Object {Copy-Item $_.FullName (Split-Path $Fbx -Parent) -Force}
    }
    $Items+= @{profile=$I;name=$Name;fbx=$Fbx;folder=$Dir}
}
$Items | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 $Manifest
Write-Host "Prepared $($Items.Count) textured Rocketbox characters."
