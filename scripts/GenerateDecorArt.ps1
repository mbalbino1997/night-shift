param([Parameter(Mandatory=$true)][string]$Root)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$Out=Join-Path $Root 'Saved\DecorArt'
New-Item -ItemType Directory -Force $Out | Out-Null
function B([string]$Hex){New-Object System.Drawing.SolidBrush ([System.Drawing.ColorTranslator]::FromHtml($Hex))}
function Text($G,[string]$Value,[int]$Size,[string]$Color,[float]$X,[float]$Y,[float]$W,[float]$H,[string]$Family='Arial') {
    $Font=New-Object System.Drawing.Font($Family,$Size,[System.Drawing.FontStyle]::Bold,[System.Drawing.GraphicsUnit]::Pixel)
    $Brush=B $Color
    $Fmt=New-Object System.Drawing.StringFormat
    $Fmt.Alignment=[System.Drawing.StringAlignment]::Center
    $Fmt.LineAlignment=[System.Drawing.StringAlignment]::Center
    $G.DrawString($Value,$Font,$Brush,(New-Object System.Drawing.RectangleF($X,$Y,$W,$H)),$Fmt)
    $Font.Dispose(); $Brush.Dispose(); $Fmt.Dispose()
}
$Ads=@(
 @{id='coffee';product='coffee';title='FUEL YOUR NIGHT';sub='NIGHT OWL COLD BREW';price='2 FOR $5';bg='#233841';accent='#E6CC9D'},
 @{id='chips';product='chips';title='CRUNCH TIME';sub='RIDGELINE SEA SALT';price='$1.99';bg='#9C3823';accent='#FFE0A1'},
 @{id='ramen';product='cupnoodle';title='HOT IN MINUTES';sub='NORI HOUSE CUP NOODLES';price='3 FOR $4';bg='#AD3026';accent='#FFF1C9'},
 @{id='pasta';product='pasta';title='DINNER MADE EASY';sub='BELLA GROVE PENNE';price='$2.49';bg='#1F4F40';accent='#F1DDA4'},
 @{id='milk';product='milk';title='FRESH EVERY DAY';sub='MEADOW WHOLE MILK';price='$2.79';bg='#275572';accent='#F4EDDD'}
)
# Verified CC0/public-domain food photographs. Local cache; no network during gameplay.
$Photos=@{
    ramen='Bowl_of_miso_ramen.jpg'
    chips='Potato-Chips.jpg'
    milk='Milk_2.jpg'
    coffee='Iced_cold_brew_coffee.jpg'
    pasta='Penne_on_plate_2025-02-12_02.jpg'
}
$PhotoDir=Join-Path $Root 'Saved\DecorPhotos'
New-Item -ItemType Directory -Force $PhotoDir | Out-Null
foreach($Ad in $Ads){
    $Bmp=New-Object System.Drawing.Bitmap(768,1024)
    $G=[System.Drawing.Graphics]::FromImage($Bmp)
    $G.SmoothingMode=[System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $G.InterpolationMode=[System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $Bg=[System.Drawing.ColorTranslator]::FromHtml($Ad.bg)
    $Dark=[System.Drawing.Color]::FromArgb([int]($Bg.R*.48),[int]($Bg.G*.48),[int]($Bg.B*.48))
    $Grad=New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle(0,0,768,1024)),$Bg,$Dark,70.0)
    $G.FillRectangle($Grad,0,0,768,1024); $Grad.Dispose()
    $Cream=B $Ad.accent; $G.FillRectangle($Cream,0,0,768,38); $G.FillRectangle($Cream,0,986,768,38)
    Text $G 'MILE 17 FOOD MART' 32 $Ad.accent 20 45 728 52
    Text $G $Ad.title 70 '#FFFFFF' 25 105 718 168 'Arial Black'
    # Composite a large image of the actual in-game package, not just text.
    $Source=[System.Drawing.Bitmap]::FromFile((Join-Path $Root ('Saved\ProductArt\'+$Ad.product+'.png')))
    $Shadow=New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(100,0,0,0))
    $G.FillEllipse($Shadow,119,650,530,70)
    for($I=0;$I -lt 2;$I++){
        $X=if($I -eq 0){155}else{365}
        $Y=if($I -eq 0){325}else{292}
        $H=if($I -eq 0){350}else{407}
        $G.DrawImage($Source,(New-Object System.Drawing.Rectangle($X,$Y,250,$H)),(New-Object System.Drawing.Rectangle(343,0,338,512)),[System.Drawing.GraphicsUnit]::Pixel)
    }
    $Source.Dispose(); $Shadow.Dispose()
    # Real food imagery, with a smaller original in-game packaging thumbnail over it.
    $PhotoPath=Join-Path $PhotoDir ($Ad.id+'.jpg')
    try {
        if(!(Test-Path $PhotoPath)) {
            $Url='https://commons.wikimedia.org/wiki/Special:FilePath/'+$Photos[$Ad.id]+'?width=900'
            $Tmp=$PhotoPath+'.tmp'
            Invoke-WebRequest -UseBasicParsing -Uri $Url -UserAgent 'NightShift asset setup/0.5' -TimeoutSec 20 -OutFile $Tmp
            $Check=[System.Drawing.Image]::FromFile($Tmp); $Check.Dispose()
            Move-Item $Tmp $PhotoPath -Force
        }
        $Photo=[System.Drawing.Bitmap]::FromFile($PhotoPath)
        $CropWidth=[int][Math]::Min($Photo.Width,$Photo.Height*1.35)
        $CropHeight=[int][Math]::Min($Photo.Height,$CropWidth/1.35)
        $CropX=[int](($Photo.Width-$CropWidth)/2)
        $CropY=[int](($Photo.Height-$CropHeight)/2)
        $G.DrawImage($Photo,(New-Object System.Drawing.Rectangle(35,282,698,428)),(New-Object System.Drawing.Rectangle($CropX,$CropY,$CropWidth,$CropHeight)),[System.Drawing.GraphicsUnit]::Pixel)
        $Photo.Dispose()
        $Package=[System.Drawing.Bitmap]::FromFile((Join-Path $Root ('Saved\ProductArt\'+$Ad.product+'.png')))
        $G.FillRectangle($Cream,490,491,212,222)
        $G.DrawImage($Package,(New-Object System.Drawing.Rectangle(500,500,192,204)),(New-Object System.Drawing.Rectangle(343,0,338,512)),[System.Drawing.GraphicsUnit]::Pixel)
        $Package.Dispose()
    } catch { Write-Warning "Photo unavailable for $($Ad.id); using original package artwork. $_" }

    Text $G $Ad.sub 31 '#FFFFFF' 22 721 724 54
    $G.FillRectangle($Cream,76,798,616,125)
    Text $G $Ad.price 92 '#222222' 80 798 608 125 'Arial Black'
    Text $G 'THIS WEEK ONLY  /  WHILE SUPPLIES LAST' 19 $Ad.accent 10 938 748 37
    $Cream.Dispose(); $G.Dispose(); $Bmp.Save((Join-Path $Out ($Ad.id+'.png')),[System.Drawing.Imaging.ImageFormat]::Png); $Bmp.Dispose()
}
# Subtle painted wall texture: fine roller variation without exaggerated grime.
$Wall=New-Object System.Drawing.Bitmap(512,512)
$Rng=New-Object System.Random 1709
for($Y=0;$Y -lt 512;$Y++){for($X=0;$X -lt 512;$X++){
    $N=$Rng.Next(-5,6)+[int](2*[Math]::Sin($X/27.0)*[Math]::Cos($Y/31.0))
    $Wall.SetPixel($X,$Y,[System.Drawing.Color]::FromArgb(196+$N,190+$N,174+$N))
}}
$Wall.Save((Join-Path $Out 'wall.png'),[System.Drawing.Imaging.ImageFormat]::Png); $Wall.Dispose()

$Products=Get-Content (Join-Path $Root 'art\ProductCatalog.json') -Raw | ConvertFrom-Json
$Prices=@('1.99','2.29','1.49','1.69','0.89','3/$4','2.49','4.39','2.79','2.59','1.99','1.39','1.29','1.29','2.89','1.19','2.79','2.39','3.29','1.39','4.99','2.99','2/$5','3.49','5.69','1.29','2.19','4.29')
$Ink=B '#182829'; $Gold=B '#FFCD53'; $Red=B '#B43122'; $White=B '#FFFBE9'; $Teal=B '#10554D'
for($Index=0;$Index -lt $Products.Count;$Index++){
    $Item=$Products[$Index]
    $Tag=New-Object System.Drawing.Bitmap(512,128)
    $Graph=[System.Drawing.Graphics]::FromImage($Tag)
    $Graph.FillRectangle($White,0,0,512,128)
    $Graph.FillRectangle($Teal,0,0,285,37)
    Text $Graph $Item.brand 24 '#FFFFFF' 0 0 285 37
    Text $Graph $Item.name 24 '#1A2C2F' 0 38 285 40
    Text $Graph $Item.weight 20 '#1A2C2F' 152 81 130 40
    for($Bar=12;$Bar -lt 142;$Bar+=$Rng.Next(4,9)){ $Graph.FillRectangle($Ink,$Bar,85,$Rng.Next(1,4),32) }
    $Deal=$Index -in @(0,5,16,22)
    if($Deal){$Graph.FillRectangle($Gold,285,0,227,128);Text $Graph 'SPECIAL' 23 '#AA281C' 285 0 227 36}
    $Price=$Prices[$Index]
    if(!$Price.Contains('/')){$Price='$'+$Price}
    Text $Graph $Price 55 '#161C1D' 285 21 225 96 'Arial Black'
    $Graph.Dispose(); $Tag.Save((Join-Path $Out ('tag_'+$Item.id+'.png')),[System.Drawing.Imaging.ImageFormat]::Png); $Tag.Dispose()
}
$Sale=New-Object System.Drawing.Bitmap(768,1024)
$Graph=[System.Drawing.Graphics]::FromImage($Sale)
$Graph.InterpolationMode=[System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
$Graph.FillRectangle($White,0,0,768,1024)
$Graph.FillRectangle($Teal,0,0,768,63)
Text $Graph 'MILE 17    /    FOOD MART                  OPEN 24 HOURS' 25 '#FFFBE9' 14 0 740 63
$Graph.FillRectangle($Red,0,63,768,154)
Text $Graph 'WEEKLY SAVERS' 74 '#FFFBE9' 12 63 744 154 'Arial Black'
for($Row=0;$Row -lt 3;$Row++){
    $Item=$Products[@(0,22,16)[$Row]]
    $Top=230+246*$Row
    $Package=[System.Drawing.Bitmap]::FromFile((Join-Path $Root ('Saved\ProductArt\'+$Item.id+'.png')))
    $Graph.DrawImage($Package,(New-Object System.Drawing.Rectangle(28,$Top,180,216)),(New-Object System.Drawing.Rectangle(343,0,338,512)),[System.Drawing.GraphicsUnit]::Pixel)
    $Package.Dispose()
    Text $Graph $Item.brand 29 '#10554D' 220 $Top 512 46
    Text $Graph $Item.name 38 '#182829' 220 ($Top+42) 512 62 'Arial Black'
    $Graph.FillRectangle($Gold,245,($Top+110),460,96)
    Text $Graph (@('$1.99','2 FOR $5','$2.79')[$Row]) 62 '#9F2B1B' 245 ($Top+110) 460 96 'Arial Black'
    $Graph.FillRectangle($Teal,18,($Top+231),732,3)
}
Text $Graph 'LIMIT 4 PER CUSTOMER   /   WHILE SUPPLIES LAST' 21 '#182829' 0 964 768 57
$Graph.Dispose(); $Sale.Save((Join-Path $Out 'sale.png'),[System.Drawing.Imaging.ImageFormat]::Png); $Sale.Dispose()
foreach($Brush in @($White,$Red,$Teal,$Ink,$Gold)){$Brush.Dispose()}
foreach($Surface in @('gravel','rust','pegboard')){
    $Map=New-Object System.Drawing.Bitmap(512,512)
    $Graph=[System.Drawing.Graphics]::FromImage($Map)
    if($Surface -eq 'pegboard'){
        $Graph.Clear([System.Drawing.ColorTranslator]::FromHtml('#C5C6B9'))
        $Hole=B '#585A52'; $Edge=B '#DEDDCF'
        for($Row=8;$Row -lt 512;$Row+=16){for($Col=8;$Col -lt 512;$Col+=16){
            $Graph.FillEllipse($Edge,$Col,($Row+1),5,5)
            $Graph.FillEllipse($Hole,$Col,$Row,5,5)
        }}
        $Hole.Dispose();$Edge.Dispose()
    }else{
        $Palette=if($Surface -eq 'rust'){@('#6A5141','#9A6A46','#432C22','#6C776A','#8B846D')}else{@('#655B4D','#51483C','#8F8774','#645747','#474434')}
        $Graph.Clear([System.Drawing.ColorTranslator]::FromHtml($Palette[0]))
        $Pigment=@($Palette | ForEach-Object {B $_})
        for($Dot=0;$Dot -lt 36000;$Dot++){
            $Size=if($Dot -lt 650){$Rng.Next(5,27)}else{$Rng.Next(1,5)}
            $Graph.FillEllipse($Pigment[$Rng.Next(0,5)],$Rng.Next(-5,512),$Rng.Next(-5,512),$Size,$Size)
        }
        foreach($Brush in $Pigment){$Brush.Dispose()}
    }
    $Graph.Dispose();$Map.Save((Join-Path $Out ($Surface+'.png')),[System.Drawing.Imaging.ImageFormat]::Png);$Map.Dispose()
}
