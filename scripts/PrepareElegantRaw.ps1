param([Parameter(Mandatory=$true)][string]$Root)
$ErrorActionPreference='Stop'
$Relative='Assets\Avatars\Professions\Business_Male_01'
$Cache=Join-Path $Root ('Saved\Rocketbox\'+$Relative)
$Dest=Join-Path $Root 'Saved\ElegantRawSource'
$Revision='0943055db6ec570bcef9f2c8b41c9e5467c808f9'
$Files=@('Export/Business_Male_01_facial.fbx','Textures/m005_body_color.tga','Textures/m005_head_color.tga','Textures/m005_opacity_color.tga')
foreach($Rel in $Files){
    $Local=Join-Path $Cache $Rel
    $Out=Join-Path $Dest $Rel
    New-Item -ItemType Directory -Force (Split-Path $Out -Parent) | Out-Null
    if(Test-Path $Local){Copy-Item $Local $Out -Force}
    elseif(!(Test-Path $Out)){
        $Url='https://raw.githubusercontent.com/microsoft/Microsoft-Rocketbox/'+$Revision+'/Assets/Avatars/Professions/Business_Male_01/'+$Rel
        Invoke-WebRequest -UseBasicParsing -Uri $Url -TimeoutSec 120 -OutFile ($Out+'.tmp')
        Move-Item ($Out+'.tmp') $Out -Force
    }
}
