param([string]$AsioSdkPath)

$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $projectRoot 'build\windows-x64'

if (-not $AsioSdkPath) {
    $AsioSdkPath = Join-Path $buildDir 'asio-sdk\ASIOSDK'
}
if (-not (Test-Path -LiteralPath (Join-Path $AsioSdkPath 'common\iasiodrv.h') -PathType Leaf)) {
    throw "Could not find the ASIO SDK at '$AsioSdkPath'. Extract the Steinberg SDK there or pass its folder with -AsioSdkPath."
}
$AsioSdkPath = (Resolve-Path -LiteralPath $AsioSdkPath).Path

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$cmake = $null
$generator = 'Visual Studio 17 2022'
if (Test-Path -LiteralPath $vswhere -PathType Leaf) {
    # Prefer Visual Studio 2022, then fall back to 2026.
    $candidates = @(
        @{ Version = '[17.0,18.0)'; Generator = 'Visual Studio 17 2022' }
        @{ Version = '[18.0,19.0)'; Generator = 'Visual Studio 18 2026' }
    )
    foreach ($candidate in $candidates) {
        $cmake = & $vswhere -latest -products '*' -version $candidate.Version `
            -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
            -find 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' | Select-Object -First 1
        if ($cmake) {
            $generator = $candidate.Generator
            break
        }
    }
}
if (-not $cmake) {
    $cmake = (Get-Command cmake.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source
}
if (-not $cmake) {
    throw 'CMake was not found. Install the C++ CMake tools for Visual Studio 2022 or 2026, or add CMake to PATH.'
}

& $cmake -S $projectRoot -B $buildDir -G $generator -A x64 `
    '-DCMAKE_CONFIGURATION_TYPES=Release' "-DASIO_SDK_PATH=$AsioSdkPath"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& $cmake --build $buildDir --config Release --target PaulXStretch_Standalone PaulXStretch_VST3 --parallel 4 -- /nologo /verbosity:minimal /nodeReuse:false
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$artifacts = Join-Path $buildDir 'PaulXStretch_artefacts\Release'
$app = Join-Path $artifacts 'Standalone\PaulXStretch.exe'
$plugin = Join-Path $artifacts 'VST3\PaulXStretch.vst3'
$outputDir = Join-Path $projectRoot 'PaulXStretch-Windows-x64'

function Copy-BuildOutputs($destination) {
    New-Item -ItemType Directory -Path $destination -Force | Out-Null
    Copy-Item -LiteralPath $app -Destination $destination -Force
    Copy-Item -LiteralPath $plugin -Destination $destination -Recurse -Force
}

try {
    Copy-BuildOutputs $outputDir
} catch [System.IO.IOException], [System.UnauthorizedAccessException] {
    Write-Warning "Couldn't update the usual output folder. Saving both files to a new folder. $($_.Exception.Message)"
    $outputDir = Join-Path $outputDir (Get-Date -Format 'Rebuild-yyyyMMdd-HHmmss-fff')
    Copy-BuildOutputs $outputDir
}

Write-Host "Build complete. PaulXStretch.exe and PaulXStretch.vst3 are in $outputDir"
