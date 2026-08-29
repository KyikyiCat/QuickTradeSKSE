[CmdletBinding()]
param(
    [switch]$Check
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$OutputEncoding = [System.Text.UTF8Encoding]::new()
[Console]::OutputEncoding = [System.Text.UTF8Encoding]::new()

$sourceDirectory = [System.IO.Path]::GetFullPath($PSScriptRoot)
$buildDirectory = 'C:\qt-build'
$packageDirectory = Join-Path $sourceDirectory 'package'
$packagePluginDirectory = Join-Path $packageDirectory 'SKSE\Plugins'
$configPath = Join-Path $sourceDirectory 'config\QuickTrade.ini'
$downloadPackage = 'D:\Games\Skyrim\MO2\downloads\Quick Trade 1.0.7.zip'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'

if (-not (Test-Path -LiteralPath $vswhere -PathType Leaf)) {
    throw "vswhere was not found: $vswhere"
}

$visualStudio = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $visualStudio) {
    throw 'Visual Studio with the MSVC x64 toolchain was not found.'
}

$cmake = Join-Path $visualStudio 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
$ctest = Join-Path $visualStudio 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe'
$vcpkgRoot = Join-Path $visualStudio 'VC\vcpkg'
$vcpkgToolchain = Join-Path $vcpkgRoot 'scripts\buildsystems\vcpkg.cmake'

foreach ($requiredFile in @($cmake, $ctest, $vcpkgToolchain)) {
    if (-not (Test-Path -LiteralPath $requiredFile -PathType Leaf)) {
        throw "Required build tool was not found: $requiredFile"
    }
}

Write-Output "[OK] Source: $sourceDirectory"
Write-Output "[OK] Visual Studio: $visualStudio"
Write-Output "[OK] CMake: $cmake"
Write-Output "[OK] vcpkg: $vcpkgRoot"
Write-Output "[OK] Build directory: $buildDirectory"

if ($Check) {
    & $cmake --version | Select-Object -First 1
    exit $LASTEXITCODE
}

Write-Output '[1/5] Configuring Release build...'
& $cmake -S $sourceDirectory -B $buildDirectory -G 'Visual Studio 17 2022' -A x64 `
    "-DCMAKE_TOOLCHAIN_FILE=$vcpkgToolchain" `
    '-DVCPKG_TARGET_TRIPLET=x64-windows-static' `
    '-DBUILD_TESTING=ON'
if ($LASTEXITCODE -ne 0) {
    throw "CMake configuration failed: $LASTEXITCODE"
}

Write-Output '[2/5] Compiling Release DLL and tests...'
& $cmake --build $buildDirectory --config Release --parallel
if ($LASTEXITCODE -ne 0) {
    throw "Release build failed: $LASTEXITCODE"
}

Write-Output '[3/5] Running tests...'
& $ctest --test-dir $buildDirectory -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) {
    throw "Tests failed: $LASTEXITCODE"
}

$dllPath = Join-Path $buildDirectory 'Release\QuickTrade.dll'
if (-not (Test-Path -LiteralPath $dllPath -PathType Leaf)) {
    throw "The build completed but the DLL was not found: $dllPath"
}

Write-Output '[4/5] Running static checks and staging the package...'
$sourceText = (Get-ChildItem -LiteralPath (Join-Path $sourceDirectory 'src') -File -Recurse -Include '*.cpp', '*.h' |
    ForEach-Object { Get-Content -LiteralPath $_.FullName -Raw -Encoding UTF8 }) -join "`n"
$forbiddenPatterns = @(
    'OpenContainer',
    'ShowBarterMenu',
    'SerializationInterface',
    'RegisterFunction',
    'WritePrivateProfile',
    'std::ofstream',
    'crosshair->targetActor',
    'player_in_combat',
    'a_player->IsInCombat\(\)',
    'offersServices && !notBuySell'
)
foreach ($pattern in $forbiddenPatterns) {
    if ($sourceText -match $pattern) {
        throw "Forbidden implementation pattern found: $pattern"
    }
}

