param(
    [string]$Preset = "Release",
    [string]$RootDir = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path,
    [string]$OutDir = "",
    [string]$CMakePath = "",
    [string]$NinjaPath = "",
    [string]$ObjcopyPath = "",
    [string[]]$Include = @(),
    [switch]$Clean
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

function Resolve-Tool {
    param(
        [string]$UserPath,
        [string]$CommandName,
        [string[]]$FallbackPaths
    )

    if ($UserPath -ne "") {
        if (Test-Path -LiteralPath $UserPath) {
            return (Resolve-Path -LiteralPath $UserPath).Path
        }
        $cmd = Get-Command $UserPath -ErrorAction SilentlyContinue
        if ($null -ne $cmd) {
            return $cmd.Source
        }
        throw "Tool not found: $UserPath"
    }

    $found = Get-Command $CommandName -ErrorAction SilentlyContinue
    if ($null -ne $found) {
        return $found.Source
    }

    foreach ($path in $FallbackPaths) {
        if (Test-Path -LiteralPath $path) {
            return (Resolve-Path -LiteralPath $path).Path
        }
    }

    throw "Tool not found: $CommandName"
}

function Get-RelativeProjectName {
    param([string]$ProjectDir)

    $relative = Get-RelativePath -BasePath $RootDir -TargetPath $ProjectDir
    return ($relative -replace "[\\/]+", "__")
}

function Get-RelativePath {
    param(
        [string]$BasePath,
        [string]$TargetPath
    )

    $baseFull = (Resolve-Path -LiteralPath $BasePath).Path
    $targetFull = (Resolve-Path -LiteralPath $TargetPath).Path
    if (!$baseFull.EndsWith([System.IO.Path]::DirectorySeparatorChar)) {
        $baseFull += [System.IO.Path]::DirectorySeparatorChar
    }

    $baseUri = [System.Uri]::new($baseFull)
    $targetUri = [System.Uri]::new($targetFull)
    $relativeUri = $baseUri.MakeRelativeUri($targetUri).ToString()
    return [System.Uri]::UnescapeDataString($relativeUri) -replace "/", [System.IO.Path]::DirectorySeparatorChar
}

function Test-IncludeFilter {
    param([string]$ProjectDir)

    if ($Include.Count -eq 0) {
        return $true
    }

    $relative = (Get-RelativePath -BasePath $RootDir -TargetPath $ProjectDir) -replace "\\", "/"
    foreach ($item in $Include) {
        $pattern = $item -replace "\\", "/"
        if ($relative -like "*$pattern*" -or (Split-Path $ProjectDir -Leaf) -like "*$pattern*") {
            return $true
        }
    }
    return $false
}

$cmakeFallbacks = @(
    "C:\Program Files\JetBrains\CLion 2025.1.1\bin\cmake\win\x64\bin\cmake.exe"
)
$ninjaFallbacks = @(
    "C:\Program Files\JetBrains\CLion 2025.1.1\bin\ninja\win\x64\ninja.exe"
)
$userProfile = [Environment]::GetFolderPath("UserProfile")
$objcopyFallbacks = @(
    (Join-Path $userProfile ".eide\tools\gcc_arm\bin\arm-none-eabi-objcopy.exe"),
    "C:\self_env\arm-gnu-toolchain\bin\arm-none-eabi-objcopy.exe"
)

$cmake = Resolve-Tool -UserPath $CMakePath -CommandName "cmake" -FallbackPaths $cmakeFallbacks
$ninja = Resolve-Tool -UserPath $NinjaPath -CommandName "ninja" -FallbackPaths $ninjaFallbacks
$objcopy = Resolve-Tool -UserPath $ObjcopyPath -CommandName "arm-none-eabi-objcopy" -FallbackPaths $objcopyFallbacks

if ($OutDir -eq "") {
    $OutDir = Join-Path (Join-Path (Join-Path $RootDir "artifacts") "firmware") $Preset
}
elseif (![System.IO.Path]::IsPathRooted($OutDir)) {
    $OutDir = Join-Path $RootDir $OutDir
}

$OutDir = [System.IO.Path]::GetFullPath($OutDir)

if (!(Test-Path -LiteralPath $OutDir)) {
    New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
}

$presetFiles = Get-ChildItem -Path $RootDir -Recurse -Filter "CMakePresets.json" |
    Where-Object {
        $_.FullName -notmatch "[\\/]ThirdParty[\\/]" -and
        $_.FullName -notmatch "[\\/]artifacts[\\/]" -and
        $_.FullName -notmatch "[\\/]build[\\/]" -and
        $_.FullName -notmatch "[\\/]cmake-build"
    }

$projects = @()
foreach ($presetFile in $presetFiles) {
    $projectDir = $presetFile.Directory.FullName
    if (!(Test-Path -LiteralPath (Join-Path $projectDir "CMakeLists.txt"))) {
        continue
    }
    if (!(Test-IncludeFilter -ProjectDir $projectDir)) {
        continue
    }
    $projects += $projectDir
}

$projects = @($projects | Sort-Object -Unique)
if ($projects.Count -eq 0) {
    throw "No CMake example projects found."
}

$summary = @()
$failed = @()

Write-Host "Root: $RootDir"
Write-Host "Preset: $Preset"
Write-Host "Output: $OutDir"
Write-Host "Projects: $($projects.Count)"
Write-Host ""

foreach ($projectDir in $projects) {
    $relative = Get-RelativePath -BasePath $RootDir -TargetPath $projectDir
    $artifactName = Get-RelativeProjectName -ProjectDir $projectDir
    $buildDir = Join-Path (Join-Path $projectDir "build") $Preset

    Write-Host "==== $relative"
    Push-Location $projectDir
    try {
        if ($Clean -and (Test-Path -LiteralPath $buildDir)) {
            Remove-Item -LiteralPath $buildDir -Recurse -Force
        }

        if (!(Test-Path -LiteralPath $buildDir)) {
            & $cmake --preset $Preset -DCMAKE_MAKE_PROGRAM="$ninja"
            if ($LASTEXITCODE -ne 0) {
                throw "CMake configure failed."
            }
        }

        & $cmake --build --preset $Preset --parallel
        if ($LASTEXITCODE -ne 0) {
            throw "CMake build failed."
        }

        $elf = Get-ChildItem -Path $buildDir -Recurse -Filter "*.elf" -File |
            Sort-Object LastWriteTime -Descending |
            Select-Object -First 1
        if ($null -eq $elf) {
            throw "ELF output not found under $buildDir"
        }

        $projectOut = Join-Path $OutDir $artifactName
        if (!(Test-Path -LiteralPath $projectOut)) {
            New-Item -ItemType Directory -Path $projectOut -Force | Out-Null
        }

        $elfOut = Join-Path $projectOut "$artifactName.elf"
        $hexOut = Join-Path $projectOut "$artifactName.hex"
        $binOut = Join-Path $projectOut "$artifactName.bin"

        Copy-Item -LiteralPath $elf.FullName -Destination $elfOut -Force
        & $objcopy -O ihex $elf.FullName $hexOut
        if ($LASTEXITCODE -ne 0) {
            throw "objcopy hex failed."
        }
        & $objcopy -O binary $elf.FullName $binOut
        if ($LASTEXITCODE -ne 0) {
            throw "objcopy bin failed."
        }

        $mapFile = Join-Path $buildDir "project.map"
        if (Test-Path -LiteralPath $mapFile) {
            Copy-Item -LiteralPath $mapFile -Destination (Join-Path $projectOut "$artifactName.map") -Force
        }

        $summary += [pscustomobject]@{
            Project = $relative
            Status = "OK"
            Elf = $elfOut
            Hex = $hexOut
            Bin = $binOut
        }
        Write-Host "OK -> $projectOut"
    }
    catch {
        $failed += [pscustomobject]@{
            Project = $relative
            Error = $_.Exception.Message
        }
        Write-Host "FAILED: $($_.Exception.Message)" -ForegroundColor Red
    }
    finally {
        Pop-Location
    }
}

$summaryPath = Join-Path $OutDir "firmware-summary.csv"
$summary | Export-Csv -Path $summaryPath -NoTypeInformation -Encoding UTF8

$zipPath = Join-Path (Split-Path $OutDir -Parent) "firmware-$Preset.zip"
if (Test-Path -LiteralPath $zipPath) {
    Remove-Item -LiteralPath $zipPath -Force
}
Compress-Archive -Path (Join-Path $OutDir "*") -DestinationPath $zipPath -Force

Write-Host ""
Write-Host "Summary: $summaryPath"
Write-Host "Archive: $zipPath"

if ($failed.Count -ne 0) {
    Write-Host ""
    Write-Host "Failed projects:" -ForegroundColor Red
    $failed | Format-Table -AutoSize
    exit 1
}

Write-Host ""
Write-Host "ALL_EXAMPLE_FIRMWARE_BUILD_OK"
