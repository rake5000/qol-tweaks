[CmdletBinding()]
param([string]$GameFolder, [string]$Zig, [string]$Symtest)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$root = $PSScriptRoot
$userData = Join-Path $env:LOCALAPPDATA 'KillHouseGames\DoorKickers2'
$destination = Join-Path $userData 'mods_upload\QOL Tweaks'
$package = Join-Path $root 'package'
$legacyHash = 'd9d5c848152ebe34b5073037d74fb8410f41e9a3d9f8df36006579126be4c140'
function Hash-File([string]$Path) { (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant() }
function Require-ClosedGame { if (Get-Process -Name DoorKickers2 -ErrorAction SilentlyContinue) { throw 'Close Door Kickers 2 completely before deploying.' } }
function Find-GameFolder {
    $roots = @()
    $steam = Get-ItemProperty -LiteralPath 'HKCU:\Software\Valve\Steam' -ErrorAction SilentlyContinue
    if ($steam.SteamPath) { $roots += $steam.SteamPath }
    if (${env:ProgramFiles(x86)}) { $roots += (Join-Path ${env:ProgramFiles(x86)} 'Steam') }
    foreach ($r in @($roots)) {
        $vdf = Join-Path $r 'steamapps\libraryfolders.vdf'
        if (Test-Path -LiteralPath $vdf -PathType Leaf) {
            foreach ($m in [regex]::Matches((Get-Content -LiteralPath $vdf -Raw), '"path"\s+"([^"\r\n]+)"')) { $roots += $m.Groups[1].Value.Replace('\\','\') }
        }
    }
    foreach ($r in ($roots | Select-Object -Unique)) {
        $acf = Join-Path $r 'steamapps\appmanifest_1239080.acf'
        if (!(Test-Path -LiteralPath $acf -PathType Leaf)) { continue }
        $m = [regex]::Match((Get-Content -LiteralPath $acf -Raw),'"installdir"\s+"([^"\r\n]+)"')
        if ($m.Success) {
            $candidate = Join-Path (Join-Path $r 'steamapps\common') $m.Groups[1].Value
            if (Test-Path -LiteralPath (Join-Path $candidate 'DoorKickers2.exe') -PathType Leaf) { return $candidate }
        }
    }
    return (Read-Host 'Enter the DK2 folder containing DoorKickers2.exe and DoorKickers2.pdb').Trim('"')
}
function Find-Zig([string]$Requested) {
    if ($Requested) {
        $command = Get-Command $Requested -ErrorAction Stop
        $version = (& $command.Source version | Out-String).Trim()
        if ($LASTEXITCODE -ne 0 -or $version -cne '0.16.0') { throw 'The supplied Zig must be 0.16.0.' }
        return $command.Source
    }
    $command = Get-Command zig.exe -ErrorAction SilentlyContinue
    if ($command) {
        $version = (& $command.Source version | Out-String).Trim()
        if ($LASTEXITCODE -eq 0 -and $version -ceq '0.16.0') { return $command.Source }
    }
    $python = Get-Command py.exe -ErrorAction SilentlyContinue
    $pyArgs = @('-3')
    if (!$python) { $python = Get-Command python.exe -ErrorAction SilentlyContinue; $pyArgs = @() }
    if (!$python) { throw 'Install Zig 0.16.0 or Python, or pass -Zig with the full executable path.' }
    # Windows PowerShell 5.1 can strip quotes inside Python -c arguments.
    # Use a real script file in the ignored build directory instead.
    $buildFolder = Join-Path $root 'build'
    New-Item -ItemType Directory -Force -Path $buildFolder | Out-Null
    $probe = Join-Path $buildFolder 'find-zig.py'
    @'
import importlib.util
import pathlib
spec = importlib.util.find_spec("ziglang")
if spec and spec.origin:
    print(pathlib.Path(spec.origin).parent / "zig.exe")
'@ | Set-Content -LiteralPath $probe -Encoding ASCII
    $existing = @()
    $probeExit = 1
    try {
        $existing = @(& $python.Source @pyArgs $probe)
        $probeExit = $LASTEXITCODE
    } catch {
        Write-Host ('Existing Zig lookup failed; trying local pinned tool: ' + $_.Exception.Message)
    }
    if ($probeExit -eq 0 -and $existing.Count -eq 1 -and $existing[0] -and (Test-Path -LiteralPath $existing[0] -PathType Leaf)) {
        $version = (& $existing[0] version | Out-String).Trim()
        if ($LASTEXITCODE -eq 0 -and $version -ceq '0.16.0') { return $existing[0] }
    }
    $toolFolder = Join-Path $root 'build\zig-tool'
    $exe = Join-Path $toolFolder 'ziglang\zig.exe'
    if (!(Test-Path -LiteralPath $exe -PathType Leaf)) {
        Write-Host 'Installing pinned Zig 0.16.0 into the ignored local build folder (no global tool changes).'
        & $python.Source @pyArgs -m pip install --disable-pip-version-check --target $toolFolder 'ziglang==0.16.0' | Out-Host
        if ($LASTEXITCODE -ne 0) { throw 'Local Zig installation failed.' }
    }
    $version = (& $exe version | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or $version -cne '0.16.0') { throw 'Could not verify local Zig 0.16.0.' }
    return $exe
}
function Read-Mod([string]$Path) {
    if (!(Test-Path -LiteralPath $Path -PathType Leaf)) { throw "Missing mod.xml: $Path" }
    [xml]$doc = Get-Content -LiteralPath $Path -Raw -Encoding UTF8
    $m = $doc.DocumentElement
    if ($m.Name -cne 'Mod' -or $m.GetAttribute('title') -cne 'QOL Tweaks' -or $m.GetAttribute('author') -cne 'Rake5000' -or $m.GetAttribute('gameVersion') -cne '114' -or $m.GetAttribute('ugcId') -cne '3846437095') { throw "Unexpected QOL package identity: $Path" }
    return $m
}
function Inventory([string]$Path) {
    $dir = Get-Item -LiteralPath $Path -Force
    if (!$dir.PSIsContainer -or ($dir.Attributes -band [IO.FileAttributes]::ReparsePoint)) { throw "Not a regular package directory: $Path" }
    $map = @{}
    foreach ($file in (Get-ChildItem -LiteralPath $Path -Recurse -Force)) {
        if ($file.Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Unexpected reparse point: $($file.FullName)" }
        if (!$file.PSIsContainer) { $map[$file.FullName.Substring($dir.FullName.TrimEnd('\').Length+1).Replace('\','/')] = Hash-File $file.FullName }
    }
    return $map
}
function Assert-Inventory($Actual, $Expected, [string]$Label) {
    if ($Actual.Count -ne $Expected.Count) { throw "$Label file count mismatch." }
    foreach ($key in $Expected.Keys) { if (!$Actual.ContainsKey($key) -or $Actual[$key] -cne $Expected[$key]) { throw "$Label mismatch: $key" } }
}
Require-ClosedGame
$null = Read-Mod (Join-Path $package 'mod.xml')
$null = Read-Mod (Join-Path $destination 'mod.xml')
$sourceFiles = Inventory $package
foreach ($name in $sourceFiles.Keys) { if ($name -match '(?i)(^|/)waypoints\.xml$|\.(dll|exe|pdb)$') { throw "Disallowed generated or vanilla file in source package: $name" } }
$oldFiles = Inventory $destination
if (!$oldFiles.ContainsKey('native/Rake5000QOLBase.dll')) { throw 'Existing native DLL missing.' }
foreach ($name in $oldFiles.Keys) {
    if ($name -ceq 'gui/waypoints.xml') { if ($oldFiles[$name] -cne $legacyHash) { throw 'Unknown QOL waypoints.xml; refusing to remove it.' } }
    elseif ($name -cne 'native/Rake5000QOLBase.dll' -and !$sourceFiles.ContainsKey($name)) { throw "Unexpected installed mod file; refusing to remove it: $name" }
}
if (!$GameFolder) { $GameFolder = Find-GameFolder }
if (!$GameFolder) { throw 'No DK2 folder selected.' }
$exe = Join-Path $GameFolder 'DoorKickers2.exe'; $pdb = Join-Path $GameFolder 'DoorKickers2.pdb'
$exeHash = Hash-File $exe; $pdbHash = Hash-File $pdb
$profiles = @(
    @{Id='114-A'; Exe='4b453c079e52102fd4598de86855b374d290059bd30b82a8e7f73168df518e40'; Pdb='1ed8f0fbd19c2d9b65f9025d29d8ab64f61c244ef3fca54ca14ae21f2a6ac8d4'},
    @{Id='114-B'; Exe='9847f612b2ccd97f98a0d8dcddfdbae53e23bc24ad6531db8c5e56b8b0a93b90'; Pdb='43a2b965f8852c77de8f6f5ec9b77f266b67c766eca6397088ab9ed2bc4d5cfd'},
    @{Id='115'; Exe='1c9fda2b94e75838c8908f41ab955d4254af4b765e618527c7e584b7fd1180f8'; Pdb='320f819a76dff2197c8c1c889a9c6fdd90b4cfe395e3affc5878984b0c7bcbbe'}
)
$matchesProfile = @($profiles | Where-Object { $_.Exe -ceq $exeHash -and $_.Pdb -ceq $pdbHash })
if ($matchesProfile.Count -ne 1) { throw 'Unrecognized EXE/PDB pair. No deployment performed.' }
$profile = $matchesProfile[0].Id
$head = (& git -C $root rev-parse HEAD | Out-String).Trim()
if ($LASTEXITCODE -ne 0 -or $head -cnotmatch '^[a-f0-9]{40}$') { throw 'Could not identify source revision.' }
$sourceStatus = (& git -C $root status --porcelain | Out-String).Trim()
if ($LASTEXITCODE -ne 0) { throw 'Could not inspect source status.' }
$Zig = Find-Zig $Zig
Write-Host "Game profile: $profile; Zig: $Zig"
Write-Host 'Building native module and running all regression fixtures locally.'
$params = @{Zig=$Zig; RunTests=$true}
if ($Symtest) { $params.GameFolder=$GameFolder; $params.Symtest=$Symtest }
& (Join-Path $root 'build.ps1') @params
$candidate = Join-Path $root 'build\Rake5000QOLBase.dll'
$dllHash = Hash-File $candidate
# Detect edits during build before replacing anything.
Assert-Inventory (Inventory $package) $sourceFiles 'Source package'
Assert-Inventory (Inventory $destination) $oldFiles 'Installed package'
if ((Hash-File $exe) -cne $exeHash -or (Hash-File $pdb) -cne $pdbHash) { throw 'Game files changed during compilation.' }
$archiveRoot = Join-Path $userData 'qol-deployments'
New-Item -ItemType Directory -Force -Path $archiveRoot | Out-Null
$lock = [IO.File]::Open((Join-Path $archiveRoot 'deployment.lock'),[IO.FileMode]::OpenOrCreate,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None)
$archive = Join-Path $archiveRoot ('qol-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '-' + [Guid]::NewGuid().ToString('N').Substring(0,8))
$stage = Join-Path $archive 'staged-package'
$backup = Join-Path $archive 'previous-package'
try {
    New-Item -ItemType Directory -Path $stage -Force | Out-Null
    foreach ($item in (Get-ChildItem -LiteralPath $package -Force)) { Copy-Item -LiteralPath $item.FullName -Destination $stage -Recurse -Force }
    New-Item -ItemType Directory -Path (Join-Path $stage 'native') -Force | Out-Null
    Copy-Item -LiteralPath $candidate -Destination (Join-Path $stage 'native\Rake5000QOLBase.dll')
    $expected = $sourceFiles.Clone(); $expected['native/Rake5000QOLBase.dll']=$dllHash
    Assert-Inventory (Inventory $stage) $expected 'Staged package'
    Require-ClosedGame
    Assert-Inventory (Inventory $destination) $oldFiles 'Installed package'
    # Same-volume directory moves, with full original package retained outside mods_upload.
    $oldMoved=$false; $newMoved=$false
    try {
        [IO.Directory]::Move($destination,$backup); $oldMoved=$true
        [IO.Directory]::Move($stage,$destination); $newMoved=$true
        Assert-Inventory (Inventory $destination) $expected 'Deployed package'
        Assert-Inventory (Inventory $backup) $oldFiles 'Backup package'
        $afterHead = (& git -C $root rev-parse HEAD | Out-String).Trim()
        if ($LASTEXITCODE -ne 0 -or $afterHead -cne $head) { throw 'Source revision changed during deployment.' }
        $afterStatus = (& git -C $root status --porcelain | Out-String).Trim()
        if ($LASTEXITCODE -ne 0 -or $afterStatus -cne $sourceStatus) { throw 'Source status changed during deployment.' }
        [ordered]@{source_sha=$head; source_dirty=[bool]$sourceStatus; build_id=$profile; exe_sha256=$exeHash; pdb_sha256=$pdbHash; dll_sha256=$dllHash; local_regression_tests_passed=$true; local_symtest_run=[bool]$Symtest; legacy_waypoints_xml_removed=$oldFiles.ContainsKey('gui/waypoints.xml'); previous_package=$backup; destination=$destination; workshop_published=$false} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $archive 'installed.json') -Encoding UTF8
    } catch {
        $failure = $_
        if ($newMoved) { [IO.Directory]::Move($destination,(Join-Path $archive 'failed-package')) }
        if ($oldMoved) { [IO.Directory]::Move($backup,$destination); Assert-Inventory (Inventory $destination) $oldFiles 'Restored package' }
        throw $failure
    }
    Write-Host 'QOL package installed locally. No GitHub Actions run and no Workshop publication.'
    Write-Host "Backup and receipt: $archive"
} finally { $lock.Dispose() }
