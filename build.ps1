[CmdletBinding()]
param(
    [string]$Zig = 'zig',
    [switch]$RunTests,
    [string]$GameFolder,
    [string]$Symtest
)
$ErrorActionPreference = 'Stop'
if ([bool]$GameFolder -ne [bool]$Symtest) { throw 'Supply both -GameFolder and -Symtest for loader validation.' }
$project = $PSScriptRoot
$source = Join-Path $project 'qol_base'
$build = Join-Path $project 'build'
New-Item -ItemType Directory -Force -Path $build | Out-Null
# Stage the mission settings button artwork and retire the old replay XML.
$settingsAssets = @(
    'textures/gui/rake5000_modules_normal.tga'
    'textures/gui/rake5000_modules_hover.tga'
)
foreach ($relative in $settingsAssets) {
    $asset = Join-Path $project "package/$relative"
    $output = Join-Path $build "package/$relative"
    if (!(Test-Path -LiteralPath $asset -PathType Leaf) -or !(Get-Item -LiteralPath $asset).Length) {
        throw "Missing or empty settings asset: $relative"
    }
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $output) | Out-Null
    Copy-Item -LiteralPath $asset -Destination $output -Force
    if ((Get-FileHash -LiteralPath $asset).Hash -ne (Get-FileHash -LiteralPath $output).Hash) {
        throw "Staged replay asset differs: $relative"
    }
}
Copy-Item -LiteralPath (Join-Path $project 'package-remove.json') -Destination $build -Force
Write-Host 'PASS: mission settings button textures staged and verified.'
$sources=@('qol_base.c','qol_ui.c','hotkeys.c','replays.c','names.c','settings.c','speed.c','sniper_auto_fire.c','pie_brightness.c','pie_brightness.S','workshop_description.c','workshop_mission_filter.c','workshop_mission_filter.S','../speed_changer/speed_step.S') | ForEach-Object {Join-Path $source $_}
& $Zig cc -DR5K_QOL_NATIVE -DR5K_QOL_UI -shared -target x86_64-windows-gnu -O2 -Wall -Wextra -Werror @sources -o (Join-Path $build 'Rake5000QOLBase.dll') -luser32 -lgdi32
if($LASTEXITCODE -ne 0){throw 'QOL Tweaks build failed'}
if ($RunTests) {
    & $Zig cc -target x86_64-windows-gnu -O0 -Wall -Wextra -Werror (Join-Path $source 'test_qol_settings.c') -o (Join-Path $build 'test_qol_settings.exe') -luser32
    if($LASTEXITCODE -ne 0){throw 'QOL settings tests build failed'}
    & (Join-Path $build 'test_qol_settings.exe')
    if($LASTEXITCODE -ne 0){throw 'QOL settings tests failed'}
    $sniperTest=Join-Path $build 'test_sniper_auto_fire.exe'
    & $Zig cc -target x86_64-windows-gnu -O2 -Wall -Wextra -Werror (Join-Path $source 'test_sniper_auto_fire.c') -o $sniperTest
    if($LASTEXITCODE -ne 0){throw 'Sniper auto-fire fixture build failed'}
    & $sniperTest
    if($LASTEXITCODE -ne 0){throw 'Sniper auto-fire fixture failed'}
    $workshopTest=Join-Path $build 'test_workshop_description.exe'
    & $Zig cc -target x86_64-windows-gnu -O0 -Wall -Wextra -Werror (Join-Path $source 'test_workshop_description.c') -o $workshopTest
    if($LASTEXITCODE -ne 0){throw 'Workshop description fixture build failed'}
    & $workshopTest
    if($LASTEXITCODE -ne 0){throw 'Workshop description fixture failed'}
    $missionFilterTest=Join-Path $build 'test_workshop_mission_filter.exe'
    & $Zig cc -target x86_64-windows-gnu -O0 -Wall -Wextra -Werror (Join-Path $source 'test_workshop_mission_filter.c') (Join-Path $source 'workshop_mission_filter.S') -o $missionFilterTest
    if($LASTEXITCODE -ne 0){throw 'Workshop mission filter fixture build failed'}
    & $missionFilterTest
    if($LASTEXITCODE -ne 0){throw 'Workshop mission filter fixture failed'}
    $brightnessTest=Join-Path $build 'test_pie_brightness.exe'
    & $Zig cc -target x86_64-windows-gnu -O0 -Wall -Wextra -Werror (Join-Path $source 'test_pie_brightness.c') (Join-Path $source 'pie_brightness.S') (Join-Path $source 'test_pie_brightness.S') -o $brightnessTest
    if($LASTEXITCODE -ne 0){throw 'Pie brightness test build failed'}
    & $brightnessTest
    if($LASTEXITCODE -ne 0){throw 'Pie brightness tests failed'}
    $namesTest=Join-Path $build 'test_name_hover.exe'
    & $Zig cc -target x86_64-windows-gnu -O0 -Wall -Wextra -Werror (Join-Path $project 'selected_trooper_name/test_name_hover.c') -o $namesTest -luser32
    if($LASTEXITCODE -ne 0){throw 'Trooper name hover fixture build failed'}
    & $namesTest
    if($LASTEXITCODE -ne 0){throw 'Trooper name hover fixture failed'}
    $grenadeTest=Join-Path $build 'test_grenade_wheel.exe'
    & $Zig cc -target x86_64-windows-gnu -O0 -Wall -Wextra -Werror (Join-Path $project 'modloader_ports/test_grenade_wheel.c') -o $grenadeTest -luser32 -lgdi32
    if($LASTEXITCODE -ne 0){throw 'Grenade wheel test build failed'}
    & $grenadeTest
    if($LASTEXITCODE -ne 0){throw 'Grenade wheel tests failed'}
    $wheelTest=Join-Path $build 'test_native_wheel_input.exe'
    & $Zig cc -target x86_64-windows-gnu -O0 -Wall -Wextra -Werror (Join-Path $project 'modloader_ports/test_native_wheel_input.c') -o $wheelTest -luser32 -lgdi32
    if($LASTEXITCODE -ne 0){throw 'XML-free wheel fixture build failed'}
    & $wheelTest
    if($LASTEXITCODE -ne 0){throw 'XML-free wheel fixture failed'}
    $replayTest=Join-Path $build 'test_replay_115.exe'
    & $Zig cc -target x86_64-windows-gnu -O0 -Wall -Wextra -Werror (Join-Path $project 'modloader_ports/test_replay_115.c') -o $replayTest -luser32
    if($LASTEXITCODE -ne 0){throw '1.15 replay fixture build failed'}
    & $replayTest
    if($LASTEXITCODE -ne 0){throw '1.15 replay fixture failed'}
    $pieTest=Join-Path $build 'test_pie_bridge_115.exe'
    & $Zig cc -target x86_64-windows-gnu -O2 -Wall -Wextra -Werror (Join-Path $project 'modloader_ports/test_pie_bridge_115.c') -o $pieTest
    if($LASTEXITCODE -ne 0){throw 'Pie drag bridge fixture build failed'}
    & $pieTest
    if($LASTEXITCODE -ne 0){throw 'Pie drag bridge fixture failed'}
    $doorQueryTest=Join-Path $build 'test_door_query.exe'
    & $Zig cc -target x86_64-windows-gnu -O2 -Wall -Wextra -Werror (Join-Path $project 'modloader_ports/test_door_query.c') -o $doorQueryTest
    if($LASTEXITCODE -ne 0){throw 'Native door query fixture build failed'}
    & $doorQueryTest
    if($LASTEXITCODE -ne 0){throw 'Native door query fixture failed'}
    $speed=Join-Path $project 'speed_changer'
    & $Zig cc -DR5K_QOL_NATIVE -DR5K_QOL_UI -target x86_64-windows-gnu -O2 -Wall -Wextra -Werror (Join-Path $speed 'test_speed_step_115.c') (Join-Path $speed 'test_speed_step_115.S') (Join-Path $speed 'speed_step.S') -o (Join-Path $build 'test_native_speed_step_115.exe')
    if($LASTEXITCODE -ne 0){throw '1.15 native speed fixture build failed'}
    & (Join-Path $build 'test_native_speed_step_115.exe')
    if($LASTEXITCODE -ne 0){throw '1.15 native speed fixture failed'}
    & $Zig cc -DR5K_QOL_NATIVE -target x86_64-windows-gnu -O2 -Wall -Wextra -Werror (Join-Path $speed 'test_speed_settings.c') (Join-Path $speed 'speed_step.S') -o (Join-Path $build 'test_native_speed_settings.exe') -luser32 -lgdi32
    if($LASTEXITCODE -ne 0){throw 'Native speed settings test build failed'}
    & (Join-Path $build 'test_native_speed_settings.exe')
    if($LASTEXITCODE -ne 0){throw 'Native speed settings test failed'}
}
if ($Symtest) {
    & $Symtest $GameFolder (Join-Path $build 'Rake5000QOLBase.dll')
    if ($LASTEXITCODE -ne 0) { throw 'QOL Tweaks loader validation failed.' }
}
