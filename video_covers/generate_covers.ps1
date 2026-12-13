Add-Type -AssemblyName System.Drawing

$ErrorActionPreference = "Stop"

$W = 1920
$H = 1080
$OutDir = Split-Path -Parent $MyInvocation.MyCommand.Path

function New-Color([int]$r, [int]$g, [int]$b, [int]$a = 255) {
    return [System.Drawing.Color]::FromArgb($a, $r, $g, $b)
}

$Navy = New-Color 7 18 34
$Navy2 = New-Color 12 38 64
$Cyan = New-Color 74 221 255
$Green = New-Color 38 235 170
$Blue = New-Color 61 128 255
$Red = New-Color 255 82 102
$Amber = New-Color 255 196 87
$White = New-Color 246 251 255
$Muted = New-Color 166 190 210
$Panel = New-Color 19 52 82 205
$Panel2 = New-Color 15 33 55 190

function New-Font($name, [float]$size, $style = [System.Drawing.FontStyle]::Regular) {
    return New-Object System.Drawing.Font($name, $size, $style, [System.Drawing.GraphicsUnit]::Pixel)
}

$FontName = "Noto Sans SC"
$TitleFont = New-Font $FontName 78 ([System.Drawing.FontStyle]::Bold)
$LongTitleFont = New-Font $FontName 54 ([System.Drawing.FontStyle]::Bold)
$SubFont = New-Font $FontName 34 ([System.Drawing.FontStyle]::Regular)
$SmallFont = New-Font $FontName 25 ([System.Drawing.FontStyle]::Regular)
$ChipFont = New-Font $FontName 25 ([System.Drawing.FontStyle]::Bold)
$NumFont = New-Font $FontName 36 ([System.Drawing.FontStyle]::Bold)
$TinyFont = New-Font $FontName 20 ([System.Drawing.FontStyle]::Regular)
$CreditFont = New-Font $FontName 30 ([System.Drawing.FontStyle]::Bold)
$EndingTitleFont = New-Font $FontName 88 ([System.Drawing.FontStyle]::Bold)
$EndingSubFont = New-Font $FontName 42 ([System.Drawing.FontStyle]::Regular)

function New-RoundRectPath([float]$x, [float]$y, [float]$w, [float]$h, [float]$r) {
    $p = New-Object System.Drawing.Drawing2D.GraphicsPath
    $d = $r * 2
    $p.AddArc($x, $y, $d, $d, 180, 90)
    $p.AddArc($x + $w - $d, $y, $d, $d, 270, 90)
    $p.AddArc($x + $w - $d, $y + $h - $d, $d, $d, 0, 90)
    $p.AddArc($x, $y + $h - $d, $d, $d, 90, 90)
    $p.CloseFigure()
    return $p
}

function Fill-RoundRect($g, [System.Drawing.Brush]$brush, [float]$x, [float]$y, [float]$w, [float]$h, [float]$r) {
    $p = New-RoundRectPath $x $y $w $h $r
    $g.FillPath($brush, $p)
    $p.Dispose()
}

function Draw-RoundRect($g, [System.Drawing.Pen]$pen, [float]$x, [float]$y, [float]$w, [float]$h, [float]$r) {
    $p = New-RoundRectPath $x $y $w $h $r
    $g.DrawPath($pen, $p)
    $p.Dispose()
}

function Draw-Text($g, [string]$text, $font, $brush, [float]$x, [float]$y, [float]$w, [float]$h, [string]$align = "Near") {
    $sf = New-Object System.Drawing.StringFormat
    $sf.Alignment = [System.Drawing.StringAlignment]::$align
    $sf.LineAlignment = [System.Drawing.StringAlignment]::Near
    $sf.Trimming = [System.Drawing.StringTrimming]::EllipsisWord
    $sf.FormatFlags = 0
    $rect = New-Object System.Drawing.RectangleF($x, $y, $w, $h)
    $g.DrawString($text, $font, $brush, $rect, $sf)
    $sf.Dispose()
}

