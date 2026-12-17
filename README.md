# QOL Tweaks

Windows x64 native module for Door Kickers 2 1.15 and 1.14 (114-A and 114-B), with Modloader 2.0.2 (API v3). Additional order and plan-editing hotkeys, go-code controls, replay speed, trooper names, game-speed controls and shared settings.

## Version 0.4.12-dev

- Additional gameplay hotkeys and Speed Changer shortcuts are suspended while the map editor is open. Pending hotkey requests are canceled, and normal controls return automatically after leaving the editor. Native editor controls and saved bindings are unchanged. Local validation pending.

## Version 0.4.11-dev

- Extends the DK2 1.15 mod upload description capacity from 4095 to 8000 UTF-8 bytes, including BBCode, with one additional byte for the NUL terminator. Enabled automatically on the verified build.
- Preserves normal editing, manifest saving and publishing for both new and existing mods. Existing descriptions beyond the supported byte limit are rejected before opening the upload dialog instead of silently shortened. A diagnostic in the Modloader log explains the generic game validation error.
- Leaves map uploads, Steamworks calls and all other upload fields unchanged. Local validation and Steam acceptance at exactly 8000 bytes are pending.

## Version 0.4.9

- Added DK2 1.15 support while retaining 1.14 profiles, saved settings and custom hotkeys.
- Restored the DK2 1.15 door retreat position correction for paired Open & center-check orders and the facing correction for solo and paired orders. Removed temporary per-order tracing after the 0.4.8-dev trial.
- Ported Disable FOV preview fading to 1.15. The existing preference applies to pie, look and strafe previews. Suppression retains native fading.
- Updated door and go-code settings help to use action names so it stays accurate after rebinding.

## Version 0.4.5

- Added a configurable smoke grenade hotkey (Ctrl+Shift+F). Native Shift+F and existing grenade shortcuts remain unchanged.
- Improved action hotkeys for eligible controlled NPCs, including sprint, reload, crouch and movement/contact mode; Alt+C also clears eligible controlled NPC plans.
- Added a dedicated Mission Intel settings tab when the optional module provides its settings interface.

The maintainer confirmed all five smoke hotkey in-game checks on 0.4.5-dev (`7a39de24cdbddaa1f5e2f5d248a3914b69dc4055`). The stable release changes only the manifest version and documentation/Workshop metadata. Build and validate the final artifact locally before publishing.

## Version 0.4.0

- Added Default Interaction (X): toggle the game's offered interaction on a hovered trooper or path point without opening the action wheel (114-B).
- Added Disable FOV preview fading, enabled by default; moved this option from Rake5000 Gameplay Tweaks.
- Reorganized the shared settings window, with six focused Gameplay Tweaks tabs, yellow headings and aligned controls.
- Improved hotkey customization: dedicated Clear buttons, Backspace and Delete are bindable, Escape cancels assignment.

**Compatibility:** Default Interaction is available on 114-B. If using Rake5000 Gameplay Tweaks, update both mods together to QOL Tweaks 0.4.0 and Rake5000 Gameplay Tweaks 0.5.0: the FOV preview patch now belongs exclusively to QOL Tweaks. QOL Tweaks also works independently. Fully restart the game after updating.

The maintainer validated development candidate `3768592e572583a0c299af158e451911dc4d2a55` (0.3.39-dev) on 114-B with Modloader 2.0.2: local build, regression suite and in-game smoke test passed. The stable native source differs only in the manifest version. Build and smoke-test the stable artifact locally before publishing.

## Features

- 27 configurable hotkeys for movement, weapons, actions, plan editing, go-codes and game speed.
- Assign go-codes A-D and toggle automatic execution.
- Adjust game speed during play and watch replays at normal speed.
- Display trooper names on hover or permanently, with configurable size and spacing.
- Disable FOV preview fading in Orders & Shortcuts (on by default).
- Open & Center-Check (O): experimental automated door-opening sequence; normal Open Door Only (Shift+O) remains available.
- Shared in-game Rake5000 settings, including compatible Gameplay Tweaks and other installed settings providers.

Detailed development history and previous releases are retained in the Git commit history.

## Local build and test

Install Zig 0.16.0 and put it on PATH (or pass the exact executable as `-Zig`). In PowerShell:

```powershell
.\build.ps1 -RunTests
```

This compiles `build/Rake5000QOLBase.dll` and runs the existing Windows regression fixtures locally. Supply `-GameFolder` and `-Symtest` together if a local SDK validator is available. The release installer also checks the installed EXE/PDB hash pair against the already validated 114-A/B identities before deploying. Earlier game builds are not qualified for the XML-free package.

