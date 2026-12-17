#!/usr/bin/env python3
"""Outdoor AQI source toggle (2026-12-12): the daemon pushes aqiWaqi (measured, nearest WAQI station) and
aqiOpenMeteo (model estimate) next to the old aqiNow. The pure pick rule lives in
src/features/calendar/AqiSource.h and is compiled on the host here; the rest checks the wiring (payload
ingest, the setting round-trip, the web UI select, the weather page drawing the picked value).
Run from the repo root."""
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
cal_dir = root / "src/features/calendar"

cpp = r'''
#include <cassert>
#include <cstdio>
#include <cstring>
#include "AqiSource.h"
static int pick(bool preferModel, bool hw, int w, bool ho, int o, bool hn, int n) {
  int out = -1;
  bool ok = aqiPickNow(preferModel, hw, w, ho, o, hn, n, &out);
  return ok ? out : -1;
}
int main() {
  // Default (WAQI preferred): measured value wins when present.
  assert(pick(false, true, 42, true, 77, true, 42) == 42);
  // WAQI missing: fall back to Open-Meteo, then to the old aqiNow.
  assert(pick(false, false, 0, true, 77, true, 42) == 77);
  assert(pick(false, false, 0, false, 0, true, 55) == 55);
  // Open-Meteo preferred: model value wins, falls back to WAQI, then aqiNow.
  assert(pick(true, true, 42, true, 77, true, 42) == 77);
  assert(pick(true, true, 42, false, 0, true, 42) == 42);
  assert(pick(true, false, 0, false, 0, true, 55) == 55);
  // Nothing at all: no value (the page keeps its "no parenthetical" look).
  assert(pick(false, false, 0, false, 0, false, 0) == -1);
  assert(pick(true, false, 0, false, 0, false, 0) == -1);
  // Clamped to the 0..500 AQI scale, like every other pushed AQI field.
  assert(pick(false, true, 900, false, 0, false, 0) == 500);
  assert(pick(true, false, 0, true, -3, false, 0) == 0);
  // A null out pointer must not crash; the bool still reports availability.
  assert(aqiPickNow(false, true, 1, false, 0, false, 0, nullptr));
  // Forecast/hourly AQI (2026-12-13): with WAQI selected EVERY AQI is WAQI. WAQI publishes only a daily
  // forecast, so an hour (or a day WAQI lacks) shows a dash, never the Open-Meteo number.
  int f = -1;
  // source-aware daemon (aqiWaqi key present), WAQI selected: WAQI value, or none when the key was null
  assert(aqiPickFc(false, true, 40, true, true, 157, &f) && f == 157);
  assert(!aqiPickFc(false, true, 40, true, false, 0, &f));
  // Open-Meteo selected: the model value (the old "aqi" field), no WAQI fallback
  assert(aqiPickFc(true, true, 40, true, true, 157, &f) && f == 40);
  assert(!aqiPickFc(true, false, 0, true, true, 157, &f));
  // old daemon (no aqiWaqi key): nothing to compare against, keep showing the old "aqi" either way
  assert(aqiPickFc(false, true, 40, false, false, 0, &f) && f == 40);
  assert(aqiPickFc(true, true, 40, false, false, 0, &f) && f == 40);
  assert(!aqiPickFc(false, false, 0, false, false, 0, &f));
  // clamped like every other AQI
  assert(aqiPickFc(false, false, 0, true, true, 900, &f) && f == 500);
  assert(aqiPickFc(false, true, 1, true, true, 5, nullptr));
  // "now" label (2026-12-17): the small number after "AQI N" reads "(21 now)" so it is not mistaken for a
  // second reading of the big one. Drawn 4px right of the big text (no leading space); size-2 chars are 12px;
  // used = px the big "AQI N" took (x=14 start, 226 budget). Only 3-digit + 3-digit ("AQI 150" 126px + 4 +
  // "(150 now)" 108px = 238 > 226) drops " now"; the number always wins over the word.
  char b[16];
  aqiNowLabel(b, sizeof b, 21, 108);  assert(!strcmp(b, "(21 now)"));    // "AQI 99": 108+4+96 fits
  aqiNowLabel(b, sizeof b, 21, 126);  assert(!strcmp(b, "(21 now)"));    // 126+4+96 = 226 fits exactly
  aqiNowLabel(b, sizeof b, 500, 108); assert(!strcmp(b, "(500 now)"));   // 108+4+108 = 220 fits
  aqiNowLabel(b, sizeof b, 5, 126);   assert(!strcmp(b, "(5 now)"));
  aqiNowLabel(b, sizeof b, 100, 126); assert(!strcmp(b, "(100)"));       // 126+4+108 = 238: word dropped
  aqiNowLabel(b, sizeof b, 500, 126); assert(!strcmp(b, "(500)"));
  return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    (Path(d) / "t.cpp").write_text(cpp)
    r = subprocess.run(["c++", "-std=c++14", "-Wall", "-Wextra", "-Werror", "-I", str(cal_dir),
                        "-o", f"{d}/t", f"{d}/t.cpp"], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr
    subprocess.run([f"{d}/t"], check=True)

client = (cal_dir / "CalendarClient.cpp").read_text()
data = (cal_dir / "CalendarData.h").read_text()
mode = (cal_dir / "CalendarMode.cpp").read_text()
settings = (root / "src/Settings.cpp").read_text()
settings_h = (root / "src/Settings.h").read_text()
ui = (root / "src/webui.h").read_text()

# Payload ingest: the JSON filter must name both new keys or deserializeJson drops them.
assert 'f["aqiWaqi"] = true' in client and 'f["aqiOpenMeteo"] = true' in client
assert 'doc["aqiWaqi"]' in client and 'doc["aqiOpenMeteo"]' in client
assert "hasAqiWaqi" in data and "hasAqiOpenMeteo" in data and "aqiWaqi" in data and "aqiOpenMeteo" in data

# The weather page draws the picked value, and its repaint signature follows it.
assert '#include "AqiSource.h"' in mode
assert mode.count("aqiPickNow(") >= 2, "draw site and page signature both pick"
assert "aqiNowLabel(nowBuf" in mode and "14 + aqiW + 4" in mode, "weather page draws the small number through the now-label helper"
assert "s.calendar.aqiModel" in mode or "aqiModel" in mode

# The setting round-trips like tempF (default false = WAQI), and the UI sends and loads it.
assert "aqiModel" in settings_h
assert "aqiModel = false;" in settings and 'o["aqiModel"] = aqiModel;' in settings
assert 'if (o["aqiModel"].is<bool>())' in settings
assert 'id="aqiSrc"' in ui, "the select exists"
assert "aqiModel:" in ui, "collect sends it"
assert "$('aqiSrc')" in ui, "load applies it"
print("test_aqi_source: OK")

# Forecast/hourly per-source AQI wiring (2026-12-13): the filter keeps aqiWaqi on forecast and hourly
# entries, the parser records it (key present = source-aware daemon), and the three AQI draws plus both
# page signatures go through aqiPickFc with the web-UI source.
assert 'fc["aqiWaqi"] = true' in client and 'hh["aqiWaqi"] = true' in client
assert 'day["aqiWaqi"]' in client and 'hour["aqiWaqi"]' in client
assert "srcAware" in data and "hasAqiW" in data
# helpers wrap aqiPickFc; call sites: hourly sig + 2 hourly draws, forecast sig + 1 forecast draw
assert mode.count("aqiPickFc(") == 2, mode.count("aqiPickFc(")
assert mode.count("hourAqiShown(") >= 4 and mode.count("dayAqiShown(") >= 3   # def + 3 uses / def + 2 uses
assert "aqi < 0" not in mode.split("static bool g_fcPreferModel")[1].split("hourlyPageSig")[0]
assert "g_fcPreferModel = s.calendar.aqiModel" in mode
print("ok forecast per-source AQI")
# Self-fetch (the device's own Open-Meteo path when the daemon is silent) must reset the WAQI fields on every
# forecast day and hour it rebuilds, or a WAQI unit shows a stale pushed day over fresh Open-Meteo data.
assert "f.aqiW = 0; f.hasAqiW = false; f.srcAware = false;" in client
assert "hh.aqiW = 0; hh.hasAqiW = false; hh.srcAware = false;" in client
print("ok self-fetch resets WAQI fields")