function Draw-GlowCircle($g, [float]$cx, [float]$cy, [float]$r, [System.Drawing.Color]$color) {
    for ($i = 9; $i -ge 1; $i--) {
        $a = [int](10 + $i * 8)
        $c = [System.Drawing.Color]::FromArgb($a, $color.R, $color.G, $color.B)
        $b = New-Object System.Drawing.SolidBrush($c)
        $rr = $r + ($i * 18)
        $g.FillEllipse($b, $cx - $rr, $cy - $rr, $rr * 2, $rr * 2)
        $b.Dispose()
    }
}

function Draw-Grid($g) {
    $pen = New-Object System.Drawing.Pen((New-Color 80 150 190 38), 1)
    for ($x = 0; $x -le $W; $x += 80) {
        $g.DrawLine($pen, $x, 0, $x, $H)
    }
    for ($y = 0; $y -le $H; $y += 80) {
        $g.DrawLine($pen, 0, $y, $W, $y)
    }
    $pen.Dispose()
}

function Draw-Base($g, [System.Drawing.Color]$accent) {
    $rect = New-Object System.Drawing.Rectangle(0, 0, $W, $H)
    $bg = New-Object System.Drawing.Drawing2D.LinearGradientBrush($rect, $Navy, $Navy2, 22)
    $g.FillRectangle($bg, $rect)
    $bg.Dispose()
    Draw-Grid $g
    Draw-GlowCircle $g 1540 240 150 $accent
    Draw-GlowCircle $g 260 850 170 $Blue

    $linePen = New-Object System.Drawing.Pen((New-Color $accent.R $accent.G $accent.B 80), 3)
    $linePen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $linePen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
    $g.DrawBezier($linePen, 1160, 160, 1370, 80, 1540, 280, 1810, 145)
    $g.DrawBezier($linePen, 60, 920, 260, 760, 420, 980, 700, 850)
    $linePen.Dispose()

    for ($i = 0; $i -lt 22; $i++) {
        $x = 120 + (($i * 137) % 1700)
        $y = 130 + (($i * 89) % 820)
        $b = New-Object System.Drawing.SolidBrush((New-Color $accent.R $accent.G $accent.B 80))
        $g.FillEllipse($b, $x, $y, 5, 5)
        $b.Dispose()
    }
}

function Draw-Chips($g, [string[]]$chips, [float]$x, [float]$y, [System.Drawing.Color]$accent) {
    $cursor = $x
    foreach ($chip in $chips) {
        $size = $g.MeasureString($chip, $ChipFont)
        $cw = [math]::Ceiling($size.Width) + 38
        $brush = New-Object System.Drawing.SolidBrush((New-Color $accent.R $accent.G $accent.B 42))
        $pen = New-Object System.Drawing.Pen((New-Color $accent.R $accent.G $accent.B 150), 2)
        Fill-RoundRect $g $brush $cursor $y $cw 48 24
        Draw-RoundRect $g $pen $cursor $y $cw 48 24
        Draw-Text $g $chip $ChipFont (New-Object System.Drawing.SolidBrush($White)) ($cursor + 19) ($y + 8) ($cw - 38) 36
        $brush.Dispose()
        $pen.Dispose()
        $cursor += $cw + 18
    }
}

function Draw-Header($g, [string]$num, [string]$kicker, [System.Drawing.Color]$accent) {
    $b = New-Object System.Drawing.SolidBrush((New-Color $accent.R $accent.G $accent.B 48))
    $p = New-Object System.Drawing.Pen((New-Color $accent.R $accent.G $accent.B 170), 2)
    Fill-RoundRect $g $b 120 82 218 56 28
    Draw-RoundRect $g $p 120 82 218 56 28
    Draw-Text $g $num $NumFont (New-Object System.Drawing.SolidBrush($White)) 146 91 166 44 "Center"
    if ($kicker.Length -gt 0) {
        Draw-Text $g $kicker $SmallFont (New-Object System.Drawing.SolidBrush($Muted)) 364 94 900 40
    }
    $b.Dispose()
    $p.Dispose()
}

