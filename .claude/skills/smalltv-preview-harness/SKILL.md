---
name: smalltv-preview-harness
description: Use when previewing SmallTV page PNGs with preview scripts.
category: testing
---

# SmallTV preview harness: extract definitions, stub the full API, gate on exit codes

- Extract a function's DEFINITION, not its prototype: match the signature line that ends in `{`. A `;`-terminated match is a forward declaration and silently drops the body.
- The stub must implement every `Arduino_GFX` call the page reaches. Run the compile step and read its errors; a missing `drawCircle` only shows there.
- Gate on real exit codes (`check=True`, or `echo $?`). Never gate on `| tail`.
- Add worst-case fixtures for each text-size x longest-string row, and keep every existing fixture unchanged when adding one.
- "Longest" means measured, not guessed: grep the label function in source (e.g. `wxLabel`), take the longest real string (here "Cloudy", "Storm+"), then pair it with the widest numbers (AQI 500, rain 100%, temp -99/199). Name the fixture for what it holds ("hourly-worst").
- Rebuild a page from a backup by its exact name. `sorted(glob("*.bak_*"))[-1]` picked an older snapshot and rebuilt the wrong layout; resolve the intended backup explicitly and print its name before writing.
- Icon/word centring tolerance is 2 px: the firmware centres on glyph cells, and a leading "1" leaves blank columns, so ink-centre checks must allow that slack.
- For adjacency collisions use the colour-class gap check in `png-ink-centre-bbox-midpoint`.
- Mockups must use the real 5x7 font, not a retyped table. Source: `.pio/libdeps/<env>/GFX Library for Arduino/src/font/glcdfont.h`, 256 glyphs × 5 column bytes after `font[]`. Find it with `find .pio/libdeps -name glcdfont.h` (the same file exists under every env dir, e.g. `smalltv`, `smalltv_sdpro`, `smalltv_c2`). Parse the hex bytes and assert the count is 1280 before drawing. Glob the env path inside Python, not in zsh (a glob with no match aborts the shell).
- Partial repaints need a pair check: render situation A, redraw only the changed slots/rows with situation B, compare with a fresh render of B for every A x B pair (196 for 14 situations). It caught slots that only outlined and left old pixels (25 of 196). Mutate the clear away once to prove the check fails.
- Mockups with the owner's real target names stay in the private repo (`research/status-card-design/v4/preview_status_private.py`, `check_slot_repaint.py`, run with `SMALLTV_SRC`); the public `scripts/preview_*.py` use generic names and diff only when `STATUS_DESIGN_DIR` is set.
- Old one-off before/after scripts (`preview_antigravity.py`, `preview_quota_meters.py`) pin asserts to a past change and fail on current code; that is not a regression. Page references come from `scripts/preview_pages.py` (added 2026-10-27) into the private `research/page-references/`.
