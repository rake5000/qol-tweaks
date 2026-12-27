# Compatibility and behavioral regression requirements

The intended behavior is the last confirmed working behavior, not the native default selected by a new game build. Compatibility ports must preserve settings, hotkeys and action semantics unless an intentional change is approved.

QOL Tweaks 0.4.19-dev targets DK2 1.15. The older compatibility sections below record historical validation and behavior requirements.

## Solo Open & center-check

Shift+O replaces the former Open Door Only action. Both shortcuts use the same opener sequence. Shift+O must preserve nearby troopers' orders and omit buddy synchronization even when an eligible buddy is close. Verify both shortcuts at a trooper and at a path point, with an eligible buddy nearby. The former action's saved binding carries over to the solo action.

## Historical DK2 1.14 / Modloader 2.0.2 baseline

- Core: 0.2.43-dev, commit `18fb83b4a16ae8115a37713669912b85c172491f`, private validation run 46747616656.
- Automated opening: 0.2.44-dev, commit `76c1105977bbf5f35be2d1fa2bd84019c48ab5d7`, private validation run 46753626794.
- Cleanup: 0.2.45-dev, commit `1603de481d0c4fdec8a6fde09213659ca1ffbaaf`, private validation run 46755449507. The maintainer confirmed paired opening and execution, Shift+O, trooper labels and absence of excessive diagnostic logging.
- All entries below were reported PASS by the maintainer on December 1, 2026, across those two builds. These are in-game results, not claims that offline initialization proves gameplay.

| Requirement | Test method |
| --- | --- |
| Modloader settings and hotkey customization work | In-game |
| Waypoint and order hotkeys work | In-game |
| Go-code assignment and autoexecution work | In-game |
| C, Shift+C and Alt+C clear the intended orders | In-game |
| Shift+O opens normally | In-game, repeated on 0.2.44-dev |
| Speed Changer includes native slow motion | In-game; native speed fixtures |
| Normal-speed replays work | In-game; replay fixture |
| Trooper name labels work | In-game |
| Pie on right-drag works | In-game; bridge fixture |
| Settings persist after restarting DK2 | In-game; settings fixture |
| O works even if the native default is Kick | In-game; query fixture |
| Solo O opens normally and retreats | In-game |
| Paired O opens normally and center-checks | In-game |
| Paired go-code synchronization works during execution | In-game |
| Insufficient space preserves existing orders | In-game |
| Locked door generates no sequence | In-game |
| Shift+O remains normal opening after the O port | In-game |

## Door-specific invariants

- Target detection is separate from action selection. The native default may be Kick (20) for a valid unlocked door. Do not reject this solely because Open (21) was not the default.
- Dispatch must verify the intended closed, unlocked door and availability of normal Open. The query must match the intended target and yield finite geometry.
- The plan builder must explicitly emit normal Open, never the default Kick. Preserve existing settings, geometry, retreat, buddy staging, go-code and completion-sync behavior.
- Validate a complete replacement route before clearing existing orders. Failed candidate search must leave orders intact. A failed buddy route must preserve the buddy's existing plan.
- Keep Shift+O independent of the experimental sequence. Binding/layout rejection must not disable unrelated core hotkeys.
- Test both native default actions, no target, incorrect target, unrelated actions and invalid output in `modloader_ports/test_door_query_114.c`.

## Port and release gate

1. Read these requirements and the existing implementation before modifying native compatibility bindings.
2. Check exact executable identity, native call sites, register/argument contracts, structure offsets, enum values and continuation addresses. Do not infer a fixed relocation delta.
3. Build and run existing regression fixtures; extend them for each discovered regression. Verify the exact source revision and binary hash.
4. Require the core ready marker and the separate experimental door ready marker in private offline validation for supported 1.14 builds.
5. In-game verification is required for gameplay claims. A prior working baseline stays available until the candidate passes.
6. Disable temporary diagnostic traces for release; retain actionable failure and initialization logs.
7. Do not claim compatibility with other game builds merely because their version is accepted in a manifest. The archived 1.13 executable did not initialize with the 0.2.43-dev baseline.

Add newly discovered behavioral invariants and regression coverage here when fixing bugs.

## 114-B silent update

