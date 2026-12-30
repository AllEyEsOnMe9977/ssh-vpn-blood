# Generates reproducible Blood SSH VPN branding assets (multi-res .ico + Inno Setup wizard PNGs)
# using built-in .NET System.Drawing (zero external dependencies).
# Palette matches gui/theme.blood:
#   BG #0F172A | Card #1E293B | Border #334155 | Text #F8FAFC | Muted #94A3B8
#   Tunnel Blue #3B82F6 | Blood Crimson #EF4444 -> #B91C1C
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

Add-Type -AssemblyName System.Drawing

$repoRoot = Split-Path -Parent $PSScriptRoot
$assetsDir = Join-Path $repoRoot 'assets'
$wizDir = Join-Path $PSScriptRoot 'assets'
$guiDir = Join-Path $repoRoot 'gui'
$cliDir = Join-Path $repoRoot 'cli'

New-Item -ItemType Directory -Force -Path $assetsDir | Out-Null
New-Item -ItemType Directory -Force -Path $wizDir | Out-Null

function New-Color([int]$Hex, [int]$Alpha = 255) {
    $r = ($Hex -shr 16) -band 0xFF
    $g = ($Hex -shr 8) -band 0xFF
    $b = $Hex -band 0xFF
    return [System.Drawing.Color]::FromArgb($Alpha, $r, $g, $b)
}

function New-Pt([float]$X, [float]$Y) {
    return New-Object System.Drawing.PointF($X, $Y)
}

function New-Rf([float]$X, [float]$Y, [float]$W, [float]$H) {
    return New-Object System.Drawing.RectangleF($X, $Y, $W, $H)
}

function New-RoundedRectPath([float]$X, [float]$Y, [float]$W, [float]$H, [float]$R) {
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $d = [Math]::Max(1.0, $R * 2.0)
    if ($d -gt $W) { $d = $W }
    if ($d -gt $H) { $d = $H }
    $path.AddArc($X, $Y, $d, $d, 180, 90)
    $path.AddArc($X + $W - $d, $Y, $d, $d, 270, 90)
    $path.AddArc($X + $W - $d, $Y + $H - $d, $d, $d, 0, 90)
    $path.AddArc($X, $Y + $H - $d, $d, $d, 90, 90)
    $path.CloseFigure()
    return $path
}

function Set-HighQuality([System.Drawing.Graphics]$G) {
    $G.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $G.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
    $G.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
    $G.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
    $G.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
}

