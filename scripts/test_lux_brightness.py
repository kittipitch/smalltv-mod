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
  // Curve: floor + (100-floor) * clamp(log10(lux+1)/log10(ref+1)), rounded. ref = the lux that maps to 100 % (kitt45:
  // a user setting; 100 reproduces the old fixed curve and the home cron script exactly).
  assert(luxCurvePct(0.0f, 100.0f) == 20);
  assert(luxCurvePct(-5.0f, 100.0f) == 20);      // negative lux never goes below the floor
  assert(luxCurvePct(100.0f, 100.0f) == 100);
  assert(luxCurvePct(5000.0f, 100.0f) == 100);   // saturates
  assert(luxCurvePct(36.0f, 100.0f) == 83);      // the 2026-09-01 reading from the script's comment
  // ref 35 = the home sensor's real range (30 days of lux log: lamp on 30..34, max ~37; unlit daytime reads 2).
  assert(luxCurvePct(0.0f, 35.0f) == 20 && luxCurvePct(2.0f, 35.0f) == 45 && luxCurvePct(10.0f, 35.0f) == 74);
  assert(luxCurvePct(30.0f, 35.0f) == 97 && luxCurvePct(34.0f, 35.0f) == 99);
  assert(luxCurvePct(35.0f, 35.0f) == 100 && luxCurvePct(50.0f, 35.0f) == 100);
  // A lower ref reaches full earlier; a higher one later.
  assert(luxCurvePct(20.0f, 20.0f) == 100 && luxCurvePct(20.0f, 100.0f) < 100);
  assert(luxCurvePct(20.0f, 20.0f) > luxCurvePct(20.0f, 35.0f));
  // Proportional to the owner's slider, never above it, never 0 (0 = off).
  assert(luxBrightness(27, 100.0f, 100.0f) == 27);
  assert(luxBrightness(27, 0.0f, 100.0f) == 5);  // 27 * 20 / 100 = 5.4
  assert(luxBrightness(1, 0.0f, 100.0f) == 1);   // max(1, ..)
  assert(luxBrightness(0, 100.0f, 100.0f) == 0); // the owner chose off: stays off
  assert(luxBrightness(100, 36.0f, 100.0f) == 83);
  // Slider 11, ref 35: lamp on (lux 34) = 11 (the level the owner picked), unlit daytime (lux 2) = 5.
  assert(luxBrightness(11, 34.0f, 35.0f) == 11 && luxBrightness(11, 2.0f, 35.0f) == 5);
  // Smoothing (kitt45): exponential moving average of the pushed lux, one step per LUX_SMOOTH_TICK_MS. The daemon only
  // gets a new lux every 10 min (weather poll) and re-pushes it, so the window must span several of those: ~20 min,
  // close to the 25 min average the floor-lamp script uses. First sample is taken as-is (no ramp up from 0).
  assert(luxSmooth(-1.0f, 30.0f, LUX_SMOOTH_STEPS) == 30.0f);
  assert(luxSmooth(30.0f, 30.0f, LUX_SMOOTH_STEPS) == 30.0f);          // steady light stays put
  assert(LUX_SMOOTH_TICK_MS * LUX_SMOOTH_STEPS >= 900000UL && LUX_SMOOTH_TICK_MS * LUX_SMOOTH_STEPS <= 1800000UL);  // 15..30 min
  const int hold = 600000 / LUX_SMOOTH_TICK_MS;                        // ticks in one 10-min held sample
  float e = 30.0f;                                                     // lamp on, one 10-min sample reads a cloud (lux 5)
  for (int i = 0; i < hold; i++) e = luxSmooth(e, 5.0f, LUX_SMOOTH_STEPS);
  assert(e > 18.0f && e < 24.0f);                                      // the average barely moves...
  assert(luxCurvePct(30.0f, 35.0f) - luxCurvePct(e, 35.0f) < 12);      // ...and the screen dips < 12 points of the slider
  for (int i = 0; i < hold; i++) e = luxSmooth(e, 30.0f, LUX_SMOOTH_STEPS);
  assert(e > 24.0f && e < 30.0f);                                      // next sample: back up, no jump either way
  // A real change still arrives: lamp switched on (2 -> 30). After 10 min the screen is already past 75 % of the
  // slider (the log curve), after 20 min past 85 %, and it never overshoots.
  e = 2.0f;
  for (int i = 0; i < hold; i++) e = luxSmooth(e, 30.0f, LUX_SMOOTH_STEPS);
  assert(luxCurvePct(e, 35.0f) >= 75);
  for (int i = 0; i < hold; i++) e = luxSmooth(e, 30.0f, LUX_SMOOTH_STEPS);
  assert(luxCurvePct(e, 35.0f) >= 85 && e <= 30.0f);
  // Hold scales with the slider (kitt45): ~slider/20 points, 1..5. A fixed 5 froze the output at low sliders
  // (slider 14 spans only 3..14, so a bright room never moved it off 11).
  assert(luxHyst(100) == 5 && luxHyst(90) == 5 && luxHyst(50) == 3 && luxHyst(30) == 2);
  assert(luxHyst(14) == 1 && luxHyst(1) == 1 && luxHyst(0) == 1);
  // Hysteresis: hold within hyst-1 points, move at hyst, always move when the slider moved or nothing applied yet.
  assert(luxHold(-1, 50, false, 5) == 50);
  assert(luxHold(50, 54, false, 5) == 50);   // slider 100 behaves exactly as before
  assert(luxHold(50, 55, false, 5) == 55);
  assert(luxHold(50, 46, false, 5) == 50);
  assert(luxHold(50, 45, false, 5) == 45);
  assert(luxHold(50, 51, true, 5) == 51);
  // The reported case: slider 14, applied 11. Bright room (target 14) must now move it; same value holds.
  assert(luxBrightness(14, 100.0f, 100.0f) == 14 && luxBrightness(14, 30.0f, 100.0f) == 11 && luxBrightness(14, 0.0f, 100.0f) == 3);
  assert(luxHold(11, luxBrightness(14, 100.0f, 100.0f), false, luxHyst(14)) == 14);
  assert(luxHold(11, luxBrightness(14, 10.0f, 100.0f), false, luxHyst(14)) == 9);
  assert(luxHold(11, 11, false, luxHyst(14)) == 11);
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
# kitt45: the "full brightness at" constant is a user setting (slider), not a compiled-in number.
assert re.search(r"uint16_t\s+luxRef;", (root / "src/Settings.h").read_text()), "no luxRef field"
assert re.search(r"luxRef\s*=\s*LUX_BR_REF_DEFAULT;", st), "luxRef default must be LUX_BR_REF_DEFAULT"
assert re.search(r'root\["luxRef"\]\s*=\s*s\.luxRef;', st), "luxRef not exported"
assert re.search(r'root\["luxRef"\]\.is<int>\(\).*constrain\(', st), "luxRef not imported with constrain"
ui = (root / "src/webui.h").read_text()
assert 'id="luxBrightness"' in ui, "no checkbox"
assert re.search(r'<input id="luxRef" type="range"', ui), "no luxRef slider"
assert "sv('luxRef'" in ui and re.search(r"luxRef:\s*parseInt\(gv\('luxRef'\)\)", ui), "luxRef slider not loaded/saved"
assert "$('luxBrightness').checked" in ui and "luxBrightness:gc('luxBrightness')" in ui, "checkbox not loaded/saved"
m = (root / "src/main.cpp").read_text()
fn = m[m.index("static uint8_t appEffectiveBrightness()"):]
fn = fn[:fn.index("\n}\n")]
i_night, i_lux, i_manual = fn.index("clockNightActive()"), fn.index("g_settings.luxBrightness"), fn.rindex("return g_settings.brightness")
assert i_night < i_lux < i_manual, "resolver order must be night > lux > manual"
assert "weatherLuxFresh(" in fn, "must only apply while the pushed lux itself is fresh (own clock, not the PM-fed indoor clock)"
cc = (root / "src/features/calendar/CalendarClient.cpp").read_text()
assert "g_wxLuxOkMs = millis()" in cc and "bool weatherLuxFresh(" in cc, "lux needs its own freshness clock"
assert "luxSmooth(s_ema, " in m and "lux = s_ema;" in m, "resolver must feed the smoothed lux to the curve"
assert "s_ema = -1.0f;" in m, "smoothing must restart when the feeder drops (stale lux)"
assert "luxBrightness(g_settings.brightness, lux, (float)g_settings.luxRef)" in m and "g_settings.luxRef != s_ref" in m, "resolver must pass the user's ref and recompute when it moves"
assert "luxHold(s_prev, s_target, s_slider != g_settings.brightness, luxHyst(g_settings.brightness))" in m, "resolver must pass the slider-scaled hold"
wp = (root / "src/WebPortal.cpp").read_text()
assert 'o["br"]' in wp and 'o["brSrc"]' in wp, "effective brightness must be in /api/status"
print("ok")
