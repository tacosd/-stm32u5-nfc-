Add-Type -AssemblyName System.Drawing

$ErrorActionPreference = "Stop"

$Source = "D:\Backup\xwechat_files\wxid_ksv5x2ppdn1c22_cd9a\temp\RWTemp\2026-06\9e20f478899dc29eb19741386f9343c8\5b00548e9eed9af6295c38ee9c78c4a6.jpg"
$OutDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$Output = Join-Path $OutDir "hardware_modules_annotated.png"

function New-Color([int]$r, [int]$g, [int]$b, [int]$a = 255) {
    return [System.Drawing.Color]::FromArgb($a, $r, $g, $b)
}

function New-Font($name, [float]$size, $style = [System.Drawing.FontStyle]::Regular) {
    return New-Object System.Drawing.Font($name, $size, $style, [System.Drawing.GraphicsUnit]::Pixel)
}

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

function Draw-Text($g, [string]$text, $font, $brush, [float]$x, [float]$y, [float]$w, [float]$h) {
    $sf = New-Object System.Drawing.StringFormat
    $sf.Alignment = [System.Drawing.StringAlignment]::Center
    $sf.LineAlignment = [System.Drawing.StringAlignment]::Center
    $sf.Trimming = [System.Drawing.StringTrimming]::EllipsisWord
    $rect = New-Object System.Drawing.RectangleF($x, $y, $w, $h)
    $g.DrawString($text, $font, $brush, $rect, $sf)
    $sf.Dispose()
}

function Draw-Callout($g, [string]$title, [string]$subtitle, [int]$boxX, [int]$boxY, [int]$boxW, [int]$boxH, [int]$targetX, [int]$targetY, [System.Drawing.Color]$accent) {
    $bg = New-Object System.Drawing.SolidBrush((New-Color 8 18 30 218))
    $border = New-Object System.Drawing.Pen($accent, 4)
    $line = New-Object System.Drawing.Pen($accent, 5)
    $line.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $line.EndCap = [System.Drawing.Drawing2D.LineCap]::Round

    $anchorX = $boxX + ($boxW / 2)
    $anchorY = $boxY + $boxH
    if ($targetY -lt $boxY) {
        $anchorY = $boxY
    }
    if ($targetX -lt $boxX) {
        $anchorX = $boxX
    } elseif ($targetX -gt ($boxX + $boxW)) {
        $anchorX = $boxX + $boxW
    }

    $shadow = New-Object System.Drawing.SolidBrush((New-Color 0 0 0 90))
    Fill-RoundRect $g $shadow ($boxX + 5) ($boxY + 7) $boxW $boxH 18
    $shadow.Dispose()

    $g.DrawLine($line, $anchorX, $anchorY, $targetX, $targetY)
    $g.FillEllipse((New-Object System.Drawing.SolidBrush($accent)), $targetX - 8, $targetY - 8, 16, 16)
    Fill-RoundRect $g $bg $boxX $boxY $boxW $boxH 18
    Draw-RoundRect $g $border $boxX $boxY $boxW $boxH 18

    $titleFont = New-Font "Noto Sans SC" 33 ([System.Drawing.FontStyle]::Bold)
    $subFont = New-Font "Noto Sans SC" 21 ([System.Drawing.FontStyle]::Regular)
    $white = New-Object System.Drawing.SolidBrush((New-Color 248 252 255))
    $muted = New-Object System.Drawing.SolidBrush((New-Color 190 214 228))
    Draw-Text $g $title $titleFont $white ($boxX + 16) ($boxY + 10) ($boxW - 32) 42
    Draw-Text $g $subtitle $subFont $muted ($boxX + 16) ($boxY + 52) ($boxW - 32) 32

    $titleFont.Dispose()
    $subFont.Dispose()
    $white.Dispose()
    $muted.Dispose()
    $bg.Dispose()
    $border.Dispose()
    $line.Dispose()
}

$srcImg = [System.Drawing.Image]::FromFile($Source)
$bmp = New-Object System.Drawing.Bitmap($srcImg.Width, $srcImg.Height, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
$g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::ClearTypeGridFit
$g.DrawImage($srcImg, 0, 0, $srcImg.Width, $srcImg.Height)

$cyan = New-Color 74 221 255
$green = New-Color 38 235 170
$red = New-Color 255 85 110
$amber = New-Color 255 198 82
$purple = New-Color 178 128 255

Draw-Callout $g "DHT11" "温湿度传感器" 80 96 270 92 430 560 $cyan
Draw-Callout $g "MAX30105" "PPG 心率 / SpO2" 84 980 310 92 390 930 $red
Draw-Callout $g "GC9A01" "240×240 圆形彩屏" 638 74 350 92 820 610 $amber
Draw-Callout $g "无源蜂鸣器" "SOS 提示音" 1046 78 310 92 1148 240 $green
Draw-Callout $g "ST25DV64KC" "NFC 动态标签" 1392 338 280 92 1320 555 $green
Draw-Callout $g "LSM6DSO" "六轴 IMU / 运动唤醒" 1334 1044 330 92 1280 835 $purple

$srcImg.Dispose()
$bmp.Save($Output, [System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose()
$bmp.Dispose()

$Output

