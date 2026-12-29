<#
.SYNOPSIS
    Stages, optionally BuildPlugin-verifies, and packages UI Forge Studio v2.9.0
    into a clean, unencrypted Fab / GitHub Release zip archive.

.DESCRIPTION
    Creates a temporary staging copy of UIForgeStudio (never modifying the source
    directory or original .uplugin), excludes build caches, Python bytecode, git
    metadata, archives, this packager script, FAB_LISTING_GUIDE.md, Tools/,
    Content/Materials/PB_Challenge/, Content/Textures/October2026/, and
    Content/Textures/December2026/, patches EngineVersion in the staged .uplugin,
    verifies no PunchBags, Tools, smoke-test, cache, or bytecode entries leak
    into the zip, optionally runs RunUAT BuildPlugin (-TargetPlatforms=Win64)
    to verify compilation, and writes UIForgeStudio_v2.9.0_UE<Major.Minor>.zip.

.EXAMPLE
    .\package_fab_release.ps1 -EngineRoot "C:\Program Files\Epic Games\UE_5.5" -EngineVersion "5.5.0"

.EXAMPLE
    .\package_fab_release.ps1 -EngineRoot "G:\UE_5.9" -EngineVersion "5.9.0"

.EXAMPLE
    .\package_fab_release.ps1 -EngineVersion "5.5.0" -SkipBuild
#>

[CmdletBinding()]
param(
    [Parameter(Mandatory = $false)]
    [string]$EngineRoot = "",

    [Parameter(Mandatory = $true)]
    [ValidatePattern('^\d+\.\d+\.\d+$')]
    [string]$EngineVersion,

    [Parameter(Mandatory = $false)]
    [string]$OutputDir = "",

    [Parameter(Mandatory = $false)]
    [switch]$SkipBuild
)

Set-StrictMode -Version Latest
$ErrorActionPreference = "Stop"

$PluginVersion = "2.9.0"
$PluginName    = "UIForgeStudio"
$SourceDir     = (Resolve-Path $PSScriptRoot).Path

if ([string]::IsNullOrWhiteSpace($OutputDir)) {
    $OutputDir = Join-Path $SourceDir "..\_FabReleases"
}

if (-not $SkipBuild) {
    if ([string]::IsNullOrWhiteSpace($EngineRoot)) {
        throw "EngineRoot is required unless -SkipBuild is specified. Example: -EngineRoot 'C:\Program Files\Epic Games\UE_5.5'"
    }
    $RunUAT = Join-Path $EngineRoot "Engine\Build\BatchFiles\RunUAT.bat"
    if (-not (Test-Path -LiteralPath $RunUAT -PathType Leaf)) {
        throw "RunUAT.bat not found at '$RunUAT'. Verify -EngineRoot."
    }
}

$VersionParts = $EngineVersion.Split('.')
$MajorMinor   = "$($VersionParts[0]).$($VersionParts[1])"
$ZipFileName  = "${PluginName}_v${PluginVersion}_UE${MajorMinor}.zip"

if (-not (Test-Path -LiteralPath $OutputDir)) {
    New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null
}
$ResolvedOutputDir = (Resolve-Path $OutputDir).Path
$ZipPath           = Join-Path $ResolvedOutputDir $ZipFileName

$TempRoot   = Join-Path ([System.IO.Path]::GetTempPath()) ("UIForgeStudio_Stage_" + [guid]::NewGuid().ToString("N"))
$StagedDir  = Join-Path $TempRoot $PluginName
$TempBuilt  = Join-Path $TempRoot "_BuildPluginOut"

$ExcludedDirNames = @(
    "Binaries",
    "Intermediate",
    "Saved",
    "DerivedDataCache",
    ".vs",
    ".idea",
    ".git",
    "__pycache__",
    "Tools"
)

$ExcludedRelPrefixes = @(
    "Content/Materials/PB_Challenge/",
    "Content/Textures/October2026/",
    "Content/Textures/December2026/"
)

$ExcludedFileNames = @(
    "package_fab_release.ps1",
    "FAB_LISTING_GUIDE.md"
)

$ExcludedExtensions = @(
    ".pyc",
    ".zip"
)

