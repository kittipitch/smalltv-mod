#!/usr/bin/env python3
"""Per-source forecast AQI relies on telling a JSON null aqiWaqi (key present) from a missing one (old daemon).
This compiles a tiny program against the REAL ArduinoJson used by the firmware, runs a payload through a filter
with the same keys as weatherFilter() in CalendarClient.cpp, and asserts the exact idioms CalendarClient.cpp uses
(containsKey + is<int>) give: null -> srcAware true / hasAqiW false; value -> both true; missing -> srcAware false.
Run from the repo root (needs .pio/libdeps from one earlier `pio run`)."""
import glob
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
libs = sorted(glob.glob(str(root / ".pio/libdeps/*/ArduinoJson/src")))
assert libs, "ArduinoJson not found under .pio/libdeps: run `pio run -e smalltv` once"
client = (root / "src/features/calendar/CalendarClient.cpp").read_text()
# the program uses the same key list as the real filter: fail if the real filter stops naming the key
assert 'fc["aqiWaqi"] = true' in client and 'hh["aqiWaqi"] = true' in client
assert 'hour.containsKey("aqiWaqi")' in client and 'day.containsKey("aqiWaqi")' in client

cpp = r'''
#include <ArduinoJson.h>
#include <cassert>
static void run(const char *body, bool wantDayAware0, bool wantDayHas0, bool wantDayAware1, bool wantDayHas1,
                bool wantHourAware, bool wantHourHas) {
  JsonDocument filter;
  JsonObject fc = filter["forecast"].add<JsonObject>();
  fc["day"] = true; fc["aqi"] = true; fc["aqiWaqi"] = true;
  JsonObject hh = filter["hourly"].add<JsonObject>();
  hh["time"] = true; hh["aqi"] = true; hh["aqiWaqi"] = true;
  JsonDocument doc;
  assert(!deserializeJson(doc, body, DeserializationOption::Filter(filter)));
  JsonArrayConst days = doc["forecast"].as<JsonArrayConst>();
  JsonObjectConst d0 = days[0], d1 = days[1];
  assert(d0.containsKey("aqiWaqi") == wantDayAware0 && d0["aqiWaqi"].is<int>() == wantDayHas0);
  assert(d1.containsKey("aqiWaqi") == wantDayAware1 && d1["aqiWaqi"].is<int>() == wantDayHas1);
  JsonObjectConst h0 = doc["hourly"].as<JsonArrayConst>()[0];
  assert(h0.containsKey("aqiWaqi") == wantHourAware && h0["aqiWaqi"].is<int>() == wantHourHas);
  assert(d0["aqi"].is<int>());   // the old field survives either way
}
int main() {
  // source-aware daemon: day0 null (WAQI has no such day), day1 a value, hour null
  run(R"({"forecast":[{"day":"Tmr","aqi":40,"aqiWaqi":null},{"day":"Tue","aqi":41,"aqiWaqi":157}],"hourly":[{"time":"11:00","aqi":30,"aqiWaqi":null}]})",
      true, false, true, true, true, false);
  // old daemon: no aqiWaqi anywhere (day1 here still has one, to prove per-entry handling)
  run(R"({"forecast":[{"day":"Tmr","aqi":40},{"day":"Tue","aqi":41,"aqiWaqi":157}],"hourly":[{"time":"11:00","aqi":30}]})",
      false, false, true, true, false, false);
  return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    (Path(d) / "t.cpp").write_text(cpp)
    r = subprocess.run(["c++", "-std=c++17", "-w", "-I", libs[0], "-o", f"{d}/t", f"{d}/t.cpp"], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr[-1500:]
    subprocess.run([f"{d}/t"], check=True)
print("test_aqi_json_null: OK")
