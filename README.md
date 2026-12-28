# QOL Tweaks

Windows x64 native module for Door Kickers 2 1.15 with DK2 Modloader 2.0.3 (API v3). Additional order and plan-editing hotkeys, go-code controls, replay speed, trooper names, game-speed controls and shared settings.

## Version 0.4.58-dev

- Fix upside-down lettering on the QOL mission button and match the TOC replay font.

## Version 0.4.57-dev

- The mission settings button reads **QOL** and shows **QOL Tweaks settings**.

## Version 0.4.56-dev

- The shared Rake5000 settings button is available during missions. Tactical Orbit Camera provides its own replay settings button.

## Version 0.4.48-dev

- QOL settings have a dedicated **Diagnostics** tab. Enable **Log Default Interaction diagnostics** there to capture X-DIAG entries in dk2ml.log.

## Version 0.4.47-dev

- Enable **Log Default Interaction diagnostics** in QOL Tweaks under **Orders & Shortcuts** to write X-DIAG entries to dk2ml.log. The option defaults to off.

## Version 0.4.46-dev

- Temporary X-DIAG logging for Default Interaction (#39) on DK2 1.16. Records physical requests, rejection/cancellation reasons, offered action and native dispatch. No gameplay changes; no per-frame logging. Native request dispatch is not confirmation that the game executed the action.

## Version 0.4.19

- Retired native support for older DK2 builds and reduced startup logging. Current-build layout checks, settings, and hotkeys are retained.

## Version 0.4.17-dev

- Removes the unused ImGui text line height symbol lookup to avoid a spurious Modloader warning.

## Version 0.4.16-dev

- Attach the replay settings button whenever the native replay HUD is available, rather than waiting for the replay flag. Log installed XML presence and unresolved GUI items for the reported missing button.

## Version 0.4.15-dev

- Adds a native-style Rake5000 mod settings button to the full replay HUD. Opens the existing shared settings window during playback and pause; normal Esc menu behavior is unchanged.
- Replay HUD insertion uses the Modloader GUI kit and standalone XML, following the approach in [era's Free Camera](https://github.com/gabrweu/doorkickers-freecamera). In-game placement, interaction and compatibility checks pending.

## Version 0.4.14

- Adds an "Only unplayed" filter next to the Workshop mission sorting control on DK2 1.15. Enabled by default; the preference is saved. Maps with a recorded result, even zero stars, are hidden. Search, sorting and the random map entry retain native behavior. All eight maintainer in-game checks passed on 0.4.14-dev, including checkbox alignment and preference persistence.

## Version 0.4.12

- Additional gameplay hotkeys and Speed Changer shortcuts are suspended while the map editor is open. Pending hotkey requests are canceled, and normal controls return automatically after leaving the editor. Native editor controls and saved bindings are unchanged. All five maintainer in-game checks passed, including repeated editor entry/exit and gameplay hotkey restoration.

- Extends the DK2 1.15 mod upload description capacity from 4095 to 8000 UTF-8 bytes, including BBCode, with one additional byte for the NUL terminator. Enabled automatically on the verified build.
- Preserves normal editing, manifest saving and publishing for both new and existing mods. Existing descriptions beyond the supported byte limit are rejected before opening the upload dialog instead of silently shortened. A diagnostic in the Modloader log explains the generic game validation error.
- Leaves map uploads, Steamworks calls and all other upload fields unchanged. The maintainer confirmed successful Workshop publication of an extended description and subsequent shortening. Exact 8000-byte acceptance and over-limit rejection have not been independently confirmed in-game.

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

**Compatibility:** QOL Tweaks targets DK2 1.15. QOL Tweaks works independently. When using Realistic Gameplay Overhaul, keep both modules updated; the FOV preview patch belongs exclusively to QOL Tweaks. Fully restart the game after updating.

The maintainer validated development candidate `3768592e572583a0c299af158e451911dc4d2a55` (0.3.39-dev) on 114-B with Modloader 2.0.2: local build, regression suite and in-game smoke test passed. The stable native source differs only in the manifest version. Build and smoke-test the stable artifact locally before publishing.

## Features

- Filter Workshop missions to show only maps without a recorded result (1.15).
- 27 configurable hotkeys for movement, weapons, actions, plan editing, go-codes and game speed. Additional gameplay hotkeys are suspended in the map editor.
- Assign go-codes A-D and toggle automatic execution.
- Adjust game speed during play and watch replays at normal speed.
- Display trooper names on hover or permanently, with configurable size and spacing.
- Disable FOV preview fading in Orders & Shortcuts (on by default).
- Open & Center-Check (O): experimental automated door-opening sequence with an optional nearby buddy. Shift+O runs the same sequence solo.
- Shared in-game Rake5000 settings, including compatible Gameplay Tweaks and other installed settings providers; accessible from the replay HUD.

Detailed development history and previous releases are retained in the Git commit history.

## Local build and test

Install Zig 0.16.0 and put it on PATH (or pass the exact executable as `-Zig`). In PowerShell:

```powershell
.\build.ps1 -RunTests
```

This compiles `build/Rake5000QOLBase.dll` and runs the existing Windows regression fixtures locally. Supply `-GameFolder` and `-Symtest` together if a local SDK validator is available. The release installer also checks the installed EXE/PDB hash pair against the supported 1.15 identity before deploying.

## Packaging and publishing

The complete package is to be staged from the repository's `package/` folder (mod-specific assets, Workshop metadata and the marker file), plus the locally built DLL at `native/Rake5000QOLBase.dll`. Never copy vanilla game XML, proprietary game binaries/PDBs, or a compiled DLL into source control. Retire only QOL's known legacy `gui/waypoints.xml`, backing it up outside the mod tree. Keep the Workshop identity, native filename, configuration identities and unrelated mods unchanged.

GitHub is source control and the public source-code reference; routine builds, tests, packaging and deployment execute locally, not through Actions. Reuse the established exact-build evidence for version-only releases; when new native contracts or game builds require investigation, collect targeted evidence locally. Smoke-test the actual final deployed DLL before Workshop publication. See [regression requirements](REGRESSION_REQUIREMENTS.md) and [baseline reconciliation](PORT_BASELINE_RECONCILIATION.md).

## License

Rake5000 source, tests and build scripts use PolyForm Noncommercial 1.0.0. The bundled DK2 Modloader SDK header retains its MIT license.

### Local build-and-deploy installer

For maintainer development in the unified local-first workspace, use `"Update DK2 Mods.cmd" -Module QOLBase`. The standalone installer below is a fallback for independent source checkouts, not the routine maintainer workflow.

Run `Install QOL Tweaks.cmd` from the repository root, or `powershell -NoProfile -ExecutionPolicy Bypass -File .\deploy-local.ps1`. The installer compiles and runs the existing regression suite locally using Zig 0.16.0, identifies the exact supported game build, stages the complete source package, retains a verified backup and installs the DLL and package assets together. It does not invoke GitHub Actions. Optional `-GameFolder`, `-Zig` and `-Symtest` parameters select explicit local paths. The executable and PDB are only read for identification; `-Symtest` is optional and its use is recorded in the deployment receipt. If Zig is unavailable, the installer may acquire the pinned tool via Python/pip into the ignored `build/` directory, without changing global tools.

The repository's `package/` contains the complete mod-specific non-generated payload supplied by the maintainer, including the Workshop artwork, textures, marker and metadata. No `gui/waypoints.xml` or prebuilt module is included. Backups and deployment receipts are under `%LOCALAPPDATA%\KillHouseGames\DoorKickers2\qol-deployments`, outside the uploaded mod directory. A receipt records the Git revision, source dirty status, game and DLL hashes, and local test status. Review the Workshop changelog and smoke-test before manually publishing. Routine Git pushes should include only source, assets and instructions; do not upload DLLs or launch Actions.
