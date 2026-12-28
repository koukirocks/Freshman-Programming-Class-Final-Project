param(
    [string]$Version = "playtest",
    [switch]$SkipBuild,
    [switch]$ForceConfigure
)

$ErrorActionPreference = "Stop"

$repoRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
Push-Location $repoRoot

try {
    if (-not $SkipBuild) {
        if ($ForceConfigure -or -not (Test-Path "build/CMakeCache.txt")) {
            Write-Host "Configuring CMake build..." -ForegroundColor Cyan
            cmake -S . -B build -DCMAKE_POLICY_DEFAULT_CMP0091=NEW -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded -DSFML_USE_STATIC_STD_LIBS=ON
            if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }
        }

        Write-Host "Building MyGame (Release)..." -ForegroundColor Cyan
        cmake --build build --config Release --parallel
        if ($LASTEXITCODE -ne 0) { throw "CMake build failed." }
    }

    $exePath = Join-Path $repoRoot "build\Release\MyGame.exe"
    if (-not (Test-Path $exePath)) {
        throw "Release executable not found at $exePath. Run without -SkipBuild first."
    }

    $distRoot = Join-Path $repoRoot "dist"
    $stageDir = Join-Path $distRoot "3D-Flatformer"
    $zipName = "3D-Flatformer-Windows-$Version.zip"
    $zipPath = Join-Path $distRoot $zipName

    if (Test-Path $stageDir) { Remove-Item $stageDir -Recurse -Force }
    if (Test-Path $zipPath) { Remove-Item $zipPath -Force }
    New-Item -ItemType Directory -Path $stageDir -Force | Out-Null

    Write-Host "Staging executable and assets..." -ForegroundColor Cyan
    Copy-Item $exePath -Destination (Join-Path $stageDir "MyGame.exe") -Force

    $assetsSrc = Join-Path $repoRoot "assets"
    $assetsDst = Join-Path $stageDir "assets"
    Copy-Item $assetsSrc -Destination $assetsDst -Recurse -Force

    # Exclude unused archive files from the distributed assets folder
    $unusedZip = Join-Path $assetsDst "data\level\level.zip"
    if (Test-Path $unusedZip) { Remove-Item $unusedZip -Force }

    # Check whether MyGame.exe dynamically links the MSVC runtime DLLs.
    # If so, bundle the matching x64 CRT DLLs so friends do not hit missing-DLL errors.
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vsInstalls = @()
    if (Test-Path $vswhere) {
        $found = & $vswhere -all -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($found) { $vsInstalls += $found }
    }
    foreach ($root in @("${env:ProgramFiles}\Microsoft Visual Studio", "${env:ProgramFiles(x86)}\Microsoft Visual Studio")) {
        if (Test-Path $root) {
            $fallbacks = Get-ChildItem $root -Directory -ErrorAction SilentlyContinue |
                ForEach-Object { Get-ChildItem $_.FullName -Directory -ErrorAction SilentlyContinue } |
                Where-Object { Test-Path (Join-Path $_.FullName "VC\Tools\MSVC") } |
                Select-Object -ExpandProperty FullName
            if ($fallbacks) { $vsInstalls += $fallbacks }
        }
    }
    $vsInstalls = $vsInstalls | Select-Object -Unique

    $dumpbin = $null
    foreach ($inst in $vsInstalls) {
        $candidate = Get-ChildItem "$inst\VC\Tools\MSVC" -Recurse -Filter "dumpbin.exe" -ErrorAction SilentlyContinue |
            Where-Object { $_.FullName -match "Hostx64\\x64\\dumpbin\.exe$" } |
            Sort-Object FullName -Descending |
            Select-Object -First 1
        if ($candidate) {
            if (-not $dumpbin -or $candidate.FullName -gt $dumpbin.FullName) {
                $dumpbin = $candidate
            }
        }
    }

    $neededCrt = @()
    $linkerVersion = $null
    if ($dumpbin) {
        $deps = & $dumpbin.FullName /DEPENDENTS $exePath
        foreach ($dll in @("MSVCP140.dll", "VCRUNTIME140.dll", "VCRUNTIME140_1.dll")) {
            if ($deps -match [regex]::Escape($dll)) {
                $neededCrt += $dll
            }
        }
        $headers = & $dumpbin.FullName /HEADERS $exePath
        $lvMatch = $headers | Select-String "(\d+\.\d+)\s+linker version" | Select-Object -First 1
        if ($lvMatch) {
            $linkerVersion = $lvMatch.Matches[0].Groups[1].Value
        }
    } else {
        # Fallback if dumpbin isn't found: bundle the common CRT DLLs to be safe.
        $neededCrt = @("MSVCP140.dll", "VCRUNTIME140.dll", "VCRUNTIME140_1.dll")
    }

    if ($neededCrt.Count -gt 0 -and $vsInstalls.Count -gt 0) {
        $crtEntries = @()
        foreach ($inst in $vsInstalls) {
            $redistRoot = Join-Path $inst "VC\Redist\MSVC"
            if (-not (Test-Path $redistRoot)) { continue }
            $verDirs = Get-ChildItem $redistRoot -Directory -ErrorAction SilentlyContinue
            foreach ($dir in $verDirs) {
                $parsedVer = $null
                if (-not [version]::TryParse($dir.Name, [ref]$parsedVer)) { continue }
                $crtDir = Get-ChildItem $dir.FullName -Directory -Recurse -ErrorAction SilentlyContinue |
                    Where-Object { $_.FullName -match "\\x64\\Microsoft\.VC\d+\.CRT$" -and $_.FullName -notmatch "onecore" } |
                    Select-Object -First 1
                if ($crtDir) {
                    $crtEntries += [PSCustomObject]@{
                        Version = $parsedVer
                        RawName = $dir.Name
                        Path    = $crtDir.FullName
                    }
                }
            }
        }

        $chosenCrtDir = $null
        if ($linkerVersion) {
            $exact = $crtEntries |
                Where-Object { $_.RawName.StartsWith("$linkerVersion.") } |
                Sort-Object Version -Descending |
                Select-Object -First 1
            if ($exact) { $chosenCrtDir = $exact.Path }
        }
        if (-not $chosenCrtDir) {
            $latest = $crtEntries | Sort-Object Version -Descending | Select-Object -First 1
            if ($latest) { $chosenCrtDir = $latest.Path }
        }

        if ($chosenCrtDir) {
            Write-Host "Bundling MSVC runtime DLLs from $chosenCrtDir..." -ForegroundColor Cyan
            foreach ($dll in $neededCrt) {
                $srcDll = Join-Path $chosenCrtDir $dll.ToLowerInvariant()
                if (Test-Path $srcDll) {
                    Copy-Item $srcDll -Destination (Join-Path $stageDir $dll) -Force
                } else {
                    Write-Warning "Expected runtime DLL not found: $srcDll"
                }
            }
        } else {
            Write-Warning "Could not locate x64 MSVC CRT redistributable directory. Friends may need the Microsoft VC++ Redistributable."
        }
    } elseif ($neededCrt.Count -gt 0 -and $vsInstalls.Count -eq 0) {
        Write-Warning "Visual Studio installation not found; could not bundle MSVC runtime DLLs ($($neededCrt -join ', '))."
    } elseif ($neededCrt.Count -eq 0) {
        Write-Host "MyGame.exe statically links the C++ runtime; no extra CRT DLLs needed." -ForegroundColor Green
    }

    $readme = @"