function Draw-Credits($g, [string]$text, [System.Drawing.Color]$accent) {
    if ($text.Length -eq 0) {
        return
    }

    $brush = New-Object System.Drawing.SolidBrush((New-Color $accent.R $accent.G $accent.B 34))
    $pen = New-Object System.Drawing.Pen((New-Color $accent.R $accent.G $accent.B 125), 2)
    Fill-RoundRect $g $brush 1220 835 570 66 28
    Draw-RoundRect $g $pen 1220 835 570 66 28
    Draw-Text $g $text $CreditFont (New-Object System.Drawing.SolidBrush($White)) 1246 850 518 42 "Center"
    $brush.Dispose()
    $pen.Dispose()
}

function Draw-EndingCard($g, [System.Drawing.Color]$accent) {
    $panelBrush = New-Object System.Drawing.SolidBrush((New-Color 9 25 42 242))
    $panelPen = New-Object System.Drawing.Pen((New-Color $accent.R $accent.G $accent.B 120), 2)
    Fill-RoundRect $g $panelBrush 130 225 850 430 42
    Draw-RoundRect $g $panelPen 130 225 850 430 42
    Draw-Text $g "THANKS FOR" $EndingTitleFont (New-Object System.Drawing.SolidBrush($White)) 178 300 760 108 "Center"
    Draw-Text $g "WATCHING" $EndingTitleFont (New-Object System.Drawing.SolidBrush($White)) 178 435 760 108 "Center"
    Draw-Text $g "感谢观看" $EndingSubFont (New-Object System.Drawing.SolidBrush($Muted)) 178 558 760 72 "Center"
    $panelBrush.Dispose()
    $panelPen.Dispose()
}

function Draw-Device($g, [float]$cx, [float]$cy, [System.Drawing.Color]$accent) {
    $strap = New-Object System.Drawing.SolidBrush((New-Color 18 42 64 230))
    Fill-RoundRect $g $strap ($cx - 78) ($cy - 280) 156 560 76
    $strap.Dispose()
    $ringPen = New-Object System.Drawing.Pen((New-Color $accent.R $accent.G $accent.B 210), 8)
    $screenBrush = New-Object System.Drawing.SolidBrush((New-Color 8 16 28 240))
    $g.FillEllipse($screenBrush, $cx - 132, $cy - 132, 264, 264)
    $g.DrawEllipse($ringPen, $cx - 132, $cy - 132, 264, 264)
    $ringPen.Dispose()
    $screenBrush.Dispose()
    $heartPen = New-Object System.Drawing.Pen($Red, 8)
    $g.DrawBezier($heartPen, $cx - 60, $cy - 14, $cx - 92, $cy - 58, $cx - 20, $cy - 78, $cx, $cy - 30)
    $g.DrawBezier($heartPen, $cx, $cy - 30, $cx + 20, $cy - 78, $cx + 92, $cy - 58, $cx + 60, $cy - 14)
    $g.DrawBezier($heartPen, $cx - 60, $cy - 14, $cx - 36, $cy + 34, $cx - 12, $cy + 58, $cx, $cy + 78)
    $g.DrawBezier($heartPen, $cx + 60, $cy - 14, $cx + 36, $cy + 34, $cx + 12, $cy + 58, $cx, $cy + 78)
    $heartPen.Dispose()
}