Both executables report version 114. Select the profile using the exact native symbol tuple and mapped PE identity. Preserve 114-A and earlier code paths; do not infer a relocation delta. B uses R11D/R10B in the captured right-drag decision and a 33-byte guarded overwrite; A uses ESI/R11B and 34 bytes. B restores the per-step Net_PollMessages gate and RCX=RDI timestep multiplier contract. Keep both assembly fixtures. Require independently verified EXE and PDB identities, committed guard bytes, relative destinations, regression tests and offline initialization before packaging. In-game verification must repeat the existing baseline matrix on B.

### 114-B maintainer confirmation

On December 2, 2026 the maintainer reported that 0.3.1-dev works in-game after installation and manifest recovery. Source `a116e585fe4f89e9df470474235db4895651ef0a`, private validation `a3f6c183d8fd739d5494f7697c8f3df7db638a4b`, run `46906252576`. This is a general confirmation, not a separately recorded PASS for every checklist item. Release preparation is limited to version, documentation and routine diagnostic suppression. Re-run regression fixtures and exact A/B validation, and smoke-test the final binary before publishing. Retain all initialization and failure markers.

## Trooper name mouseover release gate

Regression reported on 114-B / 0.3.1. Do not equate loader initialization or a general label check with mouseover coverage. Prior fixes: 365820800615c4dd90a9c4b7cb617784af72d97a (hover), 89732fbdde065da00a0a6d107013265d84380602 (waypoint UI), 354766fe411a1ff30387c8cf661484749836290b (draw-time camera projection).

Required executable production-callback fixture: selected names stay visible during mouseover; body/path/waypoint hover can add a friendly name without hiding the selected name; broad menu flags and waypoint wheel do not suppress labels; always-show and hover settings remain independent; enemy/dead/non-controllable humans never get friendly labels; actual pause menus suppress labels and resuming restores them. Test both 114 profiles. In-game reproduce selected, hover-only and always-show modes, body/path/waypoint mouseover, mouse leaving the target, actual pause/resume, camera movement, and replay if applicable. These are individually required, not implied by general confirmation. No production promotion until the reported symptom is fixed and its test passes.

Investigation superseded: the native text-pass diagnostic candidate was unnecessary once the omitted 0.2.58-dev branch was found. The 0.3.3-dev candidate restores the exact foreground-rendering algorithm and all associated final fixes. See [baseline reconciliation](PORT_BASELINE_RECONCILIATION.md).

Release-blocking name contract: 114-A/B names are rendered by the ImGui foreground frame callback only; native GUI may not draw or consume the label captures. Actual hover overlay, localized names, footprint, modal filtering, integer defaults and HUD scaling are covered by the production callback fixture. Require the foreground-ready marker. Do not promote until actual in-game mouseover is confirmed for the recovered candidate.

### Recovered foreground renderer: maintainer confirmation

The maintainer reported that 0.3.3-dev works following the specific mouseover regression repair. Tested source `1d23c3b2d2157c169335e7ff5b5832c614845512`, validation `81ac64244e82eaaa22cf6e9d55b4a6122f1f1811`, successful run [46980572706](https://github.com/rake5000/dk2-symbol-checks/actions/runs/46980572706). The production callback fixture, all other regression fixtures, native guards and offline initialization passed for 114-A/B. This is confirmation of the reported mouseover repair, not a separately recorded PASS for every manual subcase. The 0.3.3 release changes only the plugin version string and documentation. No functional cleanup or renderer changes are permitted as part of this release. Validate the exact release artifact with the same gate before promotion; final installed binary requires a short smoke test before Workshop publication.


## Action wheel mouse dismissal

With QOL enabled, click an empty area outside the trooper action wheel using each mouse button separately. Each click must close the wheel and release input through its normal close handler without issuing a map order. Reopen the wheel and confirm its action buttons, alternate pages, Escape and configured shortcuts still work. Open the wheel at several screen positions and confirm its normal placement relative to the click, including near the viewport edges. Keep the original wheel geometry and native input ownership; QOL must not require or add exclusive keyboard capture. Use the native wheel hit test to dismiss outside clicks.

## XML-free action wheel and native Alt behavior

Baseline: 0.3.5 release ec7ecde8bf0dff926f90797fa9145d351d609928. Compare the maintainer-supplied vanilla and packaged waypoints.xml: QOL adds 49 lines (11 OnKeyDown handlers, capture/release events, comments and spacing), with no original lines removed or changed. The capture dependency is a hypothesis for the Alt regression, not a confirmed in-game root cause. Do not copy vanilla game XML into the source repository.

- Remove the packaged gui/waypoints.xml override only after native dispatch is independent of it. Retain all other package assets and metadata.
- Preserve native Alt+left-click action waypoint deletion, Alt+right-click remaining-path deletion, and native Alt while the action menu is open, including its correct deletion scope and closure. Keep Alt+C clear-all distinct.
- Migrate G/R/T/V, C, Shift+C, Shift+1-4 and their remapped bindings from XML key injection to verified native actions. Preserve toggles, action/go-code retention, disabled actions, ownership checks and current menu pages. No unverified event enum, ABI or layout assumptions.
- Action menu visibility must not depend on QOL's exclusive input capture; keep real modal UI/replay exclusion, outside-click dismissal, Escape, and native wheel placement. Do not consume native Alt inputs to implement generic dismissal.
- Preserve all existing 0.3.5 regression requirements. Verify both exact 114 profiles offline and test the complete XML-free mod in-game, including unmodified vanilla wheel and a compatible third-party wheel mod. Do not publish until the original reported Alt regression and all migrated shortcuts pass.
- Update packaging and deployment to remove only QOL's legacy XML override safely (no modification to game files or another mod's package); verify complete package provenance and rollback.