# Draws the Blood SSH VPN emblem (crimson shield/drop + glowing tunnel-blue SSH node/keyhole)
# inside a square region centered at ($Cx, $Cy) with diameter $Size.
function Draw-BloodVpnEmblem([System.Drawing.Graphics]$G, [float]$Cx, [float]$Cy, [float]$Size, [bool]$IncludeBadge, [bool]$IncludeGlow) {
    $s = $Size

    if ($IncludeGlow) {
        $glowPath = New-Object System.Drawing.Drawing2D.GraphicsPath
        $glowR = $s * 0.88
        $glowPath.AddEllipse($Cx - $glowR, $Cy - $glowR, $glowR * 2, $glowR * 2)
        $glowBrush = New-Object System.Drawing.Drawing2D.PathGradientBrush($glowPath)
        $glowBrush.CenterColor = (New-Color 0xEF4444 95)
        $glowBrush.SurroundColors = @((New-Color 0x0F172A 0))
        $G.FillPath($glowBrush, $glowPath)
        $glowBrush.Dispose()
        $glowPath.Dispose()

        $blueGlow = New-Object System.Drawing.Drawing2D.GraphicsPath
        $bgR = $s * 0.50
        $blueGlow.AddEllipse($Cx - $bgR, $Cy - $bgR + ($s * 0.08), $bgR * 2, $bgR * 2)
        $bgBrush = New-Object System.Drawing.Drawing2D.PathGradientBrush($blueGlow)
        $bgBrush.CenterColor = (New-Color 0x3B82F6 75)
        $bgBrush.SurroundColors = @((New-Color 0x0F172A 0))
        $G.FillPath($bgBrush, $blueGlow)
        $bgBrush.Dispose()
        $blueGlow.Dispose()
    }

    if ($IncludeBadge) {
        $pad = $s * 0.05
        $bx = $Cx - ($s / 2.0) + $pad
        $by = $Cy - ($s / 2.0) + $pad
        $bw = $s - ($pad * 2.0)
        $rad = $bw * 0.22
        $badgePath = New-RoundedRectPath $bx $by $bw $bw $rad

        $badgeGrad = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
            (New-Pt $bx $by),
            (New-Pt ($bx + $bw) ($by + $bw)),
            (New-Color 0x1E293B),
            (New-Color 0x0B1220)
        )
        $G.FillPath($badgeGrad, $badgePath)
        $badgeGrad.Dispose()

        # Subtle top specular highlight
        $borderPen = New-Object System.Drawing.Pen((New-Color 0x334155), [Math]::Max(1.0, $s * 0.032))
        $G.DrawPath($borderPen, $badgePath)
        $borderPen.Dispose()

        # Inner subtle crimson rim at bottom edge
        $innerR = $rad * 0.85
        $inPad = $s * 0.085
        $innerPath = New-RoundedRectPath ($Cx - ($s / 2.0) + $inPad) ($Cy - ($s / 2.0) + $inPad) ($s - $inPad * 2.0) ($s - $inPad * 2.0) $innerR
        $innerPen = New-Object System.Drawing.Pen((New-Color 0x3B82F6 55), [Math]::Max(1.0, $s * 0.012))
        $G.DrawPath($innerPen, $innerPath)
        $innerPen.Dispose()
        $innerPath.Dispose()

        $badgePath.Dispose()
    }

    # Shield / blood-drop outer silhouette (scaled to fit badge cleanly)
    $scale = if ($IncludeBadge) { 0.64 } else { 0.84 }
    $es = $s * $scale
    $topY = $Cy - ($es * 0.50)
    $botY = $Cy + ($es * 0.50)
    $midY = $Cy - ($es * 0.02)
    $halfW = $es * 0.42

    $drop = New-Object System.Drawing.Drawing2D.GraphicsPath
    # Left curve from sharp blood-drop/shield apex down to rounded lower belly
    $drop.AddBezier(
        $Cx, $topY,
        $Cx - ($halfW * 0.14), $topY + ($es * 0.18),
        $Cx - ($halfW * 1.08), $midY - ($es * 0.06),
        $Cx - ($halfW * 0.96), $Cy + ($es * 0.14)
    )
    $drop.AddBezier(
        $Cx - ($halfW * 0.96), $Cy + ($es * 0.14),
        $Cx - ($halfW * 0.85), $Cy + ($es * 0.36),
        $Cx - ($halfW * 0.35), $botY - ($es * 0.04),
        $Cx, $botY
    )
    # Right curve back to apex
    $drop.AddBezier(
        $Cx, $botY,
        $Cx + ($halfW * 0.35), $botY - ($es * 0.04),
        $Cx + ($halfW * 0.85), $Cy + ($es * 0.36),
        $Cx + ($halfW * 0.96), $Cy + ($es * 0.14)
    )
    $drop.AddBezier(
        $Cx + ($halfW * 0.96), $Cy + ($es * 0.14),
        $Cx + ($halfW * 1.08), $midY - ($es * 0.06),
        $Cx + ($halfW * 0.14), $topY + ($es * 0.18),
        $Cx, $topY
    )
    $drop.CloseFigure()

    # Fill crimson gradient (#EF4444 -> #B91C1C)
    $dropGrad = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
        (New-Pt ($Cx - $halfW) $topY),
        (New-Pt ($Cx + $halfW) $botY),
        (New-Color 0xEF4444),
        (New-Color 0xB91C1C)
    )
    $G.FillPath($dropGrad, $drop)
    $dropGrad.Dispose()

    # Crisp rim stroke on drop/shield
    $dropRim = New-Object System.Drawing.Pen((New-Color 0xFCA5A5 135), [Math]::Max(1.0, $s * 0.018))
    $G.DrawPath($dropRim, $drop)
    $dropRim.Dispose()

    # Tunnel-blue SSH node ring & keyhole inside the crimson drop
    $kcY = $Cy + ($es * 0.10)
    $ringR = $es * 0.175
    $ringW = [Math]::Max(1.2, $es * 0.055)

    # Dark slate cutout backing so the blue ring pops cleanly
    $cutR = $es * 0.22
    $cutBrush = New-Object System.Drawing.SolidBrush((New-Color 0x0F172A 255))
    $G.FillEllipse($cutBrush, $Cx - $cutR, $kcY - $cutR, $cutR * 2, $cutR * 2)
    $cutBrush.Dispose()

    $ringPen = New-Object System.Drawing.Pen((New-Color 0x3B82F6), $ringW)
    $G.DrawEllipse($ringPen, $Cx - $ringR, $kcY - $ringR, $ringR * 2, $ringR * 2)
    $ringPen.Dispose()

    # Glowing inner dot + keyhole stem
    $dotR = $es * 0.068
    $stemW = [Math]::Max(1.4, $es * 0.072)
    $stemH = $es * 0.145
    $stemPath = New-RoundedRectPath ($Cx - ($stemW / 2.0)) ($kcY + ($es * 0.02)) $stemW $stemH ($stemW * 0.4)
    $whiteBrush = New-Object System.Drawing.SolidBrush((New-Color 0xF8FAFC))
    $G.FillEllipse($whiteBrush, $Cx - $dotR, $kcY - $dotR, $dotR * 2, $dotR * 2)
    $G.FillPath($whiteBrush, $stemPath)
    $whiteBrush.Dispose()
    $stemPath.Dispose()

    # Two small orbital highlight dots (tunnel endpoints) for >= 48px
    if ($s -ge 40) {
        $nR = [Math]::Max(1.2, $es * 0.036)
        $nBrush = New-Object System.Drawing.SolidBrush((New-Color 0x60A5FA))
        $G.FillEllipse($nBrush, $Cx - $ringR - $nR, $kcY - $nR, $nR * 2, $nR * 2)
        $G.FillEllipse($nBrush, $Cx + $ringR - $nR, $kcY - $nR, $nR * 2, $nR * 2)
        $nBrush.Dispose()
    }

    $drop.Dispose()
}