function Draw-Architecture($g, [System.Drawing.Color]$accent) {
    $boxes = @(
        @(1220, 250, "LSM6DSO", "计步 / 运动识别"),
        @(1500, 370, "MAX30105", "PPG 心率 / SpO₂"),
        @(1310, 610, "ST25DV NFC", "手机健康档案"),
        @(1040, 520, "GC9A01", "LVGL 圆屏 UI"),
        @(1540, 710, "DHT11", "温湿度")
    )
    $centerBrush = New-Object System.Drawing.SolidBrush((New-Color 18 63 98 235))
    $centerPen = New-Object System.Drawing.Pen((New-Color $accent.R $accent.G $accent.B 210), 3)
    Fill-RoundRect $g $centerBrush 1185 440 300 126 28
    Draw-RoundRect $g $centerPen 1185 440 300 126 28
    Draw-Text $g "STM32U5A5" $SubFont (New-Object System.Drawing.SolidBrush($White)) 1208 456 254 42 "Center"
    Draw-Text $g "主控与低功耗管理" $SmallFont (New-Object System.Drawing.SolidBrush($Muted)) 1208 504 254 38 "Center"
    $centerBrush.Dispose()
    $centerPen.Dispose()

    foreach ($box in $boxes) {
        $x = [float]$box[0]; $y = [float]$box[1]
        $b = New-Object System.Drawing.SolidBrush($Panel)
        $p = New-Object System.Drawing.Pen((New-Color 110 208 238 130), 2)
        Fill-RoundRect $g $b $x $y 280 96 22
        Draw-RoundRect $g $p $x $y 280 96 22
        Draw-Text $g $box[2] $ChipFont (New-Object System.Drawing.SolidBrush($White)) ($x + 20) ($y + 14) 240 34 "Center"
        Draw-Text $g $box[3] $TinyFont (New-Object System.Drawing.SolidBrush($Muted)) ($x + 20) ($y + 52) 240 28 "Center"
        $p.Dispose()
        $b.Dispose()
    }
    $pen = New-Object System.Drawing.Pen((New-Color $accent.R $accent.G $accent.B 150), 3)
    $g.DrawLine($pen, 1335, 440, 1360, 346)
    $g.DrawLine($pen, 1485, 486, 1500, 418)
    $g.DrawLine($pen, 1335, 566, 1450, 610)
    $g.DrawLine($pen, 1185, 520, 1320, 568)
    $g.DrawLine($pen, 1485, 555, 1540, 720)
    $pen.Dispose()
}

function Draw-Phone($g, [float]$x, [float]$y, [System.Drawing.Color]$accent, [bool]$sos = $false) {
    $phone = New-Object System.Drawing.SolidBrush((New-Color 8 17 30 245))
    $pen = New-Object System.Drawing.Pen((New-Color $accent.R $accent.G $accent.B 210), 5)
    Fill-RoundRect $g $phone $x $y 230 430 38
    Draw-RoundRect $g $pen $x $y 230 430 38
    $bar = New-Object System.Drawing.SolidBrush((New-Color 28 68 96 220))
    Fill-RoundRect $g $bar ($x + 36) ($y + 34) 158 14 7
    $card = New-Object System.Drawing.SolidBrush((New-Color 20 54 76 235))
    Fill-RoundRect $g $card ($x + 26) ($y + 80) 178 92 20
    Fill-RoundRect $g $card ($x + 26) ($y + 190) 178 56 16
    Fill-RoundRect $g $card ($x + 26) ($y + 266) 178 56 16
    $line = New-Object System.Drawing.Pen((New-Color $accent.R $accent.G $accent.B 180), 5)
    if ($sos) {
        $line.Color = $Red
        $g.DrawString("SOS", (New-Font $FontName 44 ([System.Drawing.FontStyle]::Bold)), (New-Object System.Drawing.SolidBrush($Red)), $x + 70, $y + 102)
    } else {
        $g.DrawLine($line, $x + 50, $y + 126, $x + 88, $y + 126)
        $g.DrawLine($line, $x + 112, $y + 126, $x + 176, $y + 126)
    }
    $g.DrawLine($line, $x + 50, $y + 218, $x + 174, $y + 218)
    $g.DrawLine($line, $x + 50, $y + 294, $x + 154, $y + 294)
    $phone.Dispose(); $pen.Dispose(); $bar.Dispose(); $card.Dispose(); $line.Dispose()
}

