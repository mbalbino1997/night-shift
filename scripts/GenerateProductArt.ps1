param([Parameter(Mandatory=$true)][string]$Root)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$Catalog = Get-Content (Join-Path $Root 'art\ProductCatalog.json') -Raw | ConvertFrom-Json
$Out = Join-Path $Root 'Saved\ProductArt'
New-Item -ItemType Directory -Force $Out | Out-Null
function Brush([string]$Hex) { New-Object System.Drawing.SolidBrush ([System.Drawing.ColorTranslator]::FromHtml($Hex)) }
function Label($G,[string]$S,[float]$Size,[string]$Color,[float]$X,[float]$Y,[float]$W,[float]$H,[bool]$Bold=$true,[string]$Family='Arial') {
    $Style = if($Bold){[System.Drawing.FontStyle]::Bold}else{[System.Drawing.FontStyle]::Regular}
    $Font=New-Object System.Drawing.Font($Family,$Size,$Style,[System.Drawing.GraphicsUnit]::Pixel)
    $B=Brush $Color
    $Format=New-Object System.Drawing.StringFormat
    $Format.Alignment=[System.Drawing.StringAlignment]::Center
    $Format.LineAlignment=[System.Drawing.StringAlignment]::Center
    $Format.FormatFlags=[System.Drawing.StringFormatFlags]::NoWrap
    $Format.Trimming=[System.Drawing.StringTrimming]::EllipsisCharacter
    $Rect=New-Object System.Drawing.RectangleF($X,$Y,$W,$H)
    while($G.MeasureString($S,$Font).Width -gt $W -and $Size -gt 6) { $Font.Dispose(); $Size-=1; $Font=New-Object System.Drawing.Font($Family,$Size,$Style,[System.Drawing.GraphicsUnit]::Pixel) }
    $G.DrawString($S,$Font,$B,$Rect,$Format); $Font.Dispose(); $B.Dispose(); $Format.Dispose()
}
foreach($P in $Catalog) {
    $Bmp=New-Object System.Drawing.Bitmap(1024,512,[System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
    $G=[System.Drawing.Graphics]::FromImage($Bmp)
    $G.SmoothingMode=[System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $G.TextRenderingHint=[System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
    $Bg=[System.Drawing.ColorTranslator]::FromHtml($P.bg)
    $Accent=[System.Drawing.ColorTranslator]::FromHtml($P.accent)
    $Dark=[System.Drawing.Color]::FromArgb([int]($Bg.R*.48),[int]($Bg.G*.48),[int]($Bg.B*.48))
    $Grad=New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.Rectangle(0,0,1024,512)),$Bg,$Dark,90.0)
    $G.FillRectangle($Grad,0,0,1024,512); $Grad.Dispose()
    $A=Brush $P.accent; $Cream=Brush '#F6EBD4'; $Ink=Brush '#252520'; $White=Brush '#FDF9EC'
    $Rng=New-Object System.Random ([int](17+$P.id.Length*311))
    # Fine print grain and slight design variation, not blank rectangles.
    $Gr=New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(12,255,255,255)); for($I=0;$I -lt 1800;$I++){ $X=$Rng.Next(0,1024); $Y=$Rng.Next(0,512); $G.FillRectangle($Gr,$X,$Y,1,1) }; $Gr.Dispose()
    $G.FillRectangle($A,0,0,1024,22); $G.FillRectangle($A,0,485,1024,27)
    # Large centered front panel in the UV wrap; side and back have real-looking print.
    if($P.art -in @('dairy','water','fruit')) { $G.FillRectangle($Cream,345,54,334,290); $FrontInk='#233E43' } else { $G.FillEllipse($A,352,67,320,317); $FrontInk='#FFFFFF' }
    $G.FillRectangle($Ink,352,46,320,59)
    Label $G $P.brand 39 '#FFF8E8' 358 48 308 54 $true 'Georgia'
    Label $G $P.name 49 $FrontInk 353 110 318 68 $true 'Arial Black'
    Label $G $P.flavor 24 $FrontInk 359 176 306 34 $false
    # Stylized ingredient/food artwork, separate designs for families.
    $FoodColors=@('#D7A352','#F0C16C','#9C5C29','#F9D58B')
    if($P.art -eq 'ramen' -or $P.art -eq 'pasta' -or $P.art -eq 'soup') {
        $G.FillEllipse($Ink,397,242,230,127); $G.FillEllipse($White,404,246,216,111)
        $Sauce=Brush '#B75927'; $G.FillEllipse($Sauce,421,257,182,85); $Sauce.Dispose()
        $Noodle=New-Object System.Drawing.Pen ([System.Drawing.ColorTranslator]::FromHtml('#F3D28A')),5
        for($I=0;$I -lt 24;$I++){ $X=426+$Rng.Next(0,125); $Y=270+$Rng.Next(0,52); $G.DrawArc($Noodle,$X,$Y,40,16,0,270) }; $Noodle.Dispose()
        $Herb=Brush '#477A31'; for($I=0;$I -lt 12;$I++){ $G.FillEllipse($Herb,438+$Rng.Next(0,139),275+$Rng.Next(0,49),7,4) }; $Herb.Dispose()
    } elseif($P.art -in @('snack','cookie','cereal','candy','choc','sandwich')) {
        for($I=0;$I -lt 13;$I++){
            $X=413+$Rng.Next(0,155); $Y=235+$Rng.Next(0,97); $B=Brush ($FoodColors[$I % 4])
            if($P.art -eq 'choc'){ $G.FillRectangle($B,$X,$Y,35,23) }else{ $G.FillEllipse($B,$X,$Y,45,33) }
            $B.Dispose()
            if($P.art -eq 'cookie'){ for($J=0;$J -lt 4;$J++){ $G.FillEllipse($Ink,$X+5+$Rng.Next(0,25),$Y+5+$Rng.Next(0,19),5,5) } }
        }
    } else {
        $G.FillEllipse($White,445,231,134,124); $G.FillEllipse($A,458,244,108,98)
        $G.FillEllipse($Cream,478,259,34,27)
        if($P.art -eq 'water'){ Label $G 'PURE' 31 '#245678' 454 265 116 38 }
        elseif($P.art -eq 'dairy'){ Label $G 'FRESH' 26 '#24476B' 448 265 128 38 }
        else { Label $G 'REAL' 30 '#FFFFFF' 448 265 128 38 }
    }
    $G.FillRectangle($Ink,380,386,264,44)
    Label $G $P.weight 24 '#FFFFFF' 384 389 256 38
    Label $G 'QUALITY  /  USA' 15 '#FFFFFF' 352 442 320 27 $false
    # Nutrition panel, ingredient lines, UPC, lot/best-before, side printing.
    $G.FillRectangle($White,38,64,207,345)
    Label $G 'Nutrition Facts' 26 '#171717' 44 66 195 37
    Label $G 'Serving size 1 package' 14 '#171717' 45 102 193 28 $false
    $G.FillRectangle($Ink,47,135,190,7)
    Label $G 'Calories  160' 26 '#171717' 47 143 190 44
    $G.FillRectangle($Ink,47,190,190,4)
    $Lines=@('Total Fat  7g','Sodium  180mg','Total Carb.  21g','Total Sugars  8g','Protein  3g','Vitamin D  0mcg')
    for($I=0;$I -lt $Lines.Length;$I++){ Label $G $Lines[$I] 15 '#171717' 48 (198+$I*24) 188 23 $false; $G.FillRectangle($Ink,48,(221+$I*24),188,1) }
    Label $G 'Percent Daily Values vary.' 11 '#171717' 46 350 190 33 $false
    $G.FillRectangle($White,762,296,200,119)
    $X=779; while($X -lt 943){ $Bar=$Rng.Next(1,5); $G.FillRectangle($Ink,$X,309,$Bar,72); $X+=$Bar+$Rng.Next(1,4) }
    Label $G ('0  1709  '+$Rng.Next(10000,99999)+'  4') 13 '#161616' 768 384 188 27 $false
    Label $G $P.brand 27 '#FFFFFF' 750 72 220 50 $true 'Georgia'
    Label $G $P.name 24 '#FFFFFF' 750 126 220 42
    Label $G 'DISTRIBUTED BY MILE 17 FOODS' 11 '#FFFFFF' 746 187 228 24 $false
    Label $G 'STORE IN A COOL DRY PLACE' 11 '#FFFFFF' 746 212 228 24 $false
    Label $G 'BEST BEFORE  07/17/27' 13 '#FFFFFF' 746 248 228 25 $false
    if($P.shape -in @('can','cup')) { $Silver=Brush '#B9BDBD'; $G.FillRectangle($Silver,0,0,1024,17); $G.FillRectangle($Silver,0,493,1024,19); $Silver.Dispose() }
    if($P.shape -eq 'bottle'){ $G.FillRectangle($A,0,0,1024,52); $G.FillRectangle($Cream,0,55,1024,42) }
    if($P.shape -in @('bag','pillow','bar')) { for($I=0;$I -lt 1024;$I+=9){ $G.FillRectangle($Ink,$I,3,1,13); $G.FillRectangle($Ink,$I,496,1,13) } }
    $Bmp.Save((Join-Path $Out ($P.id+'.png')),[System.Drawing.Imaging.ImageFormat]::Png)
    $A.Dispose(); $Cream.Dispose(); $Ink.Dispose(); $White.Dispose(); $G.Dispose(); $Bmp.Dispose()
}
Write-Host "Generated $($Catalog.Count) original package textures."