function New-PngBytes([int]$Size) {
    $bmp = New-Object System.Drawing.Bitmap($Size, $Size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $ms = New-Object System.IO.MemoryStream
    try {
        Set-HighQuality $g
        $g.Clear([System.Drawing.Color]::Transparent)
        Draw-BloodVpnEmblem $g ($Size / 2.0) ($Size / 2.0) $Size $true $false
        $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
        return ,$ms.ToArray()
    } finally {
        $ms.Dispose()
        $g.Dispose()
        $bmp.Dispose()
    }
}

# 1. Build multi-resolution PNG-encoded ICO (256, 128, 64, 48, 32, 16)
function Write-MultiResIcon([string]$OutPath, [int[]]$Sizes) {
    $pngs = New-Object 'System.Collections.Generic.List[byte[]]'
    foreach ($sz in $Sizes) {
        [byte[]]$data = New-PngBytes $sz
        $pngs.Add($data)
    }

    $fs = [System.IO.File]::Create($OutPath)
    $bw = New-Object System.IO.BinaryWriter($fs)
    try {
        # ICONDIR header
        $bw.Write([uint16]0)             # Reserved
        $bw.Write([uint16]1)             # Type = 1 (icon)
        $bw.Write([uint16]$Sizes.Count)  # Image count

        $offset = 6 + (16 * $Sizes.Count)
        for ($i = 0; $i -lt $Sizes.Count; $i++) {
            $sz = $Sizes[$i]
            [byte[]]$bytes = $pngs[$i]
            $dimByte = if ($sz -ge 256) { [byte]0 } else { [byte]$sz }
            $bw.Write($dimByte)              # Width
            $bw.Write($dimByte)              # Height
            $bw.Write([byte]0)               # Palette count
            $bw.Write([byte]0)               # Reserved
            $bw.Write([uint16]1)             # Planes
            $bw.Write([uint16]32)            # Bit count
            $bw.Write([uint32]$bytes.Length) # Data size
            $bw.Write([uint32]$offset)       # Offset
            $offset += $bytes.Length
        }
        foreach ($bytes in $pngs) {
            $bw.Write($bytes)
        }
    } finally {
        $bw.Dispose()
        $fs.Dispose()
    }
}

# 2. Generate wizard-sidebar.png (328x628, 2x DPI matching Inno Setup 164x314)
function Write-WizardSidebar([string]$OutPath) {
    $W = 328; $H = 628
    $bmp = New-Object System.Drawing.Bitmap($W, $H, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    try {
        Set-HighQuality $g

        # Deep dark-slate vertical gradient background
        $bgGrad = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
            (New-Pt 0 0),
            (New-Pt $W $H),
            (New-Color 0x0B1220),
            (New-Color 0x0F172A)
        )
        $g.FillRectangle($bgGrad, 0, 0, $W, $H)
        $bgGrad.Dispose()

        # Subtle geometric network mesh lines
        $meshPen = New-Object System.Drawing.Pen((New-Color 0x1E293B 190), 1.2)
        $nodes = @(
            @(28, 70), @(120, 42), @(255, 64), @(302, 138),
            @(42, 185), @(290, 250), @(24, 345), @(298, 420),
            @(52, 520), @(276, 565)
        )
        $edges = @(
            @(0,1), @(1,2), @(2,3), @(0,4), @(3,5),
            @(4,6), @(5,7), @(6,8), @(7,9), @(1,4), @(2,5)
        )
        foreach ($e in $edges) {
            $a = $nodes[$e[0]]; $b = $nodes[$e[1]]
            $g.DrawLine($meshPen, $a[0], $a[1], $b[0], $b[1])
        }
        $meshPen.Dispose()
        $nodeBrush = New-Object System.Drawing.SolidBrush((New-Color 0x334155 180))
        foreach ($n in $nodes) {
            $g.FillEllipse($nodeBrush, $n[0] - 3, $n[1] - 3, 6, 6)
        }
        $nodeBrush.Dispose()

        # Top crimson accent bar
        $topGrad = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
            (New-Pt 0 0),
            (New-Pt $W 0),
            (New-Color 0xEF4444),
            (New-Color 0x3B82F6)
        )
        $g.FillRectangle($topGrad, 0, 0, $W, 6)
        $topGrad.Dispose()

        # Right border hairline separating sidebar from installer panel
        $sepPen = New-Object System.Drawing.Pen((New-Color 0x334155 210), 1.5)
        $g.DrawLine($sepPen, $W - 1, 0, $W - 1, $H)
        $sepPen.Dispose()

        # Center emblem with radial glow
        Draw-BloodVpnEmblem $g ($W / 2.0) 172 150 $false $true

        # StringFormat centered
        $sfCenter = New-Object System.Drawing.StringFormat
        $sfCenter.Alignment = [System.Drawing.StringAlignment]::Center
        $sfCenter.LineAlignment = [System.Drawing.StringAlignment]::Center

        # Heading: MINIMAL / SSH VPN
        $titleFont = New-Object System.Drawing.Font('Segoe UI', 22, [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
        $textBrush = New-Object System.Drawing.SolidBrush((New-Color 0xF8FAFC))
        $g.DrawString('MINIMAL', $titleFont, $textBrush, (New-Rf 16 266 ($W - 32) 30), $sfCenter)
        $g.DrawString('SSH VPN', $titleFont, $textBrush, (New-Rf 16 294 ($W - 32) 30), $sfCenter)
        $titleFont.Dispose()
        $textBrush.Dispose()

        # Crimson "BLOOD NATIVE" pill badge
        $pillW = 152; $pillH = 26
        $pillX = ($W - $pillW) / 2.0; $pillY = 338
        $pillPath = New-RoundedRectPath $pillX $pillY $pillW $pillH 13
        $pillGrad = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
            (New-Pt $pillX $pillY),
            (New-Pt ($pillX + $pillW) $pillY),
            (New-Color 0xB91C1C),
            (New-Color 0xEF4444)
        )
        $g.FillPath($pillGrad, $pillPath)
        $pillGrad.Dispose()
        $pillPen = New-Object System.Drawing.Pen((New-Color 0xFCA5A5 120), 1.0)
        $g.DrawPath($pillPen, $pillPath)
        $pillPen.Dispose()
        $pillPath.Dispose()

        $pillFont = New-Object System.Drawing.Font('Segoe UI', 11, [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
        $pillTextBrush = New-Object System.Drawing.SolidBrush((New-Color 0xF8FAFC))
        $g.DrawString('BLOOD  NATIVE', $pillFont, $pillTextBrush, (New-Rf $pillX $pillY $pillW $pillH), $sfCenter)
        $pillFont.Dispose()
        $pillTextBrush.Dispose()

        # Divider line above feature card
        $divPen = New-Object System.Drawing.Pen((New-Color 0x334155 170), 1.0)
        $g.DrawLine($divPen, 48, 392, $W - 48, 392)
        $divPen.Dispose()

        # Feature card
        $cardPath = New-RoundedRectPath 28 416 ($W - 56) 136 10
        $cardBrush = New-Object System.Drawing.SolidBrush((New-Color 0x1E293B 190))
        $g.FillPath($cardBrush, $cardPath)
        $cardBrush.Dispose()
        $cardPen = New-Object System.Drawing.Pen((New-Color 0x334155 210), 1.2)
        $g.DrawPath($cardPen, $cardPath)
        $cardPen.Dispose()
        $cardPath.Dispose()

        # Footer feature bullets
        $features = @(
            @{ Color = 0xEF4444; Text = 'Zero Runtime DLLs' },
            @{ Color = 0x3B82F6; Text = 'Native Direct3D 12' },
            @{ Color = 0x22C55E; Text = 'Windows OpenSSH Tunnel' }
        )
        $featFont = New-Object System.Drawing.Font('Segoe UI', 13, [System.Drawing.FontStyle]::Regular, [System.Drawing.GraphicsUnit]::Pixel)
        $featBrush = New-Object System.Drawing.SolidBrush((New-Color 0xCBD5E1))
        $sfLeft = New-Object System.Drawing.StringFormat
        $sfLeft.Alignment = [System.Drawing.StringAlignment]::Near
        $sfLeft.LineAlignment = [System.Drawing.StringAlignment]::Center

        $fy = 434
        foreach ($f in $features) {
            $dotBrush = New-Object System.Drawing.SolidBrush((New-Color $f.Color))
            $g.FillEllipse($dotBrush, 48, $fy + 10, 9, 9)
            $dotBrush.Dispose()
            $g.DrawString($f.Text, $featFont, $featBrush, (New-Rf 68 $fy ($W - 104) 29), $sfLeft)
            $fy += 36
        }
        $featFont.Dispose()
        $featBrush.Dispose()
        $sfLeft.Dispose()

        # Bottom subtle watermark
        $subFont = New-Object System.Drawing.Font('Segoe UI', 11, [System.Drawing.FontStyle]::Regular, [System.Drawing.GraphicsUnit]::Pixel)
        $mutedBrush = New-Object System.Drawing.SolidBrush((New-Color 0x94A3B8))
        $bullet = [char]0x2022
        $g.DrawString("Per-User Setup  $bullet  Windows x64", $subFont, $mutedBrush, (New-Rf 12 574 ($W - 24) 24), $sfCenter)
        $subFont.Dispose()
        $mutedBrush.Dispose()
        $sfCenter.Dispose()

        $bmp.Save($OutPath, [System.Drawing.Imaging.ImageFormat]::Png)
    } finally {
        $g.Dispose()
        $bmp.Dispose()
    }
}

# 3. Generate wizard-header.png (110x116, 2x DPI matching Inno Setup 55x58)
function Write-WizardHeader([string]$OutPath) {
    $W = 110; $H = 116
    $bmp = New-Object System.Drawing.Bitmap($W, $H, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    try {
        Set-HighQuality $g
        $g.Clear((New-Color 0x0F172A))
        Draw-BloodVpnEmblem $g ($W / 2.0) ($H / 2.0) 92 $true $false
        $bmp.Save($OutPath, [System.Drawing.Imaging.ImageFormat]::Png)
    } finally {
        $g.Dispose()
        $bmp.Dispose()
    }
}

$icoPath = Join-Path $assetsDir 'app.ico'
Write-MultiResIcon -OutPath $icoPath -Sizes @(256, 128, 64, 48, 32, 16)
Copy-Item -Path $icoPath -Destination (Join-Path $guiDir 'app.ico') -Force
Copy-Item -Path $icoPath -Destination (Join-Path $cliDir 'app.ico') -Force

$sidebarPath = Join-Path $wizDir 'wizard-sidebar.png'
$headerPath = Join-Path $wizDir 'wizard-header.png'
Write-WizardSidebar -OutPath $sidebarPath
Write-WizardHeader -OutPath $headerPath

Write-Output "Generated:"
Get-Item $icoPath, (Join-Path $guiDir 'app.ico'), (Join-Path $cliDir 'app.ico'), $sidebarPath, $headerPath |
    Select-Object FullName, Length | Format-Table -AutoSize
