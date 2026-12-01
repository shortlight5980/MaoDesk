#requires -Version 7
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$assets = Join-Path $PSScriptRoot '../assets'
$source = [Drawing.Bitmap]::new((Join-Path $assets 'B-idle.png'))
$atlas = [Drawing.Bitmap]::new(640, 512)

# The cheeks and central crown belong to the face. Each ear continues into it under the fur.
function Get-Roof([int]$x) {
    return 144 + 110 * [Math]::Pow([Math]::Abs(($x - 594) / 191), 2.6)
}
function Set-LayerPixel($x, $y, $color, $opacity) {
    # Solid painted fur in the source has alpha 252-254. Preserve coverage at its edges.
    $coverage = [Math]::Min(1.0, $color.A / 252.0)
    $alpha = [int][Math]::Round(255 * $coverage * [Math]::Clamp([double]$opacity, 0, 1))
    if ($alpha -gt 0) { $atlas.SetPixel($x, $y, [Drawing.Color]::FromArgb($alpha, $color)) }
}
try {
    for ($x = 386; $x -lt 796; $x++) {
        $roof = Get-Roof $x
        $radius = [Math]::Abs($x - 594)
        $chin = 450 - 43 * [Math]::Pow([Math]::Abs(($x - 591) / 169), 3)
        for ($y = 67; $y -lt 452; $y++) {
            $pixel = $source.GetPixel($x, $y)
            if ($y -ge 70) {
                $face = $pixel
                if ($y -ge 214 -and $y -lt 326 -and (($x -ge 452 -and $x -lt 577) -or ($x -ge 611 -and $x -lt 735))) {
                    $face = $source.GetPixel($x, $y + 210)
                }
                Set-LayerPixel ($x-386) ($y-70) $face ([Math]::Min($y-$roof+.5, ($chin-$y)/9))
            }
            if ($y -lt 286 -and $y -lt $roof+26) {
                $innerEdge = 55.5 - .62 * ($y - 149)
                $outerEdge = 174 - .30 * ($y - 226)
                $ear = [Math]::Min(($roof+26-$y)/5, [Math]::Min($radius-$innerEdge+.5, $outerEdge-$radius+.5))
                if ($x -ge 388 -and $x -lt 578) { Set-LayerPixel (420+$x-388) ($y-67) $pixel $ear }
                if ($x -ge 612) { Set-LayerPixel (420+$x-612) (224+$y-67) $pixel $ear }
            }
        }
    }
    # Retain the painted iris boundary. Fill the pupil opening from the neighbouring iris.
    foreach ($eye in @(@(455,0), @(614,124))) {
        for ($y = 216; $y -lt 322; $y++) {
            $first = 120
            $last = -1
            for ($i = 0; $i -lt 116; $i++) {
                $p = $source.GetPixel($eye[0]+$i, $y)
                if ($p.G -gt 76 -and $p.G-$p.B -gt 36) {
                    $first = [Math]::Min($first,$i)
                    $last = $i
                }
            }
            for ($i = $first; $i -le $last; $i++) {
                $p = $source.GetPixel($eye[0]+$i,$y)
                if ($i -gt $first+1 -and $i -lt $last-1 -and ([Math]::Abs($i-60) -lt 18 -and [Math]::Abs($y-268) -lt 37)) {
                    $p = [Drawing.Color]::FromArgb(255,215,248,76)
                }
                $coverage = if ($i -eq $first -or $i -eq $last) { ($p.G-16)/230 } else { 1 }
                Set-LayerPixel ($eye[1]+$i) (396+$y-216) $p $coverage
            }
        }
    }
    $atlas.Save((Join-Path $assets 'B-atlas.png'), [Drawing.Imaging.ImageFormat]::Png)
} finally {
    $atlas.Dispose()
    $source.Dispose()
}
