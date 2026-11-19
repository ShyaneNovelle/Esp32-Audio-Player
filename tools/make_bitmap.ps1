param(
  [Parameter(Mandatory=$true)][string]$src,
  [Parameter(Mandatory=$true)][string]$dst,
  [switch]$invert
)

Add-Type -AssemblyName System.Drawing

$photo = [System.Drawing.Image]::FromFile((Resolve-Path $src).Path)
$small = New-Object System.Drawing.Bitmap 32, 32
$g = [System.Drawing.Graphics]::FromImage($small)
$g.Clear([System.Drawing.Color]::White)
$g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
$g.DrawImage($photo, 0, 0, 32, 32)
$g.Dispose()
$photo.Dispose()

$out = New-Object byte[] 128
for ($y = 0; $y -lt 32; $y++) {
  for ($col = 0; $col -lt 32; $col += 8) {
    $byte = 0
    for ($bit = 0; $bit -lt 8; $bit++) {
      $c = $small.GetPixel($col + $bit, $y)
      $gray = 0.299 * $c.R + 0.587 * $c.G + 0.114 * $c.B
      $lit = $gray -gt 127
      if ($invert) { $lit = -not $lit }
      if ($lit) { $byte = $byte -bor (0x80 -shr $bit) }
    }
    $out[$y * 4 + [int]($col / 8)] = [byte]$byte
  }
}
$small.Dispose()

[System.IO.File]::WriteAllBytes((Join-Path $PWD.Path $dst), $out)
Write-Host "Wrote $($out.Length) bytes"