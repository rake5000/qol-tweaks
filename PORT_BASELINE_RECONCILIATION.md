# Reconciliation of the last tested 1.13 source with 114-A/B

The final 1.13 source is `c26f57987f28092bc4bf03cad33957862827769c` (0.2.58-dev, test/qol-113-center-check). The previous 1.14 port diverged at `9b8eec8afcc8b65db0b2106fb751806b47ee4ff3` (0.2.41-dev lineage), missing 18 commits from the later 1.13 branch. Reconcile all changes before marking the recovered branch as an ancestor. This is a semantic merge, not a wholesale revert or an assertion that the older game addresses work on 114.

| Later 1.13 change | Disposition in 114 |
| --- | --- |
| 200727a release preparation | Retain current 114 version and manifest identity. |
| 3644126 menu visibility, 3b6b3f6 tracing, de7b317 after native hover UI, 0d2facd foreground overlay | Restore the final foreground overlay, not intermediate workarounds or diagnostic logging. |
| 59174f0 updated 1.13 executable | Retain independently verified 114-A/B addresses and ABI profiles, including replay, hotkeys, speed, door and drag. Retain the proven late-113 name renderer profile without claiming complete 113 compatibility. |
| be5299c HUD scale/modal, 05b2d9a size 13, 89e70a8 footprint/modal, 5a7bd2a gap 0, 63aa25c waypoint pass, 7368851 restore overlay, 84fdfc6 gap 10 and cleanup | Restore the final source implementation (size 13, gap 10), integer settings and reset defaults. Intermediate experiments are superseded. Preserve existing per-feature config keys. |
| aa57529 door center-check, 0c2d098 query logging, 6da83de native default door target | Already independently implemented for 114-A/B in door_query_114.h and door_position_only.h: accept default Kick/Open only for correct target, emit explicit normal Open; keep regression fixtures. |
| ac61f1e localized names | Restore exact decorated localization lookup and UTF-8 glyph handling. |
| c26f579 hotkey log cleanup | Keep existing release log gates and restore actionable Ctrl+S failure logging. |

Review of changed paths relative to merge base: name renderer and name settings required actual behavioral recovery; module settings Button/ButtonEx and Separator fallbacks are already present; hotkey, replay, speed, door and pie changes on the old branch are native profile changes or previously recovered behavioral fixes. Existing 114-B guards, 24 hotkeys and all tests retained. No raw 113 offsets are transplanted into 114.

Evidence: private exact A/B native overlay inventory run 46979353735, job 143815729205; central exact-build validation 46900790469. Both PDBs confirm ImGuiContext Font=15248, Viewports=16424, viewport vector Data=8, ImGuiViewport Pos=4 Size=12, modal stack 112/list 8/count 16, waypoint menu 8 and Entity_Common min/max world 208/220. Foreground function bindings are checked per exact build.

The previous 0.3.2-dev fixture passed the obsolete native text pass and therefore did not exercise the actual failure (native UI obscuring labels). Replace it with a production-callback fixture that separates native GUI and foreground phases. Foreground draw list index 1 and name ##Foreground are mandatory; capture must survive the native GUI hook; the native PrintText_Immediate path may draw only the speed HUD on 114. Verify actual glyphs, coordinates, UTF-8, scale, modal/waypoint behavior and default reset. Test both profiles. Require the exact new foreground readiness marker in offline validation. In-game verification still required for actual pixel compositing and mouseover.

Future compatibility ports must identify and merge the latest confirmed behavioral baseline from ALL branches, review divergent commits and document their dispositions before changing native bindings. CI must require baseline ancestry; an ancestry merge alone does not establish semantic preservation. Keep explicit behavioral fixtures and verify the feature-specific in-game checklist, not a generic "works" or successful init.
