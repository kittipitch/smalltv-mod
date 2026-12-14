---
name: smalltv-page-style-conventions
description: Use when laying out or styling SmallTV card pages.
category: workflow
---

# SmallTV card-page style: the owner's standing preferences

Apply these to any new or reworked card page (weather hourly, forecast, quota cards). They were stated as corrections — treat them as fixed style, not per-page judgment calls.

- **Time small, agenda-style.** Render the time at the same small size the agenda page uses; never a big textSize-3 `HH:MM` next to the icon.
- **Drop `:00`.** Hour labels are bare hour numbers, not `HH:MM`.
- **Column order: precip left, AQI right.** Chance of rain sits left-aligned; the AQI value sits right-aligned.
- **Temp hi/lo white / grey** like the 3-day forecast page (grey only when a low exists).
- **Icons honor day/night.** Use Open-Meteo's per-hour `is_day` on BOTH feed paths (daemon push and device self-fetch), the same source as the current-conditions page. Never guess from the clock. Clear sky at night shows the moon icon (owner: "at night if it's clear it's the moon icon"). Field absent → draw the sun, unchanged.
- **Check worst-case pixel widths per text size before placing columns** (size 3 vs 4 char widths × longest string vs neighbor start-x). The overlap class has bitten this fleet twice; the preflash audit will find it, but compute it first.
- **Hourly page row layout (owner 2026-10-27).** Left: hour only, size 2; row 0 reads `Next` instead of the hour. Middle: 40x40 condition icon with its word under it, centred midway between the left column's rightmost ink and the right column's leftmost ink, one x for every row. Right: temp over rain %. Owner rejected the icon-left version ("just switch left/middle column"), then asked to switch back to middle; keep the gap-centred middle unless the owner says otherwise. The column-order bullet above is for the 3-day page; hourly follows this bullet.
- When a sibling page already implements a look (3-day forecast), copy its slots instead of inventing new ones.
- **Status / alarm rows (owner-approved v4, 2026-10-27).** No fill, no status dot. DOWN = 2 px red frame + red down triangle; UP = quiet 1 px grey frame + green up triangle (healthy must not steal attention); pending/paused = word + 1 px dark frame. Colour never carries DOWN alone: triangle direction and frame weight do.
- **Stale data never reads as all-up.** Past the staleness threshold every row reads `No data` with the age right-aligned; a target last seen DOWN reads `Was down` with a thin red frame, so an outage stays visible when the feed dies.
- **Desk-distance text.** Size 1 (6x8 cell) is about 4.6 arcmin tall at 60 cm. Owner 2026-10-27: nothing smaller than the agenda page's text (size 2) on new pages; if it does not fit, change the layout (the Status page went from 2x2 tiles to rows for this).
- **Word width = `6*size*n - size`.** Check it against the slot's inner width before use. `PAUSED` at size 3 is 105 px and overflows a 92 px inner width: use short words (`WAIT`, `DOWN`, `UP`).
- **Long names.** Show the target's own name (no aliases, no uppercasing); when it does not fit, keep the END: `..` + the tail. Never truncate to a prefix: two sites sharing a host prefix look identical.
- **One AQI ladder everywhere.** Current, 3-day and hourly pages use the same six `C_AQI_*` constants with cut-offs 50/100/150/200/300. Diff the ladder across pages with whitespace normalised before claiming a match; checking pixels too (AQI 54 and 71 both gold). Rain is `C_SKY`; the condition word matches the 3-day page's grey lows.
- **Daemon computes, device draws (owner 2026-11-01: "so the daemon do calculation").** Any per-pixel or per-poster arithmetic (colour sampling, contrast search, hue maps) runs on the daemon, which sends a ready value in the frame. The firmware only reads bytes and draws; it has no framebuffer to sample. Daemon and firmware ship together when the byte layout changes, because old firmware misreads new bytes.
- **Text colour must read over every background it crosses.** Before choosing one colour, check the geometry: a title that runs past the picture onto the dark card needs a colour that reads on both, or the letters past the picture use a fixed fallback. A colour that changes mid-word reads as a defect; a colour matched to the poster's top band fails on busy tops, so preview real posters before the owner sees it.