#!/usr/bin/env python3
"""Carousel delay (kitt44): pure wall-clock position in src/CarouselDelay.h, the setting round-trips, the web UI loads and
saves the slider, and main.cpp snaps the carousel to the wall clock only at a slot boundary (so albumSecsToNextSlot()
stays consistent). Run from the repo root."""
import re
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
cpp = r'''
#include <cassert>
#include <cstddef>
#include <cstdint>
#include "CarouselDelay.h"
int main() {
  const uint32_t d5[5] = {120, 60, 60, 60, 60};   // Usage doubled: cycle 360 s
  size_t i; uint32_t into;
  // Same settings, same clock, delay 0 on two units: identical position, whenever they booted.
  carouselPos(1800000000u, 0, d5, 5, &i, &into);
  size_t i2; uint32_t into2;
  carouselPos(1800000000u, 0, d5, 5, &i2, &into2);
  assert(i == i2 && into == into2);
  // 1800000000 % 360 = 0 -> start of slot 0.
  assert(i == 0 && into == 0);
  // Inside the doubled first slot, then boundaries, then wrap at the cycle end.
  carouselPos(1800000000u + 119, 0, d5, 5, &i, &into); assert(i == 0 && into == 119000u);
  carouselPos(1800000000u + 120, 0, d5, 5, &i, &into); assert(i == 1 && into == 0);
  carouselPos(1800000000u + 359, 0, d5, 5, &i, &into); assert(i == 4 && into == 59000u);
  carouselPos(1800000000u + 360, 0, d5, 5, &i, &into); assert(i == 0 && into == 0);
  // Half the cycle (180 s) puts the second unit on a different page than the first, at every second of the cycle.
  for (uint32_t t = 0; t < 360; t++) {
    size_t a, b; uint32_t ia, ib;
    carouselPos(1800000000u + t, 0, d5, 5, &a, &ia);
    carouselPos(1800000000u + t, 180, d5, 5, &b, &ib);
    assert(a != b);
  }
  // Equal 60 s dwells, 4 pages, delay = 2 slots: always two pages apart.
  const uint32_t d4[4] = {60, 60, 60, 60};
  for (uint32_t t = 0; t < 240; t++) {
    size_t a, b; uint32_t ia, ib;
    carouselPos(1800000000u + t, 0, d4, 4, &a, &ia);
    carouselPos(1800000000u + t, 120, d4, 4, &b, &ib);
    assert(b == (a + 2) % 4 && ia == ib);
  }
  // A delay longer than the cycle wraps (delay 400 on a 360 s cycle == delay 40).
  size_t a, b; uint32_t ia, ib;
  carouselPos(1800000000u + 7, 400, d5, 5, &a, &ia);
  carouselPos(1800000000u + 7, 40, d5, 5, &b, &ib);
  assert(a == b && ia == ib);
  // One page: nothing to offset. No pages: reported, caller keeps today's behaviour.
  const uint32_t d1[1] = {60};
  carouselPos(1800000000u + 17, 30, d1, 1, &a, &ia); assert(a == 0);
  assert(!carouselPos(1800000000u, 0, d1, 0, &a, &ia));
  // Zero dwell in the list must not divide by zero.
  const uint32_t dz[2] = {0, 0};
  assert(!carouselPos(1800000000u, 0, dz, 2, &a, &ia));
}
'''
with tempfile.TemporaryDirectory() as d:
    (Path(d) / "t.cpp").write_text(cpp)
    subprocess.run(["c++", "-std=c++14", "-Wall", "-Wextra", "-Werror", f"-I{root}/src", "-o", f"{d}/t", f"{d}/t.cpp"], check=True)
    subprocess.run([f"{d}/t"], check=True)

st = (root / "src/Settings.cpp").read_text()
assert re.search(r"carouselDelaySec\s*=\s*0;", st), "no default (0)"
assert re.search(r'root\["carouselDelaySec"\]\s*=\s*s\.carouselDelaySec;', st), "not exported"
assert re.search(r'root\["carouselDelaySec"\]\.is<int>\(\).*constrain\(', st), "not imported with constrain"
assert re.search(r"uint16_t\s+carouselDelaySec;", (root / "src/Settings.h").read_text()), "no field"
ui = (root / "src/webui.h").read_text()
assert 'id="carouselDelaySec"' in ui and 'type="range"' in ui[ui.index('id="carouselDelaySec"') - 60:ui.index('id="carouselDelaySec"') + 40], "no slider"
assert "sv('carouselDelaySec'" in ui, "slider not loaded"
assert re.search(r"carouselDelaySec:\s*parseInt\(gv\('carouselDelaySec'\)\)", ui), "slider not saved"
m = (root / "src/main.cpp").read_text()
assert '#include "CarouselDelay.h"' in m
assert "static bool carouselSnap(" in m
body = m[m.index("static DisplayMode* activeMode("):]
body = body[:body.index("\n}\n")]
# The snap runs at the slot boundary and when the current page stopped qualifying, nowhere else.
assert body.count("carouselSnap(") == 2, "snap must run only at the slot boundary and on a dropped page"
assert "clockSynced()" in m[m.index("static bool carouselSnap("):m.index("static DisplayMode* activeMode(")], "must not snap before SNTP is valid"
print("OK")
