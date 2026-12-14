---
name: smalltv-new-carousel-page
description: Use when adding a SmallTV carousel page or mode.
category: workflow
---

# Adding a SmallTV carousel page: the integration points beyond the page itself

A new page is not done when it renders. It ships only when the carousel, the web editor, the saved configs and the standalone mode all know it exists. Check every point below — this window's hourly page missed two and the owner hit both live.

## Firmware
- `kModes`/`kModeCount` entry with a sensible default position in the carousel order (hourly went right after current-weather).
- Solo/standalone rotation parity: `activeMode()` in `src/main.cpp` — if the page is a subpage of a standalone mode (weather's hourly + forecast), the mode needs a flip loop like agenda's `g_soloPage2`, honoring each subpage's own carousel toggle, with `g_soloWx`/`g_soloWxMs` reset when leaving the mode. A subpage added without this is invisible to standalone-mode users. Carousel-only filters (`carouselHas()` in `src/main.cpp`: offline-only Status, data-presence gates) never apply to a standalone mode: a solo page always renders, even when its carousel filter would hide it.

## Web editor (`src/webui.h`)
- `CAR_MODES` row (id, label, checkbox id) + the checkbox key collected on save; `CAR_MODES` order is the canonical default order.

## Saved configs on deployed units
- Units carry a saved `carouselOrder` CSV that predates the new id. `parseCarOrder` in `webui.h` must **merge by CAR_MODES canonical position** — insert missing ids at their slot between present ids, never append to the end (appended rows render last and look lost; the owner reported exactly this).
- General rule: anywhere a saved list meets an extended defaults list, insert new entries at their canonical position, not at the end.

## Both feed paths share the data contract
- Daemon push and device self-fetch must implement identical snapshot-clear semantics: a failed/empty fetch clears the page (hour labels, card rows) — a comment claiming fail-means-clear is not code; grep the failure branches.