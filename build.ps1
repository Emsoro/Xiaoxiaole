#Requires -Version 5.1
<#
.SYNOPSIS
    Build script for AnimalPop (C++20 + Win32 + Direct2D + XAudio2).

.DESCRIPTION
    Drives MSVC cl.exe / link.exe / rc.exe directly (no CMake / Ninja).
    Targets:
      release  - optimised build\release\AnimalPop.exe
      debug    - debug build (build\debug\AnimalPop.exe)
      tests    - rule engine tests + 100-level balance simulation
      package  - release build copied to build\package\AnimalPop.exe (single file)

.EXAMPLE
    pwsh -File build.ps1 release -SelfTest
    pwsh -File build.ps1 tests
    pwsh -File build.ps1 package
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [ValidateSet('release', 'debug', 'tests', 'package')]
    [string]$Target = 'release',

    [switch]$Clean,
    [switch]$Run,
    [switch]$SelfTest,
    [switch]$Calib,
    [string]$OutDir = ''
)

$ErrorActionPreference = 'Stop'

$Root = $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($OutDir)) { $OutDir = Join-Path $Root 'build' }
$OutDir = [System.IO.Path]::GetFullPath($OutDir)
if ($Clean -and (Test-Path -LiteralPath $OutDir)) {
    Write-Host "Cleaning $OutDir ..." -ForegroundColor Yellow
    Remove-Item -LiteralPath $OutDir -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

# ---------------------------------------------------------------------------
# MSVC environment
# ---------------------------------------------------------------------------
function Find-VcVars {
    $candidates = @('C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe')
    foreach ($r in @(${env:ProgramFiles(x86)}, $env:ProgramW6432, 'C:\Program Files (x86)')) {
        if (-not [string]::IsNullOrWhiteSpace($r)) {
            $candidates += (Join-Path $r 'Microsoft Visual Studio\Installer\vswhere.exe')
        }
    }
    foreach ($vswhere in ($candidates | Where-Object { $_ -and (Test-Path -LiteralPath $_) } | Select-Object -Unique)) {
        $installPath = & $vswhere -latest -products * `
            -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
            -property installationPath 2>$null | Where-Object { $_ -and $_.Trim() } | Select-Object -First 1
        if ($installPath) {
            $candidate = Join-Path $installPath.Trim() 'VC\Auxiliary\Build\vcvars64.bat'
            if (Test-Path -LiteralPath $candidate) { return $candidate }
        }
    }
    foreach ($r in @('C:\Program Files', $env:ProgramFiles, $env:ProgramW6432) |
        Where-Object { -not [string]::IsNullOrWhiteSpace($_) -and (Test-Path -LiteralPath $_) } | Select-Object -Unique) {
        foreach ($edition in @('Enterprise', 'Professional', 'Community', 'BuildTools')) {
            $candidate = Join-Path $r "Microsoft Visual Studio\2022\$edition\VC\Auxiliary\Build\vcvars64.bat"
            if (Test-Path -LiteralPath $candidate) { return $candidate }
        }
    }
    return $null
}

function Import-MsvcEnvironment {
    $vcvars = Find-VcVars
    if (-not $vcvars) { throw "Visual Studio 2022 with the C++ workload was not found." }
    Write-Verbose "Using $vcvars"
    $env:VSLANG = '1033'
    $lines = cmd /c "call `"$vcvars`" >nul 2>&1 && set"
    foreach ($line in $lines) {
        if ($line -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($matches[1])" -Value $matches[2] }
    }
}

function Invoke-Tool {
    param([Parameter(Mandatory)][string]$Exe, [string[]]$Arguments = @())
    # Run through cmd.exe so stdout/stderr are merged and captured; when a tool
    # fails its full diagnostic output is printed before throwing.
    $quoted = @($Arguments | ForEach-Object {
        if ($_ -match '[\s"]') { '"' + ($_ -replace '"', '\"') + '"' } else { $_ }
    })
    $oldPref = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        $output = & cmd.exe /c "`"$Exe`" $($quoted -join ' ') 2>&1"
        $code = $LASTEXITCODE
    } finally {
        $ErrorActionPreference = $oldPref
    }
    if ($code -ne 0) {
        if ($output) { $output | ForEach-Object { Write-Host "    $_" -ForegroundColor DarkGray } }
        throw "$Exe failed with exit code $code"
    }
}

Import-MsvcEnvironment

# ---------------------------------------------------------------------------
# Flags
# ---------------------------------------------------------------------------
$AppSources = @(
    'src\main.cpp',
    'src\game\Engine.cpp',
    'src\audio\Audio.cpp',
    'src\app\Ui.cpp',
    'src\app\App.cpp',
    'src\app\AppRender.cpp',
    'src\app\AppScenes.cpp',
    'src\app\AppBoard.cpp',
    'src\app\AppTiles.cpp',
    'src\app\AppOverlays.cpp'
) | ForEach-Object { Join-Path $Root $_ }

$CommonDefs = @('/DUNICODE', '/D_UNICODE', '/DNOMINMAX', '/DWIN32_LEAN_AND_MEAN',
                "/I$(Join-Path $Root 'src')", "/I$(Join-Path $Root 'resources')")
$CommonFlags = @('/nologo', '/std:c++20', '/EHsc', '/utf-8', '/W4', '/permissive-', '/MP', '/FS', '/Zc:__cplusplus')
$Libs = @('d2d1.lib', 'dwrite.lib', 'windowscodecs.lib', 'ole32.lib', 'user32.lib', 'gdi32.lib',
          'shell32.lib', 'shlwapi.lib', 'xaudio2.lib', 'dwmapi.lib', 'advapi32.lib', 'uuid.lib')

function Build-Resources {
    param([string]$Config)
    $resDir = Join-Path $OutDir $Config
    New-Item -ItemType Directory -Force -Path $resDir | Out-Null
    $resObj = Join-Path $resDir 'app.res'
    Write-Host '  resources -> app.res' -ForegroundColor DarkGray
    Push-Location (Join-Path $Root 'resources')
    try {
        Invoke-Tool 'rc' @('/nologo', '/fo', $resObj, 'app.rc')
    } finally { Pop-Location }
    return $resObj
}

function Build-App {
    param([string]$Config)
    $confDir = Join-Path $OutDir $Config
    $objDir = Join-Path $confDir 'obj'
    New-Item -ItemType Directory -Force -Path $objDir | Out-Null
    $flags = if ($Config -eq 'debug') { @('/Od', '/Zi', '/MDd', '/D_DEBUG') } else { @('/O2', '/Zi', '/MD', '/DNDEBUG') }

    $resObj = Build-Resources -Config $Config
    Write-Host "  compiling $($AppSources.Count) sources ($Config)" -ForegroundColor DarkGray
    $compileArgs = @('/c') + $CommonFlags + $CommonDefs + $flags + @("/Fo$objDir\", "/Fd$objDir\vc140.pdb")
    Invoke-Tool 'cl' ($compileArgs + $AppSources)
    if ($LASTEXITCODE -ne 0) { throw 'compilation failed' }

    $objects = @($AppSources | ForEach-Object {
        Join-Path $objDir ([System.IO.Path]::GetFileNameWithoutExtension($_) + '.obj')
    })
    $missing = @($objects | Where-Object { -not (Test-Path -LiteralPath $_) })
    if ($missing.Count -gt 0) { throw "Missing object files: $($missing -join ', ')" }

    $exePath = Join-Path $confDir 'AnimalPop.exe'
    $manifest = Join-Path $Root 'resources\app.manifest'
    $linkArgs = @('/nologo', '/DEBUG', '/INCREMENTAL:NO', "/OUT:$exePath", '/SUBSYSTEM:WINDOWS',
                  '/MANIFEST:EMBED', "/MANIFESTINPUT:$manifest") + $objects + @($resObj) + $Libs
    Invoke-Tool 'link' $linkArgs
    return $exePath
}

function Build-Tests {
    $confDir = Join-Path $OutDir 'release'
    $objDir = Join-Path $confDir 'obj_tests'
    New-Item -ItemType Directory -Force -Path $objDir | Out-Null
    $sources = @((Join-Path $Root 'tests\Tests.cpp'), (Join-Path $Root 'src\game\Engine.cpp'))
    $flags = @('/O2', '/MD', '/DNDEBUG', '/wd4996')
    Write-Host '  compiling engine tests' -ForegroundColor DarkGray
    $compileArgs = @('/c') + $CommonFlags + $CommonDefs + $flags + @("/Fo$objDir\")
    Invoke-Tool 'cl' ($compileArgs + $sources)
    $objects = @($sources | ForEach-Object { Join-Path $objDir ([System.IO.Path]::GetFileNameWithoutExtension($_) + '.obj') })
    $exePath = Join-Path $confDir 'AnimalPopTests.exe'
    Invoke-Tool 'link' (@('/nologo', '/INCREMENTAL:NO', "/OUT:$exePath", '/SUBSYSTEM:CONSOLE') + $objects)
    return $exePath
}

# ---------------------------------------------------------------------------
# Dispatch
# ---------------------------------------------------------------------------
Write-Host "AnimalPop  |  target=$Target" -ForegroundColor Cyan
try {
    if ($Target -in @('release', 'debug', 'package')) {
        $buildTarget = if ($Target -eq 'package') { 'release' } else { $Target }
        $exe = Build-App -Config $buildTarget
        Write-Host "  AnimalPop -> $exe" -ForegroundColor DarkGray

        if ($Target -eq 'package') {
            $pkgDir = Join-Path $OutDir 'package'
            New-Item -ItemType Directory -Force -Path $pkgDir | Out-Null
            Get-ChildItem -LiteralPath $pkgDir -File -ErrorAction SilentlyContinue | Remove-Item -Force
            $pkgExe = Join-Path $pkgDir 'AnimalPop.exe'
            Copy-Item -LiteralPath $exe -Destination $pkgExe -Force
            $mb = (Get-Item -LiteralPath $pkgExe).Length / 1MB
            Write-Host ("  PACKAGE -> {0} ({1:N2} MB, single executable)" -f $pkgExe, $mb) -ForegroundColor Green
        }

        if ($SelfTest) {
            $log = Join-Path (Split-Path -Parent $exe) 'selftest.log'
            if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
            $p = Start-Process -FilePath $exe -ArgumentList '--selftest' -WorkingDirectory (Split-Path -Parent $exe) -Wait -PassThru
            if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log | ForEach-Object { Write-Host $_ } }
            if ($p.ExitCode -ne 0) { throw "AnimalPop --selftest failed (exit $($p.ExitCode))" }
        }

        if ($Run) { Start-Process -FilePath $exe }
    }
    elseif ($Target -eq 'tests') {
        $exe = Build-Tests
        Write-Host "  AnimalPopTests -> $exe" -ForegroundColor DarkGray
        if ($Calib) { & $exe --calib } else { & $exe }
        if ($LASTEXITCODE -ne 0) { throw "AnimalPopTests failed (exit $LASTEXITCODE)" }
    }
}
catch {
    Write-Host ''
    Write-Host "BUILD FAILED: $($_.Exception.Message)" -ForegroundColor Red
    exit 1
}

Write-Host ''
Write-Host "BUILD OK ($Target)" -ForegroundColor Green
exit 0
