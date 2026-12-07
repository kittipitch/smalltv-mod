#!/usr/bin/env python3
"""z.ai weekly card (kitt43). z.ai now reports a weekly cap besides the 5h window and the monthly MCP quota; the daemon
sends it as pctWk/rWk. With it the page is the Copilot/Antigravity split: 5h whole card on top, Week | MCP halves below.
Without it (older daemon, or a plan with no weekly cap) the original two whole cards. Static check of the sources.
Run from the repo root."""
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
data = (root / "src/features/calendar/CalendarData.h").read_text()
z = data[data.index("struct ZaiData"):]
z = z[:z.index("};")]
assert re.search(r"int\s+pctWk;", z) and re.search(r"bool\s+hasPctWk;", z), "ZaiData needs pctWk/hasPctWk"
assert re.search(r"int\s+rWk;", z) and re.search(r"bool\s+hasRWk;", z), "ZaiData needs rWk/hasRWk"

cc = (root / "src/features/calendar/CalendarClient.cpp").read_text()
filt = cc[cc.index("static void zaiFilter("):]
filt = filt[:filt.index("}\n")]
assert 'f["pctWk"] = true' in filt and 'f["rWk"] = true' in filt, "ArduinoJson filter must name pctWk and rWk or the keys are dropped"
ap = cc[cc.index("bool zaiApply("):]
ap = ap[:ap.index("\n}\n")]
assert 'doc["pctWk"].is<int>()' in ap and "g_zai.pctWk" in ap and "g_zai.hasRWk" in ap, "zaiApply must parse pctWk/rWk"
assert re.search(r"hasPctWk\s*=\s*gotWk", ap), "an absent pctWk must clear its flag (each push is a full snapshot)"

zm = (root / "src/features/calendar/ZaiMode.cpp").read_text()
assert "static void drawZaiHalf(" in zm, "half-width card missing"
pg = zm[zm.index("static void drawZaiPage("):]
pg = pg[:pg.index("\n}\n")]
assert "z.hasPctWk" in pg, "layout must split on the weekly reading"
assert re.search(r'drawZaiHalf\(gfx,\s*8,\s*138,\s*"Week"', pg) and re.search(r'drawZaiHalf\(gfx,\s*122,\s*138,\s*"MCP"', pg), "Week | MCP halves at y=138"
assert re.search(r'drawZaiMeter\(gfx,\s*138,\s*"MCP"', pg), "fallback keeps the two whole cards"
assert "s_lastSplit" in pg and "fillRect(8, 138, 224, 82" in pg, "a layout change must blank the bottom row"
print("ok")
