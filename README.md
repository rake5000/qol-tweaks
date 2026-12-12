# Rake5000 QOL Tweaks

Windows x64 native module for Door Kickers 2 114-A and 114-B (silent update), with Modloader 2.0.2 (API v3). Additional order and plan-editing hotkeys, go-code controls, replay speed, trooper names, game speed controls and shared settings.

## Version 0.3.30-dev

Default Interaction (X) plays the existing native PlayGUIClicked sound once when a validated addition or removal request is submitted, including removal with a retained go-code. Rejected requests stay silent. The maintainer confirmed the native idle-preview implementation in 0.3.29-dev works in game. Sound and local regression validation of this candidate remain pending. Other hotkeys are unchanged.

## Version 0.3.29-dev

Replaces Default Interaction's wheel-based dispatch and custom kick exception with the verified 114-B standalone native idle-preview request. X consumes a one-shot request at the existing GameInput::Update post boundary, uses the current native hover and committed main-path/body anchor, and submits the native preview untouched (no wheel, equipment substitution, path edit or unpause). Committed matching actions toggle off via OnDelete or OnChangeAction with go-code retention. Unrelated or legacy mismatched orders and existing code-only markers are conservatively left untouched. Scope/identity changes cancel the request. Temporary DIAG-X logging distinguishes requests from acknowledgments. Based on static EXE/PDB analysis; local build and runtime validation pending, including body and mid-path hover, custom kick replication and GT NPC Control.

## Version 0.3.28-dev

Fixes the observed custom locked-door kick mismatch: the native resolver returns action 28 / equipment 16 while its available wheel button uses action 28 / equipment 0. Exact button matches retain priority on each page; only this observed pair is accepted as an equivalent for adding or removing the action. Target and ownership guards and go-code preservation remain unchanged. No special handling of era's wheel and no generic equipment wildcard. Runtime log on 0.3.27-dev also confirmed successful ordinary interaction addition/removal with era's merged wheel. Local build and custom kick toggle verification pending.

## Version 0.3.27-dev

Adds bounded diagnostics of the available native wheel action/equipment pairs when Default Interaction (X) cannot match the default resolver result. A 0.3.25-dev runtime log showed repeated action 28 / equipment 16 results with no matching available button. No dispatch or matching rules changed; retains the 0.3.26-dev toggle implementation. Local build and reproduction pending.

## Version 0.3.26-dev

Default Interaction (X) now toggles an existing matching planned action off using the same native deletion path as Sprint (G). Matches action, target and equipment; retains attached go-codes, distinguishes the potential preview from a committed order and uses the committed waypoint's target for removal only when the wheel lacks its indirect target. Different actions continue through the existing native add route when a valid wheel offer is present. 114-B only. The maintainer confirmed 0.3.25-dev adds interactions in game; removal behavior and this build remain to be tested.

## Version 0.3.25-dev

Reworks Default Interaction (X) to behave like the other cursor hotkeys: hover a trooper or path point, then press X without holding the mouse button. Use the existing staged native wheel, resolve the default for its target and snapped waypoint position, and invoke only the available button matching both the action and equipment. Remove the unsuccessful direct drag-preview request and its pending state. X outside locally controlled hovered humans or a target wheel stays native. On a controlled path with no default the shortcut may open and close a wheel without placing an order. Temporary DIAG-X dispatch logging retained. 114-B only; local build and in-game validation pending.

## Version 0.3.24-dev

Diagnostic candidate for the reported inert Default Interaction hotkey. Logs the startup binding checks and each fresh X/default-interaction press, native preview rejection reason, cancellation, input callback scope and native request entry/return. No native guard relaxed and no planned behavior changes. Remove temporary DIAG-X logging after runtime diagnosis. Local build and validation pending.

## Version 0.3.23-dev

Adds configurable Default Interaction (X) under Actions for DK2 114-B. While actively drawing a path, submit the game's live offered interaction through its native waypoint-creation request. No wheel, XML override or custom target resolver. X remains native outside a valid drag offer, including sniper target cycling. Existing custom bindings take priority. Native guard failure disables only the new shortcut. Windows build and in-game validation pending, particularly same-frame drag movement/release and NPC Control compatibility.

## Version 0.3.22

Fixes the brief step and turn during solo and paired Open & Center-Check (O) on DK2 114-B. The opener holds position and facing until the retreat pie takes over. Paired sequences still wait for their completion barrier. Both modes were verified in-game on 114-B. Temporary retreat tracing has been removed. The bounded fallback and its warning remain available.

## Version 0.3.20-dev

Experimental 114-B-only fix for issue #1. The 0.3.19-dev live trace confirms native standing releases at t=1969 before Open is disabled, then the untriggered relocated barrier rewinds retreat position/index at t=1994. For the exact successfully reanchored paired O barrier and opening action only, hold the native standing result at the verified movement/collision call sites and preserve waypoint orientation during the command-drained handoff. No action flags, go-code groups, route points or sync results are changed. The hold expires after 120 game milliseconds if the native handoff does not resolve; the existing anchor correction remains as fallback. 114-A and older builds unchanged. Diagnostics retained. Verify barrier consumption, retreat pie execution, facing and normal/solo O before promotion. Windows build and in-game validation pending.

## Version 0.3.19-dev

