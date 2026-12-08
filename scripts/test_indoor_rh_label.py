#!/usr/bin/env python3
"""Indoor page humidity reads "70% RH" (value first, unit after), placeholder "-- RH" -- the usual way to write relative humidity."""
import re, sys, pathlib
src = (pathlib.Path(__file__).resolve().parent.parent / "src/features/calendar/CalendarMode.cpp").read_text()
m = re.search(r'static void drawIndoorPage\(.*?\n}\n', src, re.S)
assert m, "drawIndoorPage not found"
pg = m.group(0)
assert 'char hum[16] = "-- RH";' in pg, "placeholder is -- RH"
assert 'snprintf(hum, sizeof(hum), "%d%% RH", h);' in pg, "value format is N% RH"
assert '"Hum' not in pg, "no \"Hum...\" string literal left on the indoor page"
print("ok")
