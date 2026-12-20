# Draws the launcher's banner (640x480, the frame around the text console) and its Homebrew Channel icon (128x48), in the look of CTGP Classic's menus.
# The console's place is fixed in source/gui.c: x 70, y 114, 502 x 300.   powershell -File make_art.ps1
Add-Type -AssemblyName System.Drawing
$dir = Split-Path -Parent $MyInvocation.MyCommand.Path
$orange = [System.Drawing.Color]::FromArgb(255, 238, 82, 26)
function New-Canvas([int]$w, [int]$h) {
  $bmp = New-Object System.Drawing.Bitmap($w, $h, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = 'AntiAlias'; $g.TextRenderingHint = 'AntiAliasGridFit'; $g.InterpolationMode = 'HighQualityBicubic'
  return $bmp, $g
}
# slate grey with fine lines across, as behind the game's menus
function Fill-Background($g, [int]$w, [int]$h, [int]$step) {
  $rect = New-Object System.Drawing.Rectangle(0, 0, $w, $h)
  $brush = New-Object System.Drawing.Drawing2D.LinearGradientBrush($rect, [System.Drawing.Color]::Black, [System.Drawing.Color]::Black, 90)
  $blend = New-Object System.Drawing.Drawing2D.ColorBlend(3)
  $blend.Colors = [System.Drawing.Color]::FromArgb(40, 41, 48), [System.Drawing.Color]::FromArgb(86, 89, 104), [System.Drawing.Color]::FromArgb(44, 46, 58)
  $blend.Positions = 0.0, 0.5, 1.0
  $brush.InterpolationColors = $blend
  $g.FillRectangle($brush, $rect)
  $line = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(34, 0, 0, 0))
  for ($y = 0; $y -lt $h; $y += $step) { $g.FillRectangle($line, 0, $y, $w, [int]($step / 2)) }
}
# a checkered flag's corner: cells from the right edge, fewer from row to row
function Draw-Checkers($g, [single]$right, [single]$top, [single]$cell, [int[]]$counts, [System.Drawing.Color]$color) {
  $brush = New-Object System.Drawing.SolidBrush($color)
  for ($row = 0; $row -lt $counts.Count; $row++) {
    for ($i = 0; $i -lt $counts[$row]; $i++) { if ((($row + $i) % 2) -eq 0) { $g.FillRectangle($brush, ($right - ($i + 1) * $cell), ($top + $row * $cell), $cell, $cell) } }
  }
}
function Draw-Title($g, [string]$text, [single]$cx, [single]$cy, [single]$size, [System.Drawing.Color]$top, [System.Drawing.Color]$bottom) {
  $font = New-Object System.Drawing.Font('Arial Black', $size, [System.Drawing.FontStyle]::Italic, [System.Drawing.GraphicsUnit]::Pixel)
  $format = New-Object System.Drawing.StringFormat; $format.Alignment = 'Center'; $format.LineAlignment = 'Center'
  $path = New-Object System.Drawing.Drawing2D.GraphicsPath
  $path.AddString($text, $font.FontFamily, [int]$font.Style, $size, (New-Object System.Drawing.PointF($cx, $cy)), $format)
  $outline = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(255, 10, 10, 12), ($size / 5.0)); $outline.LineJoin = 'Round'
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
# a band along the top or the bottom: black, its orange edge an S from one height to another
function Draw-Band($g, [single]$left, [single]$right, [single]$w, [single]$edge) { # $edge: 0 for the top band, the picture's height for the bottom one
  $path = New-Object System.Drawing.Drawing2D.GraphicsPath
  $path.AddLine(0, $edge, 0, $left)
  $path.AddBezier([single]0, $left, [single]($w * 0.16), $left, [single]($w * 0.14), $right, [single]($w * 0.30), $right)
  $path.AddLine([single]($w * 0.30), $right, $w, $right); $path.AddLine($w, $right, $w, $edge); $path.CloseFigure()
  $g.FillPath((New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(255, 12, 8, 8))), $path)
  $line = New-Object System.Drawing.Drawing2D.GraphicsPath
  $line.AddBezier([single]-4, $left, [single]($w * 0.16), $left, [single]($w * 0.14), $right, [single]($w * 0.30), $right)
  $line.AddLine([single]($w * 0.30), $right, [single]($w + 4), $right)
  $g.DrawPath((New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(255, 96, 26, 8), 8)), $line)
  $g.DrawPath((New-Object System.Drawing.Pen($orange, 4)), $line)
}

# banner
$bmp, $g = New-Canvas 640 480
Fill-Background $g 640 480 8
Draw-Band $g 76 62 640 0
Draw-Band $g 432 450 640 480
Draw-Checkers $g 640 0 14 @(9, 8, 5, 4) ([System.Drawing.Color]::FromArgb(255, 246, 206, 184))
Draw-Checkers $g 640 454 14 @(9, 10) $orange
Draw-Title $g 'CTGP' 320 36 52 ([System.Drawing.Color]::White) ([System.Drawing.Color]::FromArgb(255, 168, 172, 184))
Draw-Title $g 'CLASSIC' 320 79 30 ([System.Drawing.Color]::FromArgb(255, 255, 196, 96)) ([System.Drawing.Color]::FromArgb(255, 238, 82, 26))
$g.FillPath((New-Object System.Drawing.SolidBrush($orange)), (Round-Rect 59 101 523 318 9))
$g.FillPath((New-Object System.Drawing.SolidBrush([System.Drawing.Color]::Black)), (Round-Rect 65 107 511 306 5))
$g.Dispose(); $bmp.Save("$dir\banner4_3.png", [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()

# icon
$bmp, $g = New-Canvas 128 48
Fill-Background $g 128 48 4
$g.FillRectangle((New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(255, 12, 8, 8))), 0, 0, 128, 6)
$g.FillRectangle((New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(255, 12, 8, 8))), 0, 42, 128, 6)
$g.FillRectangle((New-Object System.Drawing.SolidBrush($orange)), 0, 5, 128, 2)
$g.FillRectangle((New-Object System.Drawing.SolidBrush($orange)), 0, 41, 128, 2)
Draw-Checkers $g 128 0 5 @(5, 4, 3) ([System.Drawing.Color]::FromArgb(255, 246, 206, 184))
Draw-Checkers $g 25 33 5 @(3, 4, 5) $orange
Draw-Title $g 'CTGP' 64 16 21 ([System.Drawing.Color]::White) ([System.Drawing.Color]::FromArgb(255, 168, 172, 184))
Draw-Title $g 'CLASSIC' 64 34 14 ([System.Drawing.Color]::FromArgb(255, 255, 196, 96)) ([System.Drawing.Color]::FromArgb(255, 238, 82, 26))
$g.Dispose(); $bmp.Save("$dir\icon.png", [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
'done'