function Draw-LowPower($g, [System.Drawing.Color]$accent) {
    $moon = New-Object System.Drawing.SolidBrush((New-Color 171 224 255 230))
    $cut = New-Object System.Drawing.SolidBrush($Navy2)
    $g.FillEllipse($moon, 1250, 260, 250, 250)
    $g.FillEllipse($cut, 1322, 218, 250, 250)
    $moon.Dispose(); $cut.Dispose()
    $states = @("显示休眠", "PPG 关断", "IMU 降采样", "STOP2")
    for ($i = 0; $i -lt $states.Count; $i++) {
        $x = 1080 + (($i % 2) * 310)
        $y = 590 + ([math]::Floor($i / 2) * 112)
        $b = New-Object System.Drawing.SolidBrush($Panel)
        Fill-RoundRect $g $b $x $y 270 74 18
        Draw-Text $g $states[$i] $ChipFont (New-Object System.Drawing.SolidBrush($White)) ($x + 20) ($y + 20) 230 40 "Center"
        $b.Dispose()
    }
}

function Draw-SOS($g) {
    $pen = New-Object System.Drawing.Pen($Red, 14)
    $pts = [System.Drawing.PointF[]]@(
        (New-Object System.Drawing.PointF(1380, 260)),
        (New-Object System.Drawing.PointF(1645, 720)),
        (New-Object System.Drawing.PointF(1115, 720)),
        (New-Object System.Drawing.PointF(1380, 260))
    )
    $g.DrawLines($pen, $pts)
    Draw-Text $g "!" (New-Font $FontName 210 ([System.Drawing.FontStyle]::Bold)) (New-Object System.Drawing.SolidBrush($Red)) 1310 410 140 230 "Center"
    $pen.Dispose()
}

function Draw-FeatureIcons($g, [System.Drawing.Color]$accent) {
    for ($i = 0; $i -lt 4; $i++) {
        $x = 1110 + $i * 170
        $y = 310 + (($i % 2) * 170)
        $b = New-Object System.Drawing.SolidBrush((New-Color $accent.R $accent.G $accent.B 46))
        $p = New-Object System.Drawing.Pen((New-Color $accent.R $accent.G $accent.B 170), 4)
        $g.FillEllipse($b, $x, $y, 116, 116)
        $g.DrawEllipse($p, $x, $y, 116, 116)
        $p.Dispose(); $b.Dispose()
    }
    $iconPen = New-Object System.Drawing.Pen($White, 8)
    $g.DrawLine($iconPen, 1140, 368, 1192, 368)
    $g.DrawLine($iconPen, 1166, 342, 1166, 394)
    $g.DrawEllipse($iconPen, 1284, 490, 54, 54)
    $g.DrawLine($iconPen, 1311, 544, 1311, 584)
    $g.DrawRectangle($iconPen, 1454, 344, 52, 52)
    $g.DrawLine($iconPen, 1466, 420, 1520, 420)
    $g.DrawArc($iconPen, 1634, 492, 60, 60, 40, 280)
    $iconPen.Dispose()
}

function Draw-PaymentQr($g) {
    $x = 1270; $y = 270; $s = 22
    $white = New-Object System.Drawing.SolidBrush($White)
    $dark = New-Object System.Drawing.SolidBrush((New-Color 7 18 34))
    Fill-RoundRect $g $white ($x - 34) ($y - 34) 374 374 24
    for ($r = 0; $r -lt 14; $r++) {
        for ($c = 0; $c -lt 14; $c++) {
            if (((($r * 7 + $c * 11 + $r * $c) % 5) -lt 2) -or
                (($r -lt 4 -and $c -lt 4) -or ($r -lt 4 -and $c -gt 9) -or ($r -gt 9 -and $c -lt 4))) {
                $g.FillRectangle($dark, $x + $c * $s, $y + $r * $s, $s - 3, $s - 3)
            }
        }
    }
    $white.Dispose(); $dark.Dispose()
}

