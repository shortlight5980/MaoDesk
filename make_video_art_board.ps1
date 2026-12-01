#requires -Version 7
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$references = Join-Path $PSScriptRoot 'video-art-references'
$art = Join-Path $PSScriptRoot '../outputs/原片对齐选稿'
$poses = @(
    @{
        Label = '待机'; Time = '0.00 s'; Reference = 'idle-000.png'; Files = @('A-待机.png', 'B-待机.png')
        Bounds = @(@(90,55,1152,1226), @(93,79,1123,1212)); Center = 176; Floor = 343; Height = 322
    },
    @{
        Label = '搭鼠标'; Time = '2.80 s'; Reference = 'reach-084.png'; Files = @('A-伸爪.png', 'B-伸爪.png')
        Bounds = @(@(66,72,1182,1219), @(88,90,1125,1210)); Center = 175; Floor = 340; Height = 315
    }
)
$columns = @(124, 492, 860)
$headings = @('视频原帧', 'A   平涂剪影', 'B   前爪带细线')
$board = [Drawing.Bitmap]::new(1240, 870)
$graphics = [Drawing.Graphics]::FromImage($board)
$title = [Drawing.Font]::new('Microsoft YaHei UI', 30, [Drawing.FontStyle]::Bold, [Drawing.GraphicsUnit]::Pixel)
$label = [Drawing.Font]::new('Microsoft YaHei UI', 22, [Drawing.FontStyle]::Bold, [Drawing.GraphicsUnit]::Pixel)
$small = [Drawing.Font]::new('Segoe UI', 18, [Drawing.GraphicsUnit]::Pixel)
$ink = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#202B29'))
$muted = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#56655F'))
$backdrop = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#C4C5BF'))
$divider = [Drawing.Pen]::new([Drawing.ColorTranslator]::FromHtml('#D5D9D6'))
$center = [Drawing.StringFormat]::new()
$center.Alignment = [Drawing.StringAlignment]::Center

try {
    $graphics.Clear([Drawing.ColorTranslator]::FromHtml('#F5F6F4'))
    $graphics.TextRenderingHint = [Drawing.Text.TextRenderingHint]::AntiAliasGridFit
    $graphics.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $graphics.PixelOffsetMode = [Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $graphics.DrawString('小猫桌宠 · 原片对照', $title, $ink, 24, 12)
    $graphics.DrawLine($divider, 27, 61, 1211, 61)
    for ($col = 0; $col -lt $columns.Count; $col++) {
        $graphics.DrawString($headings[$col], $label, $ink, [Drawing.PointF]::new($columns[$col] + 176, 70), $center)
    }
    for ($row = 0; $row -lt $poses.Count; $row++) {
        $pose = $poses[$row]
        $top = 108 + $row * 379
        $graphics.DrawString($pose.Label, $label, $ink, 23, $top + 145)
        $graphics.DrawString($pose.Time, $small, $muted, 24, $top + 181)
        $frame = [Drawing.Bitmap]::new((Join-Path $references $pose.Reference))
        try { $graphics.DrawImageUnscaled($frame, $columns[0], $top) } finally { $frame.Dispose() }

        for ($index = 0; $index -lt 2; $index++) {
            $left = $columns[$index + 1]
            $cell = [Drawing.Rectangle]::new($left, $top, 352, 364)
            $graphics.FillRectangle($backdrop, $cell)
            $bounds = $pose.Bounds[$index]
            # Register both drawings to the filmed height and baseline without stretching either axis.
            $scale = $pose.Height / ($bounds[3] - $bounds[1])
            $x = $left + $pose.Center - $scale * ($bounds[0] + $bounds[2]) / 2
            $y = $top + $pose.Floor - $scale * $bounds[3]
            $sprite = [Drawing.Bitmap]::new((Join-Path $art $pose.Files[$index]))
            try {
                $graphics.SetClip($cell)
                $destination = [Drawing.Rectangle]::new([int]$x, [int]$y, [int]($scale * $sprite.Width), [int]($scale * $sprite.Height))
                $graphics.DrawImage($sprite, $destination, 0, 0, $sprite.Width, $sprite.Height, [Drawing.GraphicsUnit]::Pixel)
            } finally {
                $graphics.ResetClip()
                $sprite.Dispose()
            }
        }
    }
    $board.Save((Join-Path $art '原帧与两版选稿.png'), [Drawing.Imaging.ImageFormat]::Png)
} finally {
    foreach ($item in @($center, $divider, $backdrop, $muted, $ink, $small, $label, $title, $graphics, $board)) {
        $item.Dispose()
    }
}
