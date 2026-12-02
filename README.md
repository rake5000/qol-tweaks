# Rake5000 QOL Tweaks

Windows x64 native module for Door Kickers 2 builds 114-A and 114-B (silent update) and Modloader 2.0.2 (API v3). It includes additional order hotkeys, replay speed, trooper names, game speed controls, and the shared mission settings menu.

Version 0.3.1 restores compatibility with the DK2 1.14 silent update (114-B) while retaining the original 114-A profile. The maintainer confirmed the 0.3.1-dev port working in-game on December 2, 2026; the original 114-A behavior was confirmed across 0.2.43-dev through 0.2.45-dev. The archived 1.12 code path is retained but is not qualified for deployment by the current validation gate. The archived 1.13 executable fails offline initialization. See [regression requirements](REGRESSION_REQUIREMENTS.md) for verified behavior, build-specific caveats and release gates.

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
