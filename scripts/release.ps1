# Reproducible build, verification, and packaging script for Minimal SSH VPN (Blood native).
# Usage:
#   .\scripts\release.ps1                    # Build using current VERSION file
#   .\scripts\release.ps1 -Version 1.1.0     # Bump version across repo, build, test, and package
#   .\scripts\release.ps1 -SkipTests         # Skip `blood test`
#   .\scripts\release.ps1 -SkipAssets        # Skip regenerating icon & wizard images
[CmdletBinding()]
param(
    [string]$Version = '',
    [switch]$SkipTests,
    [switch]$SkipAssets
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
Set-Location $repoRoot

function Test-SemVer([string]$V) {
    return ($V -match '^\d+\.\d+\.\d+$')
}

function Set-FileUtf8NoBom([string]$Path, [string]$Content) {
    $enc = New-Object System.Text.UTF8Encoding($false)
    [System.IO.File]::WriteAllText($Path, $Content, $enc)
}

function Update-VersionInFile([string]$Path, [string]$Pattern, [string]$Replacement) {
    $raw = [System.IO.File]::ReadAllText($Path)
    $updated = [regex]::Replace($raw, $Pattern, $Replacement)
    if ($raw -eq $updated -and $raw -notmatch [regex]::Escape($Replacement)) {
        throw "Failed to update version in $Path (pattern not found)."
    }
    Set-FileUtf8NoBom $Path $updated
}

# 1. Resolve / bump version
$versionFile = Join-Path $repoRoot 'VERSION'
if ($Version -ne '') {
    $ver = $Version.TrimStart('v', 'V').Trim()
    if (-not (Test-SemVer $ver)) {
        throw "Invalid SemVer version '$Version'. Expected format X.Y.Z (e.g. 1.0.0)."
    }
    Write-Host "Bumping version to $ver ..." -ForegroundColor Cyan
    Set-FileUtf8NoBom $versionFile "$ver`n"
    Update-VersionInFile (Join-Path $repoRoot 'core\version.blood') 'pub const APP_VERSION: str = "[^"]+"' "pub const APP_VERSION: str = `"$ver`""
    Update-VersionInFile (Join-Path $repoRoot 'core\package.blood') 'version: "[^"]+"' "version: `"$ver`""
    Update-VersionInFile (Join-Path $repoRoot 'gui\package.blood')  'version: "[^"]+"' "version: `"$ver`""
    Update-VersionInFile (Join-Path $repoRoot 'cli\package.blood')  'version: "[^"]+"' "version: `"$ver`""
} else {
    if (-not (Test-Path $versionFile)) {
        throw "Missing VERSION file at $versionFile."
    }
    $ver = ([System.IO.File]::ReadAllText($versionFile)).Trim()
    if (-not (Test-SemVer $ver)) {
        throw "VERSION file contains invalid SemVer '$ver'."
    }
}

# Verify single-source version synchronization across all 5 files
$checks = @(
    @{ Path = 'core\version.blood'; Pattern = "pub const APP_VERSION: str = `"$([regex]::Escape($ver))`"" },
    @{ Path = 'core\package.blood'; Pattern = "version: `"$([regex]::Escape($ver))`"" },
    @{ Path = 'gui\package.blood';  Pattern = "version: `"$([regex]::Escape($ver))`"" },
    @{ Path = 'cli\package.blood';  Pattern = "version: `"$([regex]::Escape($ver))`"" }
)
foreach ($c in $checks) {
    $full = Join-Path $repoRoot $c.Path
    $txt = [System.IO.File]::ReadAllText($full)
    if ($txt -notmatch $c.Pattern) {
        throw "Version mismatch in $($c.Path)! Expected $ver. Run with -Version $ver to synchronize."
    }
}
Write-Host "Version synchronized: v$ver" -ForegroundColor Green

# 2. Generate branding assets (icon + installer PNGs)
if (-not $SkipAssets) {
    Write-Host "Generating branding assets ..." -ForegroundColor Cyan
    & (Join-Path $repoRoot 'installer\generate_assets.ps1')
    if ($LASTEXITCODE -ne 0) { throw "Asset generation failed ($LASTEXITCODE)." }
}

# 3. Dot-source Blood toolchain and build release binaries
Write-Host "Configuring Blood toolchain ..." -ForegroundColor Cyan
. (Join-Path $repoRoot 'build-env.ps1')

Write-Host "Running blood check --all-errors ..." -ForegroundColor Cyan
blood check --all-errors
if ($LASTEXITCODE -ne 0) { throw "blood check failed ($LASTEXITCODE)." }

if (-not $SkipTests) {
    Write-Host "Running blood test ..." -ForegroundColor Cyan
    blood test
    if ($LASTEXITCODE -ne 0) { throw "blood test failed ($LASTEXITCODE)." }
}

$distDir = Join-Path $repoRoot 'dist'
$releaseDir = Join-Path $repoRoot 'release'
New-Item -ItemType Directory -Force -Path $distDir | Out-Null
New-Item -ItemType Directory -Force -Path $releaseDir | Out-Null

$guiExe = Join-Path $distDir 'ssh-vpn.exe'
$cliExe = Join-Path $distDir 'ssh-vpn-cli.exe'

Write-Host "Building release GUI binary -> $guiExe ..." -ForegroundColor Cyan
blood build --release gui.main -o $guiExe
if ($LASTEXITCODE -ne 0) { throw "GUI build failed ($LASTEXITCODE)." }

Write-Host "Building release CLI binary -> $cliExe ..." -ForegroundColor Cyan
blood build --release cli.main -o $cliExe
if ($LASTEXITCODE -ne 0) { throw "CLI build failed ($LASTEXITCODE)." }

# 4. Verify binary metadata, CLI --version, and askpass fast-path
Write-Host "Verifying built binaries ..." -ForegroundColor Cyan
foreach ($exe in @($guiExe, $cliExe)) {
    $vi = (Get-Item $exe).VersionInfo
    Write-Host "  $(Split-Path -Leaf $exe): Product='$($vi.ProductName)' Version='$($vi.ProductVersion)' FileVer='$($vi.FileVersion)'"
    if ($vi.ProductVersion -ne $ver) {
        throw "VersionInfo mismatch on $exe : expected '$ver', got '$($vi.ProductVersion)'."
    }
}

$cliVerOut = (& $cliExe --version).Trim()
Write-Host "  CLI --version: $cliVerOut"
if ($cliVerOut -notlike "*v$ver*") {
    throw "CLI --version output did not contain v$ver : '$cliVerOut'"
}

# Verify askpass fast-path without creating any files in dist\logs\
$logsDir = Join-Path $distDir 'logs'
$logsBefore = if (Test-Path $logsDir) { @(Get-ChildItem $logsDir -File).Count } else { 0 }
$testPass = 'AbC 123!@#'
$prevMode = $env:SSH_VPN_ASKPASS_MODE
$prevPass = $env:SSH_VPN_PASS
try {
    $env:SSH_VPN_ASKPASS_MODE = '1'
    $env:SSH_VPN_PASS = $testPass
    foreach ($exe in @($guiExe, $cliExe)) {
        $psi = New-Object System.Diagnostics.ProcessStartInfo
        $psi.FileName = $exe
        $psi.UseShellExecute = $false
        $psi.RedirectStandardOutput = $true
        $psi.CreateNoWindow = $true
        $proc = [System.Diagnostics.Process]::Start($psi)
        $got = $proc.StandardOutput.ReadToEnd()
        $proc.WaitForExit()
        if ($proc.ExitCode -ne 0 -or $got -cne $testPass) {
            throw "Askpass fast-path check failed for $exe (exit=$($proc.ExitCode), len=$($got.Length))."
        }
    }
} finally {
    if ($null -eq $prevMode) { Remove-Item Env:SSH_VPN_ASKPASS_MODE -ErrorAction SilentlyContinue } else { $env:SSH_VPN_ASKPASS_MODE = $prevMode }
    if ($null -eq $prevPass) { Remove-Item Env:SSH_VPN_PASS -ErrorAction SilentlyContinue } else { $env:SSH_VPN_PASS = $prevPass }
}
$logsAfter = if (Test-Path $logsDir) { @(Get-ChildItem $logsDir -File).Count } else { 0 }
if ($logsAfter -ne $logsBefore) {
    throw "Askpass fast-path unexpectedly created files in dist\logs\ ($logsBefore -> $logsAfter)."
}
Write-Host "  Askpass fast-path verified on both binaries (zero log files created)." -ForegroundColor Green

# 5. Locate Inno Setup Compiler (ISCC.exe)
$isccCandidates = @(
    'D:\blood-toolchain\inno\ISCC.exe',
    "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe",
    'C:\Program Files (x86)\Inno Setup 6\ISCC.exe',
    'C:\Program Files\Inno Setup 6\ISCC.exe'
)
$iscc = $null
foreach ($cand in $isccCandidates) {
    if (Test-Path $cand) { $iscc = $cand; break }
}
if (-not $iscc) {
    $cmd = Get-Command ISCC.exe -ErrorAction SilentlyContinue
    if ($cmd) { $iscc = $cmd.Source }
}
if (-not $iscc) {
    throw "Inno Setup compiler (ISCC.exe) not found. Install Inno Setup 6 into D:\blood-toolchain\inno or Program Files."
}

# 6. Compile Blood-themed Windows Installer
$issPath = Join-Path $repoRoot 'installer\ssh-vpn-blood.iss'
Write-Host "Compiling installer with $iscc ..." -ForegroundColor Cyan
& $iscc "/DMyAppVersion=$ver" "/DMySourceDir=..\dist" "/DMyOutputDir=..\release" $issPath
if ($LASTEXITCODE -ne 0) { throw "ISCC compilation failed ($LASTEXITCODE)." }

$setupExe = Join-Path $releaseDir "Minimal-SSH-VPN-Setup-v$ver-x64.exe"
if (-not (Test-Path $setupExe)) {
    throw "Expected installer not found: $setupExe"
}

# 7. Create portable zip (NEVER includes config.json, proxy_backup.json, or logs\)
$portableZip = Join-Path $releaseDir "Minimal-SSH-VPN-v$ver-win-x64-portable.zip"
if (Test-Path $portableZip) { Remove-Item $portableZip -Force }

$stageDir = Join-Path $releaseDir "_portable_stage_v$ver"
if (Test-Path $stageDir) { Remove-Item $stageDir -Recurse -Force }
New-Item -ItemType Directory -Force -Path $stageDir | Out-Null
try {
    Copy-Item $guiExe -Destination $stageDir
    Copy-Item $cliExe -Destination $stageDir
    Copy-Item (Join-Path $repoRoot 'README.md') -Destination $stageDir
    Copy-Item $versionFile -Destination $stageDir
    Compress-Archive -Path (Join-Path $stageDir '*') -DestinationPath $portableZip -CompressionLevel Optimal
} finally {
    if (Test-Path $stageDir) { Remove-Item $stageDir -Recurse -Force }
}

# 8. Generate SHA256SUMS.txt
$sumsPath = Join-Path $releaseDir 'SHA256SUMS.txt'
$sumLines = @()
foreach ($artifact in @($setupExe, $portableZip)) {
    $hash = (Get-FileHash -Path $artifact -Algorithm SHA256).Hash.ToLowerInvariant()
    $name = Split-Path -Leaf $artifact
    $sumLines += "$hash  $name"
}
Set-FileUtf8NoBom $sumsPath (($sumLines -join "`n") + "`n")

Write-Host "`nRelease artifacts ready in $releaseDir :" -ForegroundColor Green
Get-Item $setupExe, $portableZip, $sumsPath | Select-Object Name, Length | Format-Table -AutoSize
Get-Content $sumsPath