$mainSource = Get-Content -LiteralPath (Join-Path $sourceDirectory 'src\main.cpp') -Raw -Encoding UTF8
$requiredMetadata = @(
    '.Version = "1.0.7.0"_v',
    '.RuntimeCompatibility = { "1.6.1170.0"_v }',
    '.MinimumSKSEVersion = "2.2.8.0"_v'
)
foreach ($metadata in $requiredMetadata) {
    if (-not $mainSource.Contains($metadata)) {
        throw "Required plugin metadata is missing: $metadata"
    }
}
if ($mainSource -match '1\.7\.' -or $mainSource -match '1\.6\.(?!1170)\d+') {
    throw 'Plugin metadata contains an unsupported Skyrim runtime.'
}
if (-not $sourceText.Contains('crosshair->GetActiveTarget()')) {
    throw 'Crosshair actor resolution must use CrosshairPickData::GetActiveTarget().'
}
if (-not $sourceText.Contains('Actor validity:')) {
    throw 'Detailed crosshair actor validity diagnostics are required.'
}
if (-not $sourceText.Contains('LocateScriptCommand("GetOffersServicesNow")')) {
    throw 'Merchant availability must use the engine GetOffersServicesNow condition command.'
}
$requiredSourceFragments = @(
    'GetMappedKey("Sprint", RE::INPUT_DEVICE::kMouse)',
    'InputSupport::MouseButtonBit',
    'IsUnconscious()',
    'GetKnockState()'
)
foreach ($fragment in $requiredSourceFragments) {
    if (-not $sourceText.Contains($fragment)) {
        throw "Required implementation fragment is missing: $fragment"
    }
}
if ($sourceText -match 'logger::info\(\s*"Bindings cached') {
    throw 'Bindings cached is diagnostic output and must not bypass Logging.Enabled.'
}
if ($sourceText -notmatch 'QT_DIAGNOSTIC\(\s*"Bindings cached') {
    throw 'Bindings cached must be routed through QT_DIAGNOSTIC.'
}

if (-not (Test-Path -LiteralPath $configPath -PathType Leaf)) {
    throw "Required logging config is missing: $configPath"
}
$configLines = @(Get-Content -LiteralPath $configPath -Encoding UTF8 | Where-Object { $_.Trim() })
if ($configLines.Count -ne 2 -or $configLines[0] -cne '[Logging]' -or $configLines[1] -cne 'Enabled=false') {
    throw 'QuickTrade.ini must contain only [Logging] and Enabled=false.'
}

[System.IO.Directory]::CreateDirectory($packagePluginDirectory) | Out-Null
Copy-Item -LiteralPath $dllPath -Destination (Join-Path $packagePluginDirectory 'QuickTrade.dll') -Force
Copy-Item -LiteralPath $configPath -Destination (Join-Path $packagePluginDirectory 'QuickTrade.ini') -Force

Write-Output '[5/5] Creating and validating MO2 package...'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$temporaryZip = Join-Path $buildDirectory ("QuickTrade-{0}.zip" -f [guid]::NewGuid().ToString('N'))
[System.IO.Compression.ZipFile]::CreateFromDirectory(
    $packageDirectory,
    $temporaryZip,
    [System.IO.Compression.CompressionLevel]::Optimal,
    $false)

$archive = [System.IO.Compression.ZipFile]::OpenRead($temporaryZip)
try {
    $entries = @($archive.Entries | Where-Object { $_.Name })
    $actualEntries = @($entries.FullName | Sort-Object)
    $expectedEntries = @('SKSE/Plugins/QuickTrade.dll', 'SKSE/Plugins/QuickTrade.ini') | Sort-Object
    if ($entries.Count -ne 2 -or
        [string]::Join('|', $actualEntries) -cne [string]::Join('|', $expectedEntries)) {
        throw "Unexpected package contents: $($entries.FullName -join ', ')"
    }
}
finally {
    $archive.Dispose()
}

[System.IO.Directory]::CreateDirectory((Split-Path -Parent $downloadPackage)) | Out-Null
Move-Item -LiteralPath $temporaryZip -Destination $downloadPackage -Force

$dllHash = (Get-FileHash -LiteralPath $dllPath -Algorithm SHA256).Hash
$packageHash = (Get-FileHash -LiteralPath $downloadPackage -Algorithm SHA256).Hash
Write-Output "[DONE] DLL: $dllPath"
Write-Output "[DONE] DLL SHA-256: $dllHash"
Write-Output "[DONE] Package: $downloadPackage"
Write-Output "[DONE] Package SHA-256: $packageHash"
