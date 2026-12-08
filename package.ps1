# package.ps1 - build Release and produce a release zip for GitHub.
#
#   .\package.ps1                 build, then dist\SnipeTiming.zip
#   .\package.ps1 -NoBuild        package the DLL already in x64\Release
#   .\package.ps1 -Toolset v143   force a platform toolset
param(
    [switch]$NoBuild,
    [string]$Toolset = ""
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $MyInvocation.MyCommand.Path

function Find-MSBuild {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path $vswhere) {
        $found = & $vswhere -latest -products * -requires Microsoft.Component.MSBuild `
            -find 'MSBuild\**\Bin\MSBuild.exe' 2>$null
        if ($found) { return ($found | Select-Object -First 1) }
    }
    $cmd = Get-Command msbuild -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    throw "MSBuild was not found. Install Visual Studio with the 'Desktop development with C++' workload."
}

function Find-Toolset {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path $vswhere) {
        $vs = & $vswhere -latest -products * -property installationPath 2>$null
        if ($vs) {
            $v145 = Join-Path $vs 'VC\Auxiliary\Build\Microsoft.VCToolsVersion.v145.default.txt'
            if (Test-Path $v145) { return 'v145' }
        }
    }
    return 'v143'
}

$versionLine = Select-String -Path (Join-Path $root 'Plugins\SnipeTiming\src\Version.h') `
    -Pattern 'SNIPE_TIMING_VERSION "([^"]+)"'
if (-not $versionLine) { throw 'Could not read the version from Plugins\SnipeTiming\src\Version.h' }
$version = $versionLine.Matches[0].Groups[1].Value

if (-not $Toolset) { $Toolset = Find-Toolset }

if (-not $NoBuild) {
    $msbuild = Find-MSBuild
    Write-Host "Building SnipeTiming $version with $Toolset..."
    & $msbuild (Join-Path $root 'SnipeTiming.sln') /nologo /m /v:minimal `
        /p:Configuration=Release /p:Platform=x64 "/p:PlatformToolset=$Toolset"
    if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }
}

$dll = Join-Path $root 'x64\Release\Plugins\SnipeTiming\SnipeTiming.dll'
if (-not (Test-Path $dll)) {
    throw "Missing $dll. Build first (or run without -NoBuild)."
}

$dist = Join-Path $root 'dist'
New-Item -ItemType Directory -Force -Path $dist | Out-Null

$zip = Join-Path $dist "SnipeTiming.zip"
if (Test-Path $zip) { Remove-Item $zip -Force }

# Write the entry name with forward slashes: Compress-Archive emits backslashes
# on Windows PowerShell, which some unzip tools treat as a literal file name.
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

$file = [IO.File]::Open($zip, [IO.FileMode]::Create)
$archive = New-Object IO.Compression.ZipArchive($file, [IO.Compression.ZipArchiveMode]::Create)
try {
    $entry = $archive.CreateEntry('Plugins/SnipeTiming/SnipeTiming.dll',
                                  [IO.Compression.CompressionLevel]::Optimal)
    $entryStream = $entry.Open()
    try {
        $source = [IO.File]::OpenRead($dll)
        try { $source.CopyTo($entryStream) } finally { $source.Dispose() }
    } finally {
        $entryStream.Dispose()
    }
} finally {
    $archive.Dispose()
    $file.Dispose()
}

Write-Host ""
Write-Host "Created: $zip"
Write-Host "Contents: Plugins/SnipeTiming/SnipeTiming.dll"