Diagnostic-only candidate for issue #1. The 114-B native report confirms that Disable clears or queues removal of the standing bit, DoAction asserts it for non-look actions, and movement runs before the action-list cleanup. The remaining runtime transition is not yet established. Retain the 0.3.18-dev anchor correction and action order unchanged. Record the current and following action flags, trigger/start bytes, movement flags, body state, command-queue indices and on-action byte, with a pre-transition sample and four subsequent distinct server ticks. Unchanged animation frames no longer exhaust the trace budget. No new hooks or writes. Windows build and in-game validation pending.

## Version 0.3.18-dev

Candidate fix for issue #1 based on the 0.3.17-dev runtime trace: when the native completion barrier disappears, the opener rewinds from path index 2 to 1 and teleports 35.4 cm to his pre-Open position. Both server and client agree. Native 114-A/B disassembly confirms that TryToSyncAfterWaypoint snapshots the actor's position in the barrier's entity transform and action origin. When moving the barrier after Open, also reanchor both to the matching authoritative opening path point using the verified native transform routine, preserving orientation, scale, group and existing action ordering/index. The temporary trace remains for verification. Legacy builds and solo O unchanged. Windows build and in-game validation pending.

## Version 0.3.17-dev

Temporary read-only diagnostics for the O opener's reported position snap during retreat ([issue #1](https://github.com/rake5000/dk2-backlog/issues/1)). Restore the 0.3.15 completion-barrier ordering because 0.3.16-dev did not resolve the reported glitch. Log the generated opening/retreat path, native query position and vectors, authoritative server and client positions and facing, current route index, and head action in the existing frame callback. Trace only the latest O opener on a verified 114 profile, bounded to 90 seconds or 600 changed samples. No new native hooks or gameplay behavior changes versus 0.3.15. Windows build and in-game capture pending.

## Version 0.3.15

- Removed the automatic Wait for clear waypoint from Open & Center-Check (O).
- "Pie on right-drag by default" is now disabled by default. Existing preferences are preserved.
- Full brightness while drawing pie is in Orders & Shortcuts as of 0.3.35. Migrates the prior Gameplay Tweaks preference if no QOL preference exists. Older Gameplay Tweaks versions retain ownership when installed together; update both modules to complete the transfer.

The maintainer confirmed the development candidate works in-game and requested promotion to main. Tested development head: `b5890e4c6a1b032062b5cbf7fa1bcbdd7d5a7373`. The stable release changes only the manifest version, release notes and documentation. The final binary hash and local regression results have not been independently verified here; build and smoke-test the stable artifact locally before manual Workshop publication.

## Version 0.3.13

Adds a configurable Crouch / Stand hotkey (default Shift+G) under Movement immediately after Sprint and retains the 0.3.11 door-wheel compatibility fixes and the 0.3.8 NPC hotkey fixes. Existing custom bindings take priority over the new default. If the matching game symbols cannot resolve the crouch action, only that shortcut is disabled. Routine success logging and diagnostic-only bookkeeping are suppressed in normal builds; actionable warnings and startup readiness messages are retained. Detailed diagnostics remain opt-in with `R5K_QOL_DIAGNOSTICS`.

The maintainer confirmed 0.3.13-dev works in-game (source branch head `8b65835e5db69d8ea839da286fbde50fa4b8e861`; the exact deployed DLL hash was not independently verified). Release preparation changes logging, the plugin version and documentation/Workshop metadata only. Build and run the existing local regression suite, then smoke-test the stable artifact before promoting to main and publishing. No GitHub Actions.

## Version 0.3.11

Fixed compatibility with era's UI Enhancements: the normal door-opening shortcut (Shift+O) and automated door-opening shortcut (O) preserve the vanilla target lookup and recover the target from the verified current native potential waypoint when the modified wheel lacks its indirect target. Existing door, ownership and normal Open availability checks remain intact. The NPC hotkey fix from 0.3.8 is retained.

The maintainer confirmed 0.3.11-dev (source `a64de6982c5ce950567e3f7ac37165599164b0ac`) works with and without era's UI Enhancements. The stable release changes only the plugin version, release notes and documentation. Build and validate the final artifact locally, then smoke-test it before publishing.

## Version 0.3.8 (previous release)

Fixed QOL hotkey compatibility with Gameplay Tweaks NPC Control. Run, Wait for Clear and go-code hotkeys accept a valid local ownership bit on controlled NPCs even when other ownership bits are retained. The exclusive ownership checks for other shortcuts, including plan deletion, are unchanged. Existing native wheel callers retain the original strict reader.

The maintainer confirmed 0.3.8-dev (source `18397d37fa2e6819fed79b926fe983276a811faa`) works in-game after local deployment. The release preserves the tested native behavior; only the plugin version, release notes and documentation change. Build, validate and deploy the stable artifact locally, then smoke-test it before publishing.

## Version 0.3.6 (previous release)

The legacy `gui/waypoints.xml` replacement has been eliminated from QOL's 1.14 implementation. The DLL invokes the original native action-menu events; no game XML override is needed. Native Alt+left-click deletes an action waypoint, Alt+right-click deletes the remaining path, and Alt with the menu open invokes the vanilla delete/close behavior. The maintainer confirmed the XML-free candidate's complete submitted regression checklist on 114-B.

The functionally identical 0.3.6-dev source `cc2e59e79850baedcf56ac21e26e23a5f97b157c` passed compilation, all regression fixtures and offline initialization/native guards for the exact 114-A/B profiles. Private validation run [47520343816](https://github.com/rake5000/dk2-symbol-checks/actions/runs/47520343816). Release native-code changes are limited to the version string. No claim is made that the final versioned DLL has already been compiled or smoke-tested.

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