function Test-IsExcludedPath {
    param(
        [Parameter(Mandatory = $true)]
        [string]$RelativePath,
        [Parameter(Mandatory = $true)]
        [bool]$IsDirectory
    )

    $Norm = $RelativePath.Replace('\', '/').TrimStart('/')
    $CheckSlash = if ($IsDirectory -and -not $Norm.EndsWith('/')) { "$Norm/" } else { $Norm }

    foreach ($Prefix in $ExcludedRelPrefixes) {
        if ($CheckSlash.StartsWith($Prefix, [System.StringComparison]::OrdinalIgnoreCase)) {
            return $true
        }
    }

    $Segments = $Norm.Split('/', [System.StringSplitOptions]::RemoveEmptyEntries)
    foreach ($Seg in $Segments) {
        foreach ($BadDir in $ExcludedDirNames) {
            if ($Seg.Equals($BadDir, [System.StringComparison]::OrdinalIgnoreCase)) {
                return $true
            }
        }
    }

    if (-not $IsDirectory) {
        $FileName = [System.IO.Path]::GetFileName($Norm)
        foreach ($BadFile in $ExcludedFileNames) {
            if ($FileName.Equals($BadFile, [System.StringComparison]::OrdinalIgnoreCase)) {
                return $true
            }
        }
        $Ext = [System.IO.Path]::GetExtension($FileName)
        foreach ($BadExt in $ExcludedExtensions) {
            if ($Ext.Equals($BadExt, [System.StringComparison]::OrdinalIgnoreCase)) {
                return $true
            }
        }
    }

    return $false
}

try {
    Write-Host "=== UI Forge Studio v$PluginVersion Release Packager ===" -ForegroundColor Cyan
    Write-Host "Source       : $SourceDir"
    Write-Host "EngineVersion: $EngineVersion"
    Write-Host "Output Zip   : $ZipPath"
    Write-Host "SkipBuild    : $($SkipBuild.IsPresent)"
    Write-Host ""

    New-Item -ItemType Directory -Path $StagedDir -Force | Out-Null

    Write-Host "[1/4] Staging clean plugin copy..." -ForegroundColor Yellow
    $AllItems = Get-ChildItem -LiteralPath $SourceDir -Recurse -Force
    $CopiedFiles = 0

    foreach ($Item in $AllItems) {
        $RelPath = $Item.FullName.Substring($SourceDir.Length).TrimStart('\', '/')
        if ([string]::IsNullOrWhiteSpace($RelPath)) { continue }

        if (Test-IsExcludedPath -RelativePath $RelPath -IsDirectory $Item.PSIsContainer) {
            continue
        }

        $DestPath = Join-Path $StagedDir $RelPath
        if ($Item.PSIsContainer) {
            if (-not (Test-Path -LiteralPath $DestPath)) {
                New-Item -ItemType Directory -Path $DestPath -Force | Out-Null
            }
        } else {
            $DestParent = Split-Path -Parent $DestPath
            if (-not (Test-Path -LiteralPath $DestParent)) {
                New-Item -ItemType Directory -Path $DestParent -Force | Out-Null
            }
            Copy-Item -LiteralPath $Item.FullName -Destination $DestPath -Force
            $CopiedFiles++
        }
    }
    Write-Host "Staged $CopiedFiles files into $StagedDir"

    Write-Host "[2/4] Patching EngineVersion -> $EngineVersion in staged .uplugin..." -ForegroundColor Yellow
    $StagedUplugin = Join-Path $StagedDir "$PluginName.uplugin"
    if (-not (Test-Path -LiteralPath $StagedUplugin -PathType Leaf)) {
        throw "Staged descriptor not found at '$StagedUplugin'."
    }
    $RawDescriptor = [System.IO.File]::ReadAllText($StagedUplugin, [System.Text.Encoding]::UTF8)
    $Pattern = '("EngineVersion"\s*:\s*")[^"]*(")'
    if ($RawDescriptor -notmatch $Pattern) {
        throw "Could not locate `"EngineVersion`" field in '$StagedUplugin'."
    }
    $PatchedDescriptor = [System.Text.RegularExpressions.Regex]::Replace($RawDescriptor, $Pattern, "`${1}${EngineVersion}`${2}", 1)
    $Utf8NoBom = New-Object System.Text.UTF8Encoding($false)
    [System.IO.File]::WriteAllText($StagedUplugin, $PatchedDescriptor, $Utf8NoBom)

    if (-not $SkipBuild) {
        Write-Host "[3/4] Running RunUAT BuildPlugin verification..." -ForegroundColor Yellow
        $RunUAT = Join-Path $EngineRoot "Engine\Build\BatchFiles\RunUAT.bat"
        $BuildArgs = @(
            "BuildPlugin",
            "-Plugin=$StagedUplugin",
            "-Package=$TempBuilt",
            "-TargetPlatforms=Win64",
            "-Rocket"
        )
        & $RunUAT @BuildArgs
        if ($LASTEXITCODE -ne 0) {
            throw "RunUAT BuildPlugin failed with exit code $LASTEXITCODE."
        }
        if (Test-Path -LiteralPath $TempBuilt) {
            Remove-Item -LiteralPath $TempBuilt -Recurse -Force
        }
    } else {
        Write-Host "[3/4] Skipping RunUAT BuildPlugin (-SkipBuild set)." -ForegroundColor DarkGray
    }

    # Ensure zero build outputs exist in staged copy before zipping
    foreach ($DirName in $ExcludedDirNames) {
        $Residual = Get-ChildItem -LiteralPath $StagedDir -Recurse -Force -Directory | Where-Object { $_.Name -ieq $DirName }
        foreach ($R in $Residual) {
            if (Test-Path -LiteralPath $R.FullName) {
                Remove-Item -LiteralPath $R.FullName -Recurse -Force
            }
        }
    }
    foreach ($Prefix in $ExcludedRelPrefixes) {
        $ResidualPath = Join-Path $StagedDir ($Prefix.TrimEnd('/').Replace('/', '\'))
        if (Test-Path -LiteralPath $ResidualPath) {
            Remove-Item -LiteralPath $ResidualPath -Recurse -Force
        }
    }

    Write-Host "[4/4] Creating unencrypted zip with forward-slash entries..." -ForegroundColor Yellow
    if (Test-Path -LiteralPath $ZipPath) {
        Remove-Item -LiteralPath $ZipPath -Force
    }

    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem

    $ZipStream = [System.IO.File]::Open($ZipPath, [System.IO.FileMode]::CreateNew)
    $Archive   = New-Object System.IO.Compression.ZipArchive($ZipStream, [System.IO.Compression.ZipArchiveMode]::Create, $false)
    try {
        $StagedFiles = Get-ChildItem -LiteralPath $StagedDir -Recurse -Force -File | Sort-Object FullName
        foreach ($File in $StagedFiles) {
            $Rel = $File.FullName.Substring($StagedDir.Length).TrimStart('\', '/').Replace('\', '/')
            $EntryName = "$PluginName/$Rel"
            [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
                $Archive,
                $File.FullName,
                $EntryName,
                [System.IO.Compression.CompressionLevel]::Optimal
            ) | Out-Null
        }
    } finally {
        $Archive.Dispose()
        $ZipStream.Dispose()
    }

    # Verify archive contents & forbidden entries
    $ReadArchive = [System.IO.Compression.ZipFile]::OpenRead($ZipPath)
    $BadHits = New-Object System.Collections.Generic.List[string]
    $TotalZipEntries = 0
    try {
        foreach ($Entry in $ReadArchive.Entries) {
            $TotalZipEntries++
            $E = $Entry.FullName
            if ($E -match 'PB_Challenge|PBChallenge|October2026|December2026|UIForgePBChallengeWidget|Tools/|verify_plugin_invariants|live_mcp_smoke_test|Binaries/|Intermediate/|Saved/|__pycache__|\.pyc$' -or
                $E -match '(^|/)FAB_LISTING_GUIDE\.md$') {
                $BadHits.Add($E)
            }
        }
    } finally {
        $ReadArchive.Dispose()
    }

    if ($BadHits.Count -gt 0) {
        throw "Forbidden entries detected in zip: $($BadHits -join ', ')"
    }

    Write-Host ""
    Write-Host "=== Included Folder Summary ===" -ForegroundColor Green
    $TopFolders = Get-ChildItem -LiteralPath $StagedDir -Directory | Sort-Object Name
    foreach ($Folder in $TopFolders) {
        $Measure = Get-ChildItem -LiteralPath $Folder.FullName -Recurse -File | Measure-Object -Property Length -Sum
        $SizeMB  = if ($Measure.Sum) { [math]::Round($Measure.Sum / 1MB, 2) } else { 0.0 }
        Write-Host ("  {0,-16} {1,5} files  {2,7:N2} MB" -f $Folder.Name, $Measure.Count, $SizeMB)
    }

    $ZipSizeMB = [math]::Round(((Get-Item -LiteralPath $ZipPath).Length / 1MB), 2)
    Write-Host ""
    Write-Host "Zip created : $ZipPath ($ZipSizeMB MB, $TotalZipEntries entries)" -ForegroundColor Green
    Write-Host "Checks OK   : PB_Challenge, PBChallenge, October2026, December2026, UIForgePBChallengeWidget, Tools/, verify_plugin_invariants, live_mcp_smoke_test, Binaries/, Intermediate/, Saved/, __pycache__/, FAB_LISTING_GUIDE.md, and *.pyc are ABSENT." -ForegroundColor Green
}
finally {
    if (Test-Path -LiteralPath $TempRoot) {
        Remove-Item -LiteralPath $TempRoot -Recurse -Force -ErrorAction SilentlyContinue
    }
}