## Packaging and publishing

The complete package is to be staged from the repository's `package/` folder (mod-specific assets, Workshop metadata and the marker file), plus the locally built DLL at `native/Rake5000QOLBase.dll`. The 0.3.6 release preparation imports the maintainer-supplied non-generated package files. Never copy vanilla game XML, proprietary game binaries/PDBs, or a compiled DLL into source control. Retire only QOL's known legacy `gui/waypoints.xml`, backing it up outside the mod tree. Keep the Workshop identity, native filename, configuration identities and unrelated mods unchanged.

GitHub is source control and the public source-code reference; routine builds, tests, packaging and deployment execute locally, not through Actions. Reuse the established exact-build evidence for version-only releases; when new native contracts or game builds require investigation, collect targeted evidence locally. Smoke-test the actual final deployed DLL before Workshop publication. See [regression requirements](REGRESSION_REQUIREMENTS.md) and [baseline reconciliation](PORT_BASELINE_RECONCILIATION.md).

## License

Rake5000 source, tests and build scripts use PolyForm Noncommercial 1.0.0. The bundled DK2 Modloader SDK header retains its MIT license.

### Local build-and-deploy installer

For maintainer development in the unified local-first workspace, use `"Update DK2 Mods.cmd" -Module QOLBase`. The standalone installer below is a fallback for independent source checkouts, not the routine maintainer workflow.

Run `Install QOL Tweaks.cmd` from the repository root, or `powershell -NoProfile -ExecutionPolicy Bypass -File .\deploy-local.ps1`. The installer compiles and runs the existing regression suite locally using Zig 0.16.0, identifies the exact supported game build, stages the complete source package, retains a verified backup and installs the DLL and package assets together. It does not invoke GitHub Actions. Optional `-GameFolder`, `-Zig` and `-Symtest` parameters select explicit local paths. The executable and PDB are only read for identification; `-Symtest` is optional and its use is recorded in the deployment receipt. If Zig is unavailable, the installer may acquire the pinned tool via Python/pip into the ignored `build/` directory, without changing global tools.

The repository's `package/` contains the complete mod-specific non-generated payload supplied by the maintainer, including the Workshop artwork, textures, marker and metadata. No `gui/waypoints.xml` or prebuilt module is included. Backups and deployment receipts are under `%LOCALAPPDATA%\KillHouseGames\DoorKickers2\qol-deployments`, outside the uploaded mod directory. A receipt records the Git revision, source dirty status, game and DLL hashes, and local test status. Review the Workshop changelog and smoke-test before manually publishing. Routine Git pushes should include only source, assets and instructions; do not upload DLLs or launch Actions.

## 0.4.7-dev

Initial DK2 1.15 migration against the exact executable/PDB pair documented in [native research](https://github.com/rake5000/dk2-symbol-checks/blob/78a6a0254010dd4c62761f8251c925eb8b65a8c9/handover/115/README.md). Adds the separate 115 profile, cursor and Default Interaction bindings, native door query and completion synchronization, pie right-drag, normal-speed replay, a dedicated Speed Changer bridge, name overlays and the 115 package and installer identity. Keeps the 114 profiles and configuration identities. Regression fixtures extend the existing replay, input, ownership, overlay and speed checks to 115.

## 0.4.6-dev

Use action names instead of fixed configurable hotkey chords in go-code and door-sequence settings help. Existing bindings, settings and behavior remain unchanged.

## 0.4.5-dev

Changes the smoke grenade default to Ctrl+Shift+F to leave the native Shift+F Go Silent / Go Loud command available. Alt remains reserved for state toggles. Existing saved custom bindings are preserved; if the earlier development default was saved, rebind Smoke grenade to Ctrl+Shift+F or reset Orders & Shortcuts.

## 0.4.4-dev

Added configurable Smoke grenade (initial development default Shift+F) in Orders & Shortcuts. Uses the existing native grenade wheel selection with positive quantity and enabled action checks. Smoke equipment is recognized by a case-insensitive `smoke` substring in its internal equipment name after the native grenade type/action checks; equipment with opaque names needs explicit identification. Existing F, Ctrl+F and Alt+F are unchanged. Existing custom Shift+F bindings take priority over the new default.

## 0.4.3-dev

Adds a dedicated Mission Intel tab to the shared settings window when Mission Intel publishes its settings provider. Reset this tab restores only Mission Intel preferences. No Mission Intel dependency is required.