3D Flatformer ($Version)
========================

How to Play
-----------
1. Extract this ENTIRE folder before running (do not run from inside the zip).
2. Double-click MyGame.exe to launch.
   Note: Because this is an unsigned indie build, Windows Defender SmartScreen
   may warn you on first launch. Click "More info" -> "Run anyway".
3. Your settings (key_config.cfg, sound_config.cfg) are saved next to MyGame.exe.

Default Controls
----------------
- Move Left / Right : A / D
- Jump              : Space or W
- Rotate Left/Right : Left / Right Arrows
- Fast Platforms    : Left Shift
- Restart Level     : R
- Free Camera       : C (WASD / Arrows / Drag to pan; C or Esc to exit)
- Pause / Back      : Esc

All gameplay controls (including Left/Right Mouse buttons) can be rebound in Settings.
"@
    Set-Content -Path (Join-Path $stageDir "README.txt") -Value $readme -Encoding UTF8

    Write-Host "Creating archive $zipPath..." -ForegroundColor Cyan
    Compress-Archive -Path $stageDir -DestinationPath $zipPath -CompressionLevel Optimal -Force

    $zipInfo = Get-Item $zipPath
    $sizeMB = [math]::Round($zipInfo.Length / 1MB, 2)
    Write-Host ""
    Write-Host "Done! Ready to share with friends:" -ForegroundColor Green
    Write-Host "  $zipPath ($sizeMB MB)" -ForegroundColor Green
}
finally {
    Pop-Location
}
