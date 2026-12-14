---
name: smalltv-quota-card-source-check
description: Use when Copilot quota card % mismatches the status line.
category: ops
---

# Quota card numbers must match the provider's own status line

Before calling a quota-card fix done, compare the card's percent with the provider's status line for the same account. Read the bucket that carries the real limit, never the first bucket the API returns.

- Copilot: the premium-request bucket is `quota_snapshots.premium_interactions` (percent remaining; used = 100 - remaining). `chat` and `completions` report unlimited (remaining 100%), so reading them shows 0% used while the status line shows 39%.
- Inspect key names and numbers only. Never dump the raw response (privacy rule).
- Verify the daemon's poll output on its host, then the device screen, before any flash.
- Background and provider notes: `journal/24-copilot-quota.md`.
