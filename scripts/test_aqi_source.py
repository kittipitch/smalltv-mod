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
assert "s.calendar.aqiModel" in mode or "aqiModel" in mode

# The setting round-trips like tempF (default false = WAQI), and the UI sends and loads it.
assert "aqiModel" in settings_h
assert "aqiModel = false;" in settings and 'o["aqiModel"] = aqiModel;' in settings
assert 'if (o["aqiModel"].is<bool>())' in settings
assert 'id="aqiSrc"' in ui, "the select exists"
assert "aqiModel:" in ui, "collect sends it"
assert "$('aqiSrc')" in ui, "load applies it"
print("test_aqi_source: OK")
