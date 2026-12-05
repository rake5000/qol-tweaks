# Rake5000 QOL Tweaks

Windows x64 native module for Door Kickers 2 builds 114-A and 114-B (silent update) and Modloader 2.0.2 (API v3). It includes additional order hotkeys, replay speed, trooper names, game speed controls, and the shared mission settings menu.

Version 0.3.3 supports the two verified DK2 1.14 executables (114-A and 114-B, the silent update). It restores the tested 0.2.58-dev foreground name renderer, including visibility during trooper/path hover and waypoint UI, localized names, footprint positioning, modal handling, and integer name size/gap defaults (13/10). The maintainer confirmed the repaired 0.3.3-dev build working in-game on 114-B. All regression fixtures and offline initialization checks passed on both exact 114 profiles for the tested candidate. Earlier game builds are not qualified for deployment by the current validation gate. See [regression requirements](REGRESSION_REQUIREMENTS.md) and [baseline reconciliation](PORT_BASELINE_RECONCILIATION.md).

The development deployment gate requires a successful private validation of the exact source revision, validation revision, DLL hash and installed executable/PDB pair. The reported game version alone is insufficient. Offline validation does not replace in-game testing.

## Build and test

Install Zig 0.16.0 and put it on PATH. From PowerShell, run:

```powershell
.\build.ps1 -RunTests
```

The build produces `build/Rake5000QOLBase.dll`. The offline tests require no game installation. To also validate Modloader initialization, supply `-GameFolder` and `-Symtest` with the game directory and the SDK validation executable.

The existing QOL Tweaks package supplies the game UI XML and artwork. For in-game testing, use its existing deployment workflow and restart the game. The DLL name and configuration identities are retained for existing installations.

## License

Rake5000 source, tests, and build scripts use PolyForm Noncommercial 1.0.0. The bundled DK2 Modloader SDK header retains its MIT license.

0.3.4-dev changes only the visible Gameplay Tweaks tab label in the shared settings window to Rake5000 Gameplay Tweaks. The 0.3.3 functionality, configuration and native bindings remain unchanged.

Version 0.3.5 restores outside-click dismissal of the trooper action wheel while retaining its normal placement. The maintainer confirmed 0.3.5-dev working in game on 114-B. The shared Gameplay Tweaks settings tab uses its current display name.

0.3.6-dev migrates 1.14 action wheel hotkeys from the legacy `gui/waypoints.xml` replacement to the original native waypoint events. For the XML-free candidate, retire **only QOL's** former override after verified DLL deployment, backing it up outside the mod tree. Do not copy vanilla XML into the mod or touch any other mod's XML. Earlier builds are not qualified for this migration. In-game verification is pending.
