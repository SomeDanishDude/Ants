# Draws the pixel-ant icon into AntColony/assets (icon.png + icon.ico used by the exe).
Add-Type -AssemblyName System.Drawing

$art = @(
  '................',
  '..............A.',
  '.............A..',
  '..L.L.L.....A...',
  '...L.L.L...A....',
  '..GGG.TT.HHH....',
  '.GGGGPTTTHHHH...',
  '.GqGGPTTTHkHH...',
  '.GGGG.TT.HHH....',
  '..GG.L.L.L......',
  '....L.L...L.....',
  '...L...L...L....',
  '................',
  '................',
  '................',
  '................'
)
$colors = @{
  'G' = [System.Drawing.Color]::FromArgb(255, 40, 33, 30)
  'q' = [System.Drawing.Color]::FromArgb(255, 92, 80, 72)
  'P' = [System.Drawing.Color]::FromArgb(255, 34, 28, 26)
  'T' = [System.Drawing.Color]::FromArgb(255, 52, 40, 34)
  'H' = [System.Drawing.Color]::FromArgb(255, 33, 28, 27)
  'k' = [System.Drawing.Color]::FromArgb(255, 90, 78, 70)
  'L' = [System.Drawing.Color]::FromArgb(255, 30, 24, 22)
  'A' = [System.Drawing.Color]::FromArgb(255, 30, 24, 22)
}

function New-Icon([int]$size) {
  $bmp = New-Object System.Drawing.Bitmap $size, $size
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = 'AntiAlias'
  # rounded cream tile with a soil band
  $path = New-Object System.Drawing.Drawing2D.GraphicsPath
  $r = [int]($size * 0.18); $d = $r * 2; $m = [int]($size * 0.03); $s = $size - 2 * $m
  $path.AddArc($m, $m, $d, $d, 180, 90); $path.AddArc($m + $s - $d, $m, $d, $d, 270, 90)
  $path.AddArc($m + $s - $d, $m + $s - $d, $d, $d, 0, 90); $path.AddArc($m, $m + $s - $d, $d, $d, 90, 90)
  $path.CloseFigure()
  $g.FillPath((New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 47, 107, 63))), $path)
  $g.SetClip($path)
  $g.FillRectangle((New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 216, 181, 129))), 0, [int]($size * 0.62), $size, $size)
  $g.FillRectangle((New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 96, 64, 40))), [int]($size * 0.47), [int]($size * 0.62), [int]($size * 0.1), $size)
  $g.ResetClip()
  $g.SmoothingMode = 'None'
  $px = $size / 16.0
  for ($y = 0; $y -lt 16; $y++) {
    for ($x = 0; $x -lt 16; $x++) {
      $c = $art[$y][$x]
      if ($c -ne '.') {
        $b = New-Object System.Drawing.SolidBrush $colors[[string]$c]
        $g.FillRectangle($b, [float]($x * $px), [float](($y + 1.6) * $px), [float]$px, [float]$px)
      }
    }
  }
  $g.Dispose()
  return $bmp
}

$out = Join-Path $PSScriptRoot '..\AntColony\assets'
New-Item -ItemType Directory -Force $out | Out-Null
$png64 = New-Icon 64
$png64.Save((Join-Path $out 'icon.png'), [System.Drawing.Imaging.ImageFormat]::Png)

# ICO containing 256, 64, 48, 32 and 16 px PNG images
$sizes = 256, 64, 48, 32, 16
$images = foreach ($sz in $sizes) {
  $bmp = New-Icon $sz
  $ms = New-Object System.IO.MemoryStream
  $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
  , $ms.ToArray()
}
$fs = [System.IO.File]::Create((Join-Path $out 'icon.ico'))
$bw = New-Object System.IO.BinaryWriter $fs
$bw.Write([uint16]0); $bw.Write([uint16]1); $bw.Write([uint16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($k = 0; $k -lt $sizes.Count; $k++) {
  $sz = $sizes[$k]
  $bw.Write([byte]($(if ($sz -ge 256) { 0 } else { $sz })))
  $bw.Write([byte]($(if ($sz -ge 256) { 0 } else { $sz })))
  $bw.Write([byte]0); $bw.Write([byte]0)
  $bw.Write([uint16]1); $bw.Write([uint16]32)
  $bw.Write([uint32]$images[$k].Length); $bw.Write([uint32]$offset)
  $offset += $images[$k].Length
}
foreach ($img in $images) { $bw.Write($img) }
$bw.Close()
Write-Host "Icons written to $out"