Focused native evidence: https://github.com/rake5000/dk2-symbol-checks/actions/runs/47518873033 and https://github.com/rake5000/dk2-symbol-checks/actions/runs/47528449747.


### 0.3.6-dev maintainer acceptance (2026-12-05)

- Source: `cc2e59e79850baedcf56ac21e26e23a5f97b157c`; validation: `5aa1117f61e9988c33ca805bda631513f98ccb66`; successful run [47520343816](https://github.com/rake5000/dk2-symbol-checks/actions/runs/47520343816). All compiled fixtures, exact A/B guards and offline initialization passed. The DLL is deployed without QOL's waypoints.xml.
- 114-B in-game: the maintainer confirmed Alt+left-click deletes a waypoint and Alt+right-click deletes the remaining path, with and without QOL enabled. Alt with an open action menu deletes and closes it. The initial remaining-path concern was a mistaken mouse-button expectation, not a bug.
- The submitted checklist passed: C / Shift+C / Alt+C; G / R / T / V including existing-order toggles; Shift+1-4 assignment/removal; customized hotkeys; Escape and outside-click dismissal; grenade, suppression and door hotkeys; pie on right-drag; trooper names on mouseover.
- A separate third-party action-menu XML compatibility test was not reported. Removing QOL's override eliminates the file replacement conflict, not a guarantee of compatibility with arbitrary third-party UI modifications.
- 0.3.6 release: no functional C changes beyond the manifest version. Retain the tested source as the ancestor. Build and execute the full regression suite locally on Windows, verify the existing exact game identity, archive the previous package, and smoke-test the final binary. No new GitHub Actions run or broad symbol scan is required for this version-only release. No Workshop publication until the installed release is smoke-tested.

## NPC Control shared-ownership hotkeys (0.3.8)

- Gameplay Tweaks preserves existing owner bits when granting local NPC control. Run and go-code hotkeys (including Wait for Clear) must accept the local bit in a shared ownership mask, not require exclusive ownership. Keep the command-enabled flag and valid waypoint checks; the additional matching owner entity ID guard is limited to the shared-ownership Run/go-code reader, not the pre-existing strict reader. No change to native NPC control, faction, wheel layout, Alt input or ownership itself.
- Keep exclusive ownership for other wheel hotkeys, grenade actions and plan-deletion shortcuts until independently reviewed. Test local-only and shared masks, other-player-only masks, disabled control, mismatched entity ID, nonzero local player, Run toggles, all four code assignment/replacement/removal cases and code retention in the production XML-free fixture on both 114 profiles.
- In-game test on freed hostages, controlled civilians and HVTs, including loss of control; verify ordinary trooper actions, native Alt and existing C/Shift+C/Alt+C behavior remain unchanged. Candidate requires local compilation, exact-build initialization and in-game acceptance before promotion. No GitHub Actions or Workshop publication.

### 0.3.8-dev maintainer acceptance (2026-12-07)

- Source `18397d37fa2e6819fed79b926fe983276a811faa` restores the strict one-argument wheel reader for suppression, grenade and door callers while the XML-free Run and go-code dispatcher uses the scoped shared-ownership reader. Supersedes the 0.3.7-dev candidate which failed compilation because three existing callers still expected the original signature.
- The maintainer reported that 0.3.8-dev works following local deployment through the unified updater. This is general in-game acceptance of the reported issue, not individually recorded results for every manual subcase. No new native offsets or hooks were introduced.
- Stable 0.3.8 changes the plugin version, release notes and documentation only. Build and validate the final artifact through the unified updater, smoke-test before manual Workshop publication, and retain the prior validated rollback. No Actions run.

### 0.3.9-dev door hotkey regression investigation

The maintainer reported that both O and Shift+O stopped working after the NPC hotkey change. Comparison to 0.3.6 shows an unintended additional owner-ID equality guard in the shared action-wheel reader, including its legacy strict callers. Preserve exactly the previous strict reader acceptance criteria; scope the additional ID guard to the shared-ownership dispatch. The production fixture now checks both reader contracts, including the legacy acceptance of a resolved human ID distinct from the pool slot, while rejecting disabled or non-owned humans. This source-level regression is a hypothesis for the reported symptom, not runtime confirmation. No changes to door geometry, placement, selection, native symbols or event dispatch. Require both O and Shift+O in-game, solo and paired, normal-open rather than kick, plus NPC Run and go-code assignment/removal and original trooper shortcuts before release.

### 0.3.10-dev UI compatibility diagnostics

0.3.9-dev still reproduced the failure. The maintainer verified that disabling era's UI Enhancements restores both door shortcuts. Startup guards passed and runtime reached the door context rejection. Log the original and reopened wheel target data, validated waypoint and potential waypoint targets, entity pool/type/state checks and normal Open button discovery for both bindings. No new native calls, writes, hooks, action substitutions or door behavior changes. Compare the same door with the UI enhancement enabled and disabled; remove temporary DOOR-COMPAT logs before release.

### 0.3.11-dev native door target fallback

0.3.10-dev runtime evidence with era's UI Enhancements: wheel indirect ID was 0, current potential waypoint matched the action wheel waypoint and held target 26 with matching owner, entity 26 was a closed unlocked door, and normal Open button discovery succeeded. Both original and reopened contexts showed the same result. Preserve the vanilla indirect target lookup; if unavailable, recover only from the verified 1.14 current native potential waypoint with matching owner, using the existing validated target field. Preserve door entity/type/open/locked and normal Open availability checks and all existing dispatch behavior. No additional hooks or target searches. Remove temporary DOOR-COMPAT logs. Fixture exercises original target precedence, native fallback and rejection of missing, stale, wrong-owner and unqualified contexts for both profiles. Require O and Shift+O with era's mod on/off, no substitutions on locked/open doors, paired sequence and NPC shortcut regression check before release.

### 0.3.11-dev maintainer acceptance (2026-12-07)

- Source `a64de6982c5ce950567e3f7ac37165599164b0ac`: maintainer confirmed both door shortcuts work with era's UI Enhancements enabled and disabled. This establishes acceptance of the reported compatibility issue; separate results for every edge-case checklist item were not recorded.
- The 0.3.10-dev diagnostic confirmed the missing indirect target, not an ownership failure. Temporary diagnostic code was removed in the tested 0.3.11-dev. Retain the original strict reader contract and the scoped NPC ownership fix.
- Stable 0.3.11 changes the manifest version, Workshop notes and documentation only. Build and deploy through the unified local updater and smoke-test the stable artifact before manual Workshop publication. No GitHub Actions.

### 0.3.13-dev maintainer acceptance (2026-12-07)

- The maintainer showed Modloader reporting 0.3.13-dev and confirmed everything works in-game. The development branch head was `8b65835e5db69d8ea839da286fbde50fa4b8e861`; the exact installed binary hash and individual manual subcases were not independently recorded.
- Crouch / Stand defaults to Shift+G and is listed under Movement immediately after Sprint. Retain existing custom binding priority, isolated failure if the crouch action symbol cannot be resolved, the scoped NPC ownership behavior and the 0.3.11 door-wheel compatibility fixes.
- Release cleanup suppresses routine success messages and diagnostic-only counters in normal builds while preserving actionable warnings, guard failures and readiness markers. No gameplay, native contracts or settings changes are intended. Build and run the existing regression suite locally; smoke-test the stable artifact and check log output before promotion to main and manual Workshop publication. No new Actions run.


### 0.3.15-dev maintainer acceptance (2026-12-08)

- Source `b5890e4c6a1b032062b5cbf7fa1bcbdd7d5a7373`: maintainer confirmed the development candidate works in-game and explicitly requested promotion to main. This is general acceptance, not independent evidence of the binary hash or each individual regression case.
- O must omit the final automatic Wait for clear waypoint while preserving the original staging, D synchronization, normal opening and center-check arrival pie. Keep manual Wait for clear and Shift+O unchanged. The production fixture checks the four buddy records and breacher ordering, plus the ungated solo case.
- Pie on right-drag defaults to OFF for missing settings and both scoped/all settings resets. Preserve existing saved preferences and the opt-in feature. The settings fixture checks the new reset value and preservation during option registration.
- Stable 0.3.15 changes only manifest version, release notes and documentation. Local compilation, regression execution, final binary hash and stable smoke test remain unverified in this chat; no Workshop publication or Actions run.

## NPC action hotkeys and global plan clear (0.4.2-dev)

- Shift+G accepts the same authoritative local NPC eligibility as C/Shift+C. Existing shared Run and go-code behavior is retained. Adding sprint, reload, crouch or movement/contact mode requires a visible, enabled matching native action button (including native alternate pages). Matching existing-order toggles preserve go-codes. Unsupported actions do not submit an event; only the original hotkey-opened wheel is dismissed on rejection. Preserve the existing strict grenade, suppression and door ownership checks.
- Alt+C enumerates the same eligible characters as individual plan clearing, retains saved-plan protection, and excludes uncontrolled/shared non-NPC actors. The production fixture checks all three NPC categories and lost control. Test in-game with NPCs and ordinary troopers, unavailable or exhausted equipment, existing-order toggles, door shortcuts, manual ring menus and native Alt. Build locally; no Actions run.

## Smoke grenade shortcut (0.4.5-dev)

- Ctrl+Shift+F opens the native smoke targeting mode only for a usable GRENADE item with an enabled THROW_GRENADE wheel action and a smoke-named internal equipment ID. Verify available and depleted smoke, both wheel pages, existing flash/frag separation, stale waypoint rejection, custom key persistence and preservation of an existing Ctrl+Shift+F assignment. Verify native Shift+F and Alt+F remain unclaimed by default. No automatic throw or alternative grenade selection. Smoke equipment whose internal name does not contain `smoke` remains unclassified pending verified data.

### 0.4.5 release promotion (2026-12-15)

- The maintainer reported PASS for all five smoke hotkey checks on 0.4.5-dev (`7a39de24cdbddaa1f5e2f5d248a3914b69dc4055`): Ctrl+Shift+F smoke targeting, native Shift+F fire-mode toggle, F and Ctrl+F grenade selection, Alt+F throws-while-moving toggle, and smoke hotkey customization.
- Promotion is explicitly approved. Stable source changes only manifest version, documentation and Workshop metadata. The other changes since 0.4.0 (NPC action/plan hotkeys and Mission Intel tab) are included in the dev branch promotion; this five-item result does not independently establish their runtime validation. Final local build, regression execution, binary identity and final artifact smoke test remain unverified in this conversation. No CI or publication initiated.

## DK2 1.15 development migration (0.4.7-dev)

- Exact 115 profile: executable SHA-256 `1c9fda2b94e75838c8908f41ab955d4254af4b765e618527c7e584b7fd1180f8`, PDB SHA-256 `320f819a76dff2197c8c1c889a9c6fdd90b4cfe395e3affc5878984b0c7bcbbe`. Use the 115 evidence at research commit `78a6a0254010dd4c62761f8251c925eb8b65a8c9`. Preserve exact 114-A/B profiles and native guards; a synthetic symbol tuple is not proof of runtime compatibility.
- Preserve old regression markers. The extended fixtures cover exact profile selection and rejection, shared NPC ownership, native wheel events, Default Interaction semantics, pie capture byte guards, name overlay, replay interpolation, and the 115 timestep bridge. Run the existing suite locally; no result is asserted here.
- Speed Changer owns only the nine bytes at `3044f5..3044fd`. Preserve the seven-byte state load at `3044ea..3044f0` for Gameplay Tweaks' separate post-poll integration. Verify vanilla/disabled speed, custom speed, native slow motion, paused/mission-end transitions, replay isolation, and focus changes. No game-speed field write.
- Verify hotkeys and saved custom bindings, main-path and body Default Interaction, plan deletion and saved-plan behavior, local controlled NPC ownership, normal door opening, solo/paired O, go-code execution, pie right-drag cycling, selected and hovered names, replay speed, and shared settings after restart. Regression-check 114-B independently.

## DK2 1.15 door and FOV checks for 0.4.9-dev

- Verify the door retreat handoff guard reports ready on 115. The raw transform correction moves the paired synchronization marker to the authoritative opening point. The original owner, route, pending action, empty queue and 120-tick limit still apply.
- Run Open & center-check solo and with a buddy from a few steps away. Repeat on the opposite side. Check for sudden position jumps, a brief turn away, stalled retreat or a missed pie. Verify ordinary door opening and subsequent movement remain normal. Check the log for rejection or timeout. Repeat alongside Gameplay Tweaks.
- Verify the preview brightness ready message after the first frame. Toggle Disable FOV preview fading while drawing pie, look and strafe at short cursor distances. Check suppression retains native fading in both modes. Restart to confirm the saved setting.
- The 115 preview at 185f00 loads R14D from action +1f0 at 186661 and XMM14 from the 1.0 constant at 186025. Replace only [1867a7,1867b9), leaving the zeroing of XMM9 and the jump to 18682c intact. Preserve the native calculation for action 17 decimal and for the disabled option. The later opacity multiplier at 186c64 remains native. Reject unexpected bytes, constants and an existing patch.

### 0.4.9 release promotion

The installed 0.4.9-dev DLL matched the local build receipt for 199c5a6ec33d9155913b8b5dc3d8955c3b7d478e on DK2 1.15. The build log recorded 26 PASS lines and successful offline initialization. The runtime log confirmed the door handoff guard, Speed Changer and FOV brightness. The maintainer confirmed the in-game result. The release changes only the manifest version, documentation and Workshop metadata. The stable binary has not been built or deployed as part of this promotion.

### 0.4.11-dev Workshop description capacity

Supersedes the unpublished 0.4.10-dev preservation-only experiment. Verified research: [Workshop description length](https://github.com/rake5000/dk2-symbol-checks/blob/d2c2c9bac03e7a2fdb8596daa5695359b4c4149a/handover/115/workshop-description.md). The corrected original buffer starts at 10C050C, adjacent to another field at 10C150C. Relocate all five verified RIP-relative references (13708E, 1370BB, 135483, 136A4D, 136A68) and both capacity operands (137095, 1354A1) to one stable writable buffer of at least 8001 bytes. Keep the original NUL semantics, editing flags, allocator, manifest serializer, and Steam setter. The preflight call at 136FF4 continues to perform native validation and additionally rejects original descriptions without a NUL in their first 8001 bytes. The game reports its stock validation error, with a specific Modloader log message. Gate on the exact mapped 115 profile and all original instruction windows; acquire all affected page protections before changing any code, restore original bytes on cache-flush failure and retain referenced storage for the process lifetime. Do not patch the mobile publishing copy or any editor upload.

Run test_workshop_description locally with the existing regression suite. It checks all stock displacement targets and new operands, signed displacement bounds, instruction mismatch rejection, exact-limit multibyte and over-limit descriptions, native validation failure and empty/null values, synthetic installation, adjacent field preservation, the actual preflight relay and unchanged Steam setter. No game code or uploads in the fixture.

In-game verify the extended limit by opening an existing mod with a description over 4095 bytes, intentionally editing it, saving/publishing, then checking both the XML and Steam text. Also check 8000-byte acceptance, UTF-8 paste, shortening and clearing, switching between mods, first publication, and a pre-existing description over 8000 bytes (dialog must reject without modifying the manifest). The maintainer confirmed successful publication of an extended Team Colors Rake5000 description and subsequent shortening on 0.4.11-dev. Exact byte count, over-limit rejection and other unreported cases remain runtime-unverified. The separate mobile copy still has its stock limit and is not the Steam description source.

### 0.4.12-dev Map editor hotkey scope

Use the same resolved `g_pEditor` lifetime indicator as Tactical Orbit Camera ([native editor check](https://github.com/rake5000/rts-camera/blob/3994288cebb4b96f8f71b9c604fcd1f090d63a15/modloader_ports/rts_camera.c#L104-L106)). No new hooks or game memory writes. Preserve native editor messages and discard private queued dispatch/autoexecution messages while editing; cancel pending interaction, wheel, clear-plan and door requests at existing frame/input boundaries. Suspend the optional pie right-drag override and speed shortcuts without changing saved settings or the selected speed. Keep sampling speed key state to avoid a new key edge on editor exit. Explicit settings binding capture is unchanged. The pointer slot is read safely; a missing symbol retains the old scope and logs a warning, and an unreadable resolved slot prevents additional hotkeys from acting. Regression fixtures cover pointer transitions, unreadable/missing binding and pending-request cancellation.

Locally verify the editor's normal keyboard and mouse controls, additional QOL order and go-code shortcuts, custom bindings, speed shortcuts, pie right-drag behavior if enabled, and normal gameplay hotkey restoration after leaving the editor. Verify repeated editor entry/exit without changing settings or unexpectedly dispatching queued actions.

The maintainer confirmed five in-game PASS checks on 0.4.12-dev (`a356011c1dc3fdd36b6bfd73a5712d11a6740cc6`): native editor keyboard/mouse controls, inactive additional order/go-code hotkeys, inactive Speed Changer hotkeys, restored gameplay hotkeys, and repeated editor entry/exit. Build and regression results and separate acceptance of the optional pie right-drag and queued-action edge cases were not reported.

### 0.4.12 release promotion

Promotes the maintainer-approved 0.4.12-dev candidate (editor isolation verified in-game; extended Workshop description publication and shortening verified on the unchanged 0.4.11-dev implementation). Documentation-only follow-up `eee32a2cc95a74eac2bc3d5578ddc7b0574e0171` retains that validation. Stable changes are limited to the version, release documentation and Workshop change notes. No new build, test, deployment or CI run was initiated for promotion.


### 0.4.13-dev Workshop mission filter

Native contracts: [260c038 handover](https://github.com/rake5000/dk2-symbol-checks/blob/260c0387a629a482847235b0b34a598debc48c5c/handover/115/workshop-mission-filter.md). Preserve native search, sort, result identity, hidden holder and grid redistribution. A recorded zero-star result counts as played; missing records and random map cards remain eligible for native search. Scope predicate to the current Workshop page and live native checkbox. On default empty search/date sort, force the initial native refresh only when the checkbox was installed and enabled. Persist the checkbox preference independently of gameplay settings. Guard the verified 115 build, both interior sites and native entry points. Local fixture checks result existence, bounds, random exemption, disabled filtering and rel32 encoding. In-game: first open with default sort, mixed results including zero stars, toggling both ways, search and all sort modes, Random Workshop Map, repeated page entry/exit, other mission bundles, and persistence after restart. Check checkbox label, placement and clicks. No build, test or runtime validation yet.


### 0.4.14-dev Workshop checkbox alignment

The maintainer confirmed the filter works on 0.4.13-dev and supplied a screenshot showing the checkbox approximately 22 displayed pixels above the search/sort centerline. The XML search box width (350 GUI units) corresponds to approximately 226 displayed pixels. Remove the 32-unit vertical offset, retaining the existing horizontal placement and all filter behavior. Verify alignment in-game; no separate build or test run initiated.

The maintainer reported all eight in-game checks PASS for 0.4.14-dev (`26177e2d26df8299228d649b65763686ec83459f`) on December 17, 2026: checkbox alignment, initial default enabled, exclusion of recorded results including zero stars, immediate toggle refresh, search and all sort modes, Random Workshop Map availability, unaffected other mission bundles, and preference persistence after restart. Separate automated regression output and binary hash were not supplied. Documentation-only validation record; no new build, test, deployment or CI run initiated.

### 0.4.14 release promotion

Promotes the maintainer-approved 0.4.14-dev candidate with all eight reported in-game checks passing. Only native manifest version and release documentation/Workshop metadata change. Existing validation applies to the unchanged feature code. No new build, test, deployment, CI or Workshop publication initiated.

## Replay settings HUD

- Button is attached once per GUI load when the native replay HUD is available; its parent controls visibility. Missing GUI items may be retried, with a bounded diagnostic. Failed attachment leaves it hidden and does not disable normal Esc menu settings.
- Replay settings remain open without a native menu and close on leaving the replay or GUI reload. Normal mission settings retain the existing menu lifecycle.
- In-game: check playback and pause, normal/hover icon alignment, HUD hide/show, restart and seek, leaving/reopening replays, settings input and persistence, native playback controls, Free Camera/CRD coexistence, and normal mission Esc settings.
