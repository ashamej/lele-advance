param(
    [switch]$SkipBuild,
    [string]$QtDir = "D:\Qt\6.10.0\mingw_64",
    [string]$MingwBin = "D:\Qt\Tools\mingw1310_64\bin",
    [string]$CMakeExe = "D:\Qt\Tools\CMake_64\bin\cmake.exe",
    [string]$NinjaExe = "D:\Qt\Tools\Ninja\ninja.exe"
)

$ErrorActionPreference = "Stop"

$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$BuildDir = Join-Path $RepoRoot "build"
$DistDir = Join-Path $RepoRoot "dist\LelePulse"
$Env:PATH = "$MingwBin;$QtDir\bin;$(Split-Path $NinjaExe -Parent);$Env:PATH"

if (-not $SkipBuild) {
    Write-Host "[1/4] Configuring & building Release LelePulse.exe ..." -ForegroundColor Cyan
    & $CMakeExe -S $RepoRoot -B $BuildDir -G Ninja `
        -DCMAKE_BUILD_TYPE=Release `
        -DCMAKE_PREFIX_PATH="$QtDir" `
        -DCMAKE_MAKE_PROGRAM="$NinjaExe" `
        -DCMAKE_CXX_COMPILER="$MingwBin\g++.exe"
    if ($LASTEXITCODE -ne 0) { throw "CMake configure failed ($LASTEXITCODE)" }

    & $CMakeExe --build $BuildDir --config Release --parallel
    if ($LASTEXITCODE -ne 0) { throw "CMake build failed ($LASTEXITCODE)" }
}

$ExeSrc = Join-Path $BuildDir "LelePulse.exe"
if (-not (Test-Path $ExeSrc)) {
    throw "E6301: LelePulse.exe not found at $ExeSrc"
}

Write-Host "[2/4] Preparing clean dist directory: $DistDir" -ForegroundColor Cyan
if (Test-Path $DistDir) {
    Remove-Item -Recurse -Force $DistDir
}
New-Item -ItemType Directory -Force -Path $DistDir | Out-Null
Copy-Item $ExeSrc (Join-Path $DistDir "LelePulse.exe") -Force

Write-Host "[3/4] Running windeployqt ..." -ForegroundColor Cyan
$WinDeployQt = Join-Path $QtDir "bin\windeployqt.exe"
if (-not (Test-Path $WinDeployQt)) {
    throw "E6302: windeployqt.exe not found at $WinDeployQt"
}
& $WinDeployQt --release --compiler-runtime --no-translations --no-opengl-sw (Join-Path $DistDir "LelePulse.exe")
if ($LASTEXITCODE -ne 0) { throw "E6302: windeployqt failed ($LASTEXITCODE)" }

Write-Host "[4/4] Copying MinGW runtime, FFmpeg DLLs, and required Qt plugins ..." -ForegroundColor Cyan
$MingwDlls = @("libgcc_s_seh-1.dll", "libstdc++-6.dll", "libwinpthread-1.dll")
foreach ($dll in $MingwDlls) {
    $src = Join-Path $MingwBin $dll
    if (Test-Path $src) {
        Copy-Item $src (Join-Path $DistDir $dll) -Force
    }
}

$FfmpegPatterns = @("avcodec-*.dll", "avformat-*.dll", "avutil-*.dll", "swresample-*.dll", "swscale-*.dll")
foreach ($pat in $FfmpegPatterns) {
    Get-ChildItem -Path (Join-Path $QtDir "bin") -Filter $pat -ErrorAction SilentlyContinue | ForEach-Object {
        Copy-Item $_.FullName (Join-Path $DistDir $_.Name) -Force
    }
}

$PluginDirs = @("multimedia", "sqldrivers", "imageformats", "platforms", "styles", "iconengines")
foreach ($sub in $PluginDirs) {
    $srcDir = Join-Path $QtDir "plugins\$sub"
    if (-not (Test-Path $srcDir)) { continue }
    $dstDir = Join-Path $DistDir $sub
    New-Item -ItemType Directory -Force -Path $dstDir | Out-Null
    Get-ChildItem -Path $srcDir -Filter "*.dll" | Where-Object { $_.Name -notmatch "d\.dll$" } | ForEach-Object {
        # For sqldrivers keep qsqlite (and qmysql if present)
        if ($sub -eq "sqldrivers" -and $_.Name -notin @("qsqlite.dll", "qsqlmysql.dll")) {
            return
        }
        Copy-Item $_.FullName (Join-Path $dstDir $_.Name) -Force
    }
}

# Remove any stray debug DLLs (*d.dll)
Get-ChildItem -Path $DistDir -Recurse -Filter "*d.dll" | Where-Object {
    $_.Name -match "^Qt6.*d\.dll$" -or $_.Directory.Name -in $PluginDirs -and $_.Name -match "^q.*d\.dll$"
} | Remove-Item -Force -ErrorAction SilentlyContinue

$Files = Get-ChildItem -Path $DistDir -Recurse -File
$TotalMB = [math]::Round((($Files | Measure-Object -Property Length -Sum).Sum / 1MB), 2)
Write-Host "Packaged successfully: $DistDir" -ForegroundColor Green
Write-Host "Total files: $($Files.Count) | Total size: $TotalMB MB" -ForegroundColor Green