function Draw-Cover([hashtable]$c) {
    $bmp = New-Object System.Drawing.Bitmap($W, $H, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::ClearTypeGridFit
    $accent = $c.Accent

    Draw-Base $g $accent
    Draw-Header $g $c.Num $c.Kicker $accent

    if (($c.ContainsKey("EndingOnly")) -and ($c.EndingOnly -eq $true)) {
        Draw-EndingCard $g $accent
        Draw-Device $g 1270 520 $accent
        Draw-Phone $g 1510 350 $accent $false

        $footerPen = New-Object System.Drawing.Pen((New-Color 130 220 245 90), 2)
        $g.DrawLine($footerPen, 120, 934, 1800, 934)
        $footerPen.Dispose()
        Draw-Text $g "Embedded System & Design Competition Demo" $TinyFont (New-Object System.Drawing.SolidBrush((New-Color 180 210 228 170))) 120 962 800 34
        Draw-Text $g "STM32U5 Health Band" $TinyFont (New-Object System.Drawing.SolidBrush((New-Color 180 210 228 170))) 1260 962 540 34 "Far"

        $path = Join-Path $OutDir $c.File
        $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
        $g.Dispose()
        $bmp.Dispose()
        return $path
    }

    $panelBrush = New-Object System.Drawing.SolidBrush($Panel2)
    $panelPen = New-Object System.Drawing.Pen((New-Color $accent.R $accent.G $accent.B 95), 2)
    Fill-RoundRect $g $panelBrush 96 190 980 640 42
    Draw-RoundRect $g $panelPen 96 190 980 640 42
    $panelBrush.Dispose(); $panelPen.Dispose()

    $titleFontToUse = if ($c.Title.Length -gt 24) { $LongTitleFont } else { $TitleFont }
    Draw-Text $g $c.Title $titleFontToUse (New-Object System.Drawing.SolidBrush($White)) 150 258 860 190
    Draw-Text $g $c.Subtitle $SubFont (New-Object System.Drawing.SolidBrush($Muted)) 154 484 790 116
    Draw-Chips $g $c.Chips 154 660 $accent

    $footerPen = New-Object System.Drawing.Pen((New-Color 130 220 245 90), 2)
    $g.DrawLine($footerPen, 120, 934, 1800, 934)
    $footerPen.Dispose()
    Draw-Text $g "Embedded System & Design Competition Demo" $TinyFont (New-Object System.Drawing.SolidBrush((New-Color 180 210 228 170))) 120 962 800 34
    Draw-Text $g "STM32U5 Health Band" $TinyFont (New-Object System.Drawing.SolidBrush((New-Color 180 210 228 170))) 1260 962 540 34 "Far"

    switch ($c.Art) {
        "device" { Draw-Device $g 1400 520 $accent }
        "arch" { Draw-Architecture $g $accent }
        "features" { Draw-FeatureIcons $g $accent; Draw-PaymentQr $g }
        "nfc" {
            Draw-Phone $g 1380 295 $accent $false
            $nfcPen = New-Object System.Drawing.Pen($accent, 8)
            $g.DrawArc($nfcPen, 1160, 420, 170, 170, -55, 110)
            $g.DrawArc($nfcPen, 1115, 375, 260, 260, -55, 110)
            $g.DrawArc($nfcPen, 1070, 330, 350, 350, -55, 110)
            $nfcPen.Dispose()
        }
        "sos" { Draw-SOS $g; Draw-Phone $g 1505 300 $Red $true }
        "low" { Draw-LowPower $g $accent }
        "ending" { Draw-Device $g 1270 520 $accent; Draw-Phone $g 1510 350 $accent $false }
    }

    if ($c.ContainsKey("Credits")) {
        Draw-Credits $g $c.Credits $accent
    }

    $path = Join-Path $OutDir $c.File
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose()
    $bmp.Dispose()
    return $path
}

$covers = @(
    @{
        Num="01 / 07"; Kicker=""; Title="基于 STM32U5A5 的低功耗`n智能手环与 NFC 健康档案系统";
        Subtitle="多传感器健康监测、圆屏中文交互、NFC 手机档案与 SOS 求助闭环";
        Chips=@("STM32U5A5", "健康手环", "NFC 档案", "低功耗"); Accent=$Cyan; Art="device"; Credits="梁日涛  侯冠宇  任嘉诚"; File="cover_01_opening.png"
    },
    @{
        Num="02 / 07"; Kicker="系统架构"; Title="系统架构";
        Subtitle="3.7V 锂电池供电，STM32U5 主控连接运动、心率、环境、显示、NFC 与蜂鸣器模块";
        Chips=@("TP4056", "MT3608", "I2C / SPI / GPIO", "多模块协同"); Accent=$Green; Art="arch"; File="cover_02_system_architecture.png"
    },
    @{
        Num="03 / 07"; Kicker="基础功能演示"; Title="基础功能演示";
        Subtitle="LVGL 中文菜单整合 7 个页面：健康主页、心率、运动、环境、NFC、秒表和支付二维码";
        Chips=@("中文圆屏 UI", "计步", "心率", "温湿度", "秒表 / 支付"); Accent=$Blue; Art="features"; File="cover_03_basic_demo.png"
    },
    @{
        Num="04 / 07"; Kicker="NFC 健康档案"; Title="NFC 健康档案";
        Subtitle="手机靠近即可打开动态健康档案网页，无需安装 App，支持历史趋势与数据导出";
        Chips=@("ST25DV64KC", "动态 URL", "浏览器查看", "FHIR / CSV"); Accent=$Green; Art="nfc"; File="cover_04_nfc_health_record.png"
    },
    @{
        Num="05 / 07"; Kicker="SOS 求助"; Title="SOS 求助";
        Subtitle="长按 USER 键触发 SOS：屏幕警示、蜂鸣器提示，并同步更新 NFC 健康档案状态";
        Chips=@("长按 3 秒", "锁定警示页", "蜂鸣器", "NFC 同步"); Accent=$Red; Art="sos"; File="cover_05_sos.png"
    },
    @{
        Num="06 / 07"; Kicker="低功耗设计"; Title="低功耗设计";
        Subtitle="息屏后关闭显示与 PPG，IMU 降采样，STM32U5 进入 STOP2，并保留多源唤醒";
        Chips=@("STOP2", "显示休眠", "PPG 关断", "RTC / 按键 / 运动唤醒"); Accent=$Cyan; Art="low"; File="cover_06_low_power.png"
    },
    @{
        Num="07 / 07"; Kicker=""; Title="";
        Subtitle="";
        Chips=@(); Accent=$Amber; Art="ending"; EndingOnly=$true; File="cover_07_ending.png"
    }
)

$paths = @()
foreach ($cover in $covers) {
    $paths += Draw-Cover $cover
}

$thumbWidth = 480
$thumbHeight = 270
$sheetWidth = 960
$sheetHeight = 1080
$sheet = New-Object System.Drawing.Bitmap($sheetWidth, $sheetHeight, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$sg = [System.Drawing.Graphics]::FromImage($sheet)
$sg.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
$sg.Clear((New-Color 8 18 30))
for ($i = 0; $i -lt $paths.Count; $i++) {
    $img = [System.Drawing.Image]::FromFile($paths[$i])
    $thumbX = ($i % 2) * $thumbWidth
    $thumbY = [math]::Floor($i / 2) * $thumbHeight
    $sg.DrawImage($img, $thumbX, $thumbY, $thumbWidth, $thumbHeight)
    $img.Dispose()
}
$sheetPath = Join-Path $OutDir "cover_contact_sheet.png"
$sheet.Save($sheetPath, [System.Drawing.Imaging.ImageFormat]::Png)
$sg.Dispose()
$sheet.Dispose()

$paths + $sheetPath

