param([string]$Out,[string]$Preview)
# Draws the INT RELAY mark at every icon size and packs them into one .ico file.
Add-Type -AssemblyName System.Drawing
function New-Mark([int]$size){
    $big=$size*8; $b=New-Object Drawing.Bitmap $big,$big,([Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g=[Drawing.Graphics]::FromImage($b); $g.SmoothingMode='AntiAlias'
    $m=[single]($big*.02); $d=[single]($big*.44); $e=[single]($big-$m-$d)
    $tile=New-Object Drawing.Drawing2D.GraphicsPath
    $tile.AddArc($m,$m,$d,$d,180,90);$tile.AddArc($e,$m,$d,$d,270,90);$tile.AddArc($e,$e,$d,$d,0,90);$tile.AddArc($m,$e,$d,$d,90,90);$tile.CloseFigure()
    $fill=New-Object Drawing.Drawing2D.LinearGradientBrush (New-Object Drawing.PointF 0,0),(New-Object Drawing.PointF 0,$big),([Drawing.Color]::FromArgb(255,22,30,38)),([Drawing.Color]::FromArgb(255,6,9,12))
    $g.FillPath($fill,$tile)
    $g.DrawPath((New-Object Drawing.Pen ([Drawing.Color]::FromArgb(255,52,68,80)),([single]($big*.018))),$tile)
    $small=$size -le 24
    $k=[single]($big/24*$(if($small){.80}else{.70})); $g.TranslateTransform([single]($big*.5-11.9*$k),[single]($big*.5-11.6*$k)); $g.ScaleTransform($k,$k)
    $ink=[Drawing.Color]::FromArgb(255,244,248,250); $sig=[Drawing.Color]::FromArgb(255,86,210,245)
    $brush=New-Object Drawing.SolidBrush $ink
    $bowl=New-Object Drawing.Drawing2D.GraphicsPath; $bowl.AddArc(3.5,5,14,14,45,180); $bowl.CloseFigure(); $g.FillPath($brush,$bowl)
    $stand=[Drawing.PointF[]]@((New-Object Drawing.PointF 8.6,15),(New-Object Drawing.PointF 11.6,16.5),(New-Object Drawing.PointF 14,22.4),(New-Object Drawing.PointF 5.4,22.4)); $g.FillPolygon($brush,$stand)
    $arm=New-Object Drawing.Pen $ink,([single]$(if($small){2}else{1.4})); $g.DrawLine($arm,10.5,12,14.6,7.9); $g.FillEllipse($brush,12.9,6.2,3.4,3.4)
    $wave=New-Object Drawing.Pen $sig,([single]$(if($small){2.5}else{1.8})); $wave.StartCap='Round';$wave.EndCap='Round'
    foreach($r in $(if($small){,6.6}else{4.4,7.8})){ $g.DrawArc($wave,[single](14.6-$r),[single](7.9-$r),[single](2*$r),[single](2*$r),280,70) }
    $g.Dispose()
    $s=New-Object Drawing.Bitmap $size,$size,([Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $h=[Drawing.Graphics]::FromImage($s);$h.InterpolationMode='HighQualityBicubic';$h.PixelOffsetMode='HighQuality';$h.DrawImage($b,0,0,$size,$size);$h.Dispose();$b.Dispose()
    return $s
}
$sizes=16,20,24,32,40,48,64,128,256
$png=foreach($s in $sizes){ $x=New-Mark $s; $ms=New-Object IO.MemoryStream; $x.Save($ms,[Drawing.Imaging.ImageFormat]::Png); ,$ms.ToArray() }
$o=New-Object IO.MemoryStream; $w=New-Object IO.BinaryWriter $o
$w.Write([uint16]0);$w.Write([uint16]1);$w.Write([uint16]$sizes.Count); $at=6+16*$sizes.Count
for($i=0;$i -lt $sizes.Count;$i++){ $n=[byte]($sizes[$i]%256); $w.Write($n);$w.Write($n);$w.Write([byte]0);$w.Write([byte]0);$w.Write([uint16]1);$w.Write([uint16]32);$w.Write([uint32]$png[$i].Length);$w.Write([uint32]$at);$at+=$png[$i].Length }
foreach($p in $png){$w.Write([byte[]]$p)}
[IO.File]::WriteAllBytes($Out,$o.ToArray())
if($Preview){
    $c=New-Object Drawing.Bitmap 760,300; $g=[Drawing.Graphics]::FromImage($c); $g.Clear([Drawing.Color]::FromArgb(255,43,43,43)); $g.FillRectangle([Drawing.Brushes]::WhiteSmoke,560,0,200,300)
    $g.DrawImage((New-Mark 256),10,20); $x=290; foreach($s in 128,48,32){$g.DrawImage((New-Mark $s),$x,20);$x+=$s+14}
    $x=290; foreach($s in 24,20,16){$g.DrawImage((New-Mark $s),$x,200);$g.InterpolationMode='NearestNeighbor';$x+=$s+12}
    $g.DrawImage((New-Mark 16),400,180,96,96); $g.DrawImage((New-Mark 64),600,20); $g.DrawImage((New-Mark 32),610,120); $g.DrawImage((New-Mark 16),620,180); $c.Save($Preview)
}
