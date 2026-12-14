---
name: smalltv-firmware-daemon-release
description: Use when tagging a SmallTV firmware or daemon release.
category: deployment
---

# SmallTV firmware + daemon release: ship both halves, verify on the unit

A firmware-daemon wire-contract change ships as one tag on both public repos. "Released" means the live unit and the host both show the new tag, not only that CI is green.

- Tag both repos at the same version. Firmware CI must finish green with three assets; create the daemon Release by hand with `gh release create` if CI does not.
- Old daemon + new firmware: the unit shows "waiting" for up to an hour. Re-push at once or reset that unit's per-unit daemon state (back up the state file first). Do not just wait it out and report success.
- Before deleting or replacing any settings export, diff the exports to files and read them.
- Check a remote daemon's flags by content (scp a PowerShell script, run it with `-File`, delete it) before assuming a setting. Movies off means no restart is needed.
- Windows probes for Copilot and Antigravity fail over ssh (Credential Manager is not readable there). Confirm from the desktop daemon log and record the ssh gap; do not call the probe a pass or a regression.
- Leak-scan release notes for IPs, `.local` names, unit ids and MACs before publishing to a public repo.
- Push hub docs with the owner's gh account per `gh-account-switch-push`.

Open gap: daemon should re-push when a unit has no valid movie frame (tracked in `journal/04-pending.md`).
