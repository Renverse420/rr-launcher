# Draws the launcher's banner (640x480, the frame around the text console) and its Homebrew Channel icon (128x48).
# The console's place is fixed in source/gui.c: x 70, y 114, 502 x 300.   powershell -File make_art.ps1
Add-Type -AssemblyName System.Drawing
$dir = Split-Path -Parent $MyInvocation.MyCommand.Path
function New-Canvas([int]$w, [int]$h) {
  $bmp = New-Object System.Drawing.Bitmap($w, $h, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = 'AntiAlias'; $g.TextRenderingHint = 'AntiAliasGridFit'; $g.InterpolationMode = 'HighQualityBicubic'
  return $bmp, $g
}
function Fill-Background($g, [int]$w, [int]$h) {
  $rect = New-Object System.Drawing.Rectangle(0, 0, $w, $h)
  $brush = New-Object System.Drawing.Drawing2D.LinearGradientBrush($rect, [System.Drawing.Color]::FromArgb(10, 14, 44), [System.Drawing.Color]::FromArgb(6, 6, 18), 90)
  $blend = New-Object System.Drawing.Drawing2D.ColorBlend(3)
  $blend.Colors = [System.Drawing.Color]::FromArgb(14, 22, 66), [System.Drawing.Color]::FromArgb(46, 20, 92), [System.Drawing.Color]::FromArgb(6, 8, 24)
  $blend.Positions = 0.0, 0.45, 1.0
  $brush.InterpolationColors = $blend
  $g.FillRectangle($brush, $rect)
  # slanted light bands, faint
  for ($i = -2; $i -lt 9; $i++) {
    $x = $i * ($w / 6.0)
    $band = New-Object System.Drawing.Drawing2D.GraphicsPath
    $band.AddPolygon(@((New-Object System.Drawing.PointF($x, $h)), (New-Object System.Drawing.PointF(($x + $w / 14.0), $h)), (New-Object System.Drawing.PointF(($x + $w / 14.0 + $h * 0.45), 0)), (New-Object System.Drawing.PointF(($x + $h * 0.45), 0))))
    $g.FillPath((New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(14, 120, 190, 255))), $band)
  }
}
function Draw-Glow($g, [single]$cx, [single]$cy, [single]$rx, [single]$ry, [System.Drawing.Color]$color) {
  $path = New-Object System.Drawing.Drawing2D.GraphicsPath
  $path.AddEllipse($cx - $rx, $cy - $ry, 2 * $rx, 2 * $ry)
  $glow = New-Object System.Drawing.Drawing2D.PathGradientBrush($path)
  $glow.CenterColor = $color; $glow.SurroundColors = @([System.Drawing.Color]::FromArgb(0, $color.R, $color.G, $color.B))
  $g.FillPath($glow, $path)
}
function Draw-Title($g, [string]$text, [single]$cx, [single]$cy, [single]$size, [System.Drawing.Color]$top, [System.Drawing.Color]$bottom) {
  $font = New-Object System.Drawing.Font('Arial Black', $size, [System.Drawing.FontStyle]::Italic, [System.Drawing.GraphicsUnit]::Pixel)
  $format = New-Object System.Drawing.StringFormat; $format.Alignment = 'Center'; $format.LineAlignment = 'Center'
  $path = New-Object System.Drawing.Drawing2D.GraphicsPath
  $path.AddString($text, $font.FontFamily, [int]$font.Style, $size, (New-Object System.Drawing.PointF($cx, $cy)), $format)
  $outline = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(255, 8, 8, 24), ($size / 5.0)); $outline.LineJoin = 'Round'
  $g.DrawPath($outline, $path)
  $bounds = $path.GetBounds()
  $fill = New-Object System.Drawing.Drawing2D.LinearGradientBrush((New-Object System.Drawing.RectangleF($bounds.X, ($bounds.Y - 1), $bounds.Width, ($bounds.Height + 2))), $top, $bottom, 90)
  $g.FillPath($fill, $path)
}
function Round-Rect([single]$x, [single]$y, [single]$w, [single]$h, [single]$r) {
  $p = New-Object System.Drawing.Drawing2D.GraphicsPath
  $p.AddArc($x, $y, 2*$r, 2*$r, 180, 90); $p.AddArc($x + $w - 2*$r, $y, 2*$r, 2*$r, 270, 90)
  $p.AddArc($x + $w - 2*$r, $y + $h - 2*$r, 2*$r, 2*$r, 0, 90); $p.AddArc($x, $y + $h - 2*$r, 2*$r, 2*$r, 90, 90); $p.CloseFigure()
  return $p
}

# banner
$bmp, $g = New-Canvas 640 480
Fill-Background $g 640 480
Draw-Glow $g 320 52 300 70 ([System.Drawing.Color]::FromArgb(120, 90, 160, 255))
Draw-Title $g 'LUMINOUS' 320 36 50 ([System.Drawing.Color]::White) ([System.Drawing.Color]::FromArgb(255, 190, 215, 255))
Draw-Title $g 'REDUX' 320 78 30 ([System.Drawing.Color]::FromArgb(255, 255, 236, 140)) ([System.Drawing.Color]::FromArgb(255, 255, 170, 40))
$g.FillPath((New-Object System.Drawing.SolidBrush([System.Drawing.Color]::White)), (Round-Rect 59 101 523 318 9))
$g.FillPath((New-Object System.Drawing.SolidBrush([System.Drawing.Color]::Black)), (Round-Rect 65 107 511 306 5))
$g.Dispose(); $bmp.Save("$dir\banner4_3.png", [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()

# icon
$bmp, $g = New-Canvas 128 48
Fill-Background $g 128 48
Draw-Glow $g 64 24 70 26 ([System.Drawing.Color]::FromArgb(110, 90, 160, 255))
Draw-Title $g 'LUMINOUS' 64 17 19 ([System.Drawing.Color]::White) ([System.Drawing.Color]::FromArgb(255, 190, 215, 255))
Draw-Title $g 'REDUX' 64 35 13 ([System.Drawing.Color]::FromArgb(255, 255, 236, 140)) ([System.Drawing.Color]::FromArgb(255, 255, 170, 40))
$g.Dispose(); $bmp.Save("$dir\icon.png", [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
'done'
