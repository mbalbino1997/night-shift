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
