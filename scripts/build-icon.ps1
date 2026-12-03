$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$iconRoot = Split-Path -Parent $PSScriptRoot
$iconStream = [System.IO.MemoryStream]::new()
$writer = [System.IO.BinaryWriter]::new($iconStream)
$sizes = @(16,20,24,32,40,48,64,256)
$pngs = @()
foreach ($size in $sizes) {
    $bitmap = [System.Drawing.Bitmap]::new($size,$size)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $graphics.Clear([System.Drawing.Color]::White)
    $graphics.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
    $font = [System.Drawing.Font]::new('Segoe UI',($size * 0.52),[System.Drawing.FontStyle]::Bold,[System.Drawing.GraphicsUnit]::Pixel)
    $format = [System.Drawing.StringFormat]::new()
    $format.Alignment = [System.Drawing.StringAlignment]::Center
    $format.LineAlignment = [System.Drawing.StringAlignment]::Center
    $graphics.DrawString('I',$font,[System.Drawing.Brushes]::Black,[System.Drawing.RectangleF]::new(0,0,$size,$size),$format)
    $pen = [System.Drawing.Pen]::new([System.Drawing.Color]::FromArgb(128,0,0,0),1)
    $graphics.DrawRectangle($pen,0,0,($size-1),($size-1))
    $pngStream = [System.IO.MemoryStream]::new()
    $bitmap.Save($pngStream,[System.Drawing.Imaging.ImageFormat]::Png)
    $pngs += ,$pngStream.ToArray()
    $pngStream.Dispose(); $pen.Dispose(); $format.Dispose(); $font.Dispose(); $graphics.Dispose(); $bitmap.Dispose()
}
$writer.Write([uint16]0); $writer.Write([uint16]1); $writer.Write([uint16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $byteSize = if ($sizes[$i] -eq 256) { 0 } else { $sizes[$i] }
    $writer.Write([byte]$byteSize); $writer.Write([byte]$byteSize); $writer.Write([byte]0); $writer.Write([byte]0)
    $writer.Write([uint16]1); $writer.Write([uint16]32); $writer.Write([uint32]$pngs[$i].Length); $writer.Write([uint32]$offset)
    $offset += $pngs[$i].Length
}
foreach ($png in $pngs) { $writer.Write([byte[]]$png) }
$writer.Flush()
[System.IO.File]::WriteAllBytes((Join-Path $iconRoot 'native\idm.ico'),$iconStream.ToArray())
$writer.Dispose(); $iconStream.Dispose()
