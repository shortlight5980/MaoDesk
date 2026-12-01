#requires -Version 7
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$folder = Join-Path $PSScriptRoot '../outputs/角色选稿'
$rig = Get-Content -Raw -Encoding utf8 -LiteralPath (Join-Path $PSScriptRoot 'MaoDesk/rig_anchors.json') | ConvertFrom-Json
$variants = @('A-清爽赛璐璐', 'B-柔绒厚涂', 'C-手绘绘本')
$board = [Drawing.Bitmap]::new(1200, 736)
$graphics = [Drawing.Graphics]::FromImage($board)
$title = [Drawing.Font]::new('Microsoft YaHei UI', 30, [Drawing.FontStyle]::Bold, [Drawing.GraphicsUnit]::Pixel)
$label = [Drawing.Font]::new('Microsoft YaHei UI', 22, [Drawing.FontStyle]::Bold, [Drawing.GraphicsUnit]::Pixel)
$note = [Drawing.Font]::new('Microsoft YaHei UI', 17, [Drawing.GraphicsUnit]::Pixel)
$ink = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#222B2C'))
$muted = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#455754'))
$dark = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#414949'))
$pale = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#E6EEEE'))
$line = [Drawing.Pen]::new([Drawing.ColorTranslator]::FromHtml('#D4DDDA'))
$center = [Drawing.StringFormat]::new()
$center.Alignment = [Drawing.StringAlignment]::Center

try {
    $graphics.Clear([Drawing.ColorTranslator]::FromHtml('#F6F8F7'))
    $graphics.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $graphics.PixelOffsetMode = [Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $graphics.TextRenderingHint = [Drawing.Text.TextRenderingHint]::AntiAliasGridFit
    $graphics.DrawString('小猫桌宠 · 角色选稿', $title, $ink, 30, 16)
    $graphics.DrawString("标准尺寸  $($rig.canvas[0]) × $($rig.canvas[1])", $note, $muted, 995, 29)
    $graphics.DrawLine($line, 34, 71, 1166, 71)
    $graphics.FillRectangle($dark, 0, 468, 1200, 268)
    $graphics.DrawString('深色桌面 · 65% 缩放', $note, $pale, 31, 481)

    for ($i = 0; $i -lt $variants.Count; $i++) {
        $x = 200 + 400 * $i
        $graphics.DrawString($variants[$i].Replace('-', '   '), $label, $ink, [Drawing.PointF]::new($x, 86), $center)
        $image = [Drawing.Bitmap]::new((Join-Path $folder ($variants[$i] + '.png')))
        try {
            foreach ($row in @(@(1.0, 132), @(0.65, 516))) {
                $scale = [Math]::Min($rig.canvas[0] / $image.Width, $rig.canvas[1] / $image.Height) * $row[0]
                $width = [int][Math]::Round($image.Width * $scale)
                $height = [int][Math]::Round($image.Height * $scale)
                $frame = [Drawing.Rectangle]::new($x - ($width / 2), $row[1], $width, $height)
                $graphics.DrawImage($image, $frame, 0, 0, $image.Width, $image.Height, [Drawing.GraphicsUnit]::Pixel)
            }
        } finally {
            $image.Dispose()
        }
    }
    $board.Save((Join-Path $folder 'ABC-角色对照.png'), [Drawing.Imaging.ImageFormat]::Png)
} finally {
    foreach ($item in @($center, $line, $pale, $dark, $muted, $ink, $note, $label, $title, $graphics, $board)) {
        $item.Dispose()
    }
}
