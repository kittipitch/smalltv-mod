#!/usr/bin/env python3
"""Lux brightness layer (kitt42): pure curve + hysteresis in src/LuxBrightness.h (values equal the home cron script
smalltv_brightness.py), the setting round-trips, the web UI loads/saves the box, and the resolver puts the layer
after night mode and before the manual level. Run from the repo root."""
import re
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
cpp = r'''
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cmath>
#include "LuxBrightness.h"
int main() {
  // Curve = the cron script: 20 + 80 * clamp(log10(lux+1)/log10(101)), rounded.
  assert(luxCurvePct(0.0f) == 20);
  assert(luxCurvePct(-5.0f) == 20);      // negative lux never goes below the floor
  assert(luxCurvePct(100.0f) == 100);
  assert(luxCurvePct(5000.0f) == 100);   // saturates
  assert(luxCurvePct(36.0f) == 83);      // the 2026-09-01 reading from the script's comment
  // Proportional to the owner's slider, never above it, never 0 (0 = off).
  assert(luxBrightness(27, 100.0f) == 27);
  assert(luxBrightness(27, 0.0f) == 5);  // 27 * 20 / 100 = 5.4
  assert(luxBrightness(1, 0.0f) == 1);   // max(1, ..)
  assert(luxBrightness(0, 100.0f) == 0); // the owner chose off: stays off
  assert(luxBrightness(100, 36.0f) == 83);
  // Hysteresis: hold within 4 points, move at 5, always move when the slider moved or nothing applied yet.
  assert(luxHold(-1, 50, false) == 50);
  assert(luxHold(50, 54, false) == 50);
  assert(luxHold(50, 55, false) == 55);
  assert(luxHold(50, 46, false) == 50);
  assert(luxHold(50, 45, false) == 45);
  assert(luxHold(50, 51, true) == 51);
}
'''
with tempfile.TemporaryDirectory() as d:
    (Path(d) / "t.cpp").write_text(cpp)
    subprocess.run(["c++", "-std=c++14", "-Wall", "-Wextra", "-Werror", f"-I{root}/src", "-o", f"{d}/t", f"{d}/t.cpp"], check=True)
    subprocess.run([f"{d}/t"], check=True)

st = (root / "src/Settings.cpp").read_text()
assert "luxBrightness = false;" in st, "no default (must be off)"
assert re.search(r'root\["luxBrightness"\]\s*= s\.luxBrightness;', st), "not exported"
assert 'root["luxBrightness"].is<bool>()' in st, "not imported"
assert re.search(r"bool\s+luxBrightness;", (root / "src/Settings.h").read_text()), "no field"
ui = (root / "src/webui.h").read_text()
assert 'id="luxBrightness"' in ui, "no checkbox"
assert "$('luxBrightness').checked" in ui and "luxBrightness:gc('luxBrightness')" in ui, "checkbox not loaded/saved"
m = (root / "src/main.cpp").read_text()
fn = m[m.index("static uint8_t appEffectiveBrightness()"):]
fn = fn[:fn.index("\n}\n")]
i_night, i_lux, i_manual = fn.index("clockNightActive()"), fn.index("g_settings.luxBrightness"), fn.rindex("return g_settings.brightness")
assert i_night < i_lux < i_manual, "resolver order must be night > lux > manual"
assert "weatherLuxFresh(" in fn, "must only apply while the pushed lux itself is fresh (own clock, not the PM-fed indoor clock)"
cc = (root / "src/features/calendar/CalendarClient.cpp").read_text()
assert "g_wxLuxOkMs = millis()" in cc and "bool weatherLuxFresh(" in cc, "lux needs its own freshness clock"
wp = (root / "src/WebPortal.cpp").read_text()
assert 'o["br"]' in wp and 'o["brSrc"]' in wp, "effective brightness must be in /api/status"
print("ok")
