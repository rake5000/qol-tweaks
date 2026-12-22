# QOL Tweaks development

Use dev as the integration branch and main for promoted releases. Before editing, check dev and identify related work on temporary branches. Coordinate with active work before integrating it. Preserve Rake5000 as the mod author.

Before calling a change ready for routine use, integrate it into dev and verify the exact integrated commit with the local Windows build and existing regressions. Report changes that still live on test branches as pending integration. Select dev explicitly for routine QOL installs and select temporary refs explicitly for experiments.

Use the DK2 workspace's local QOL updater with -Module QOLBase -Ref refs/heads/dev. Add -Fetch for the remote dev branch. Review workflow triggers before pushing. Routine builds and deployments run locally. The user restarts and tests the game.

Ship new diagnostic code behind an in-game setting that defaults to off. Resetting settings must also turn diagnostics off. Run diagnostic logging and diagnostic-only work only when the player enables the setting. Register QOL diagnostic checkboxes with the Diagnostics tab.
