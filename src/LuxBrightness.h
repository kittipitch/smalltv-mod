// Room-light brightness (kitt42). Same maths as the home cron script smalltv_brightness.py, so a unit moved from
// the cron to this layer looks the same: final = slider * curve(lux) / 100, where the curve is 20..100 % on a
// log scale that saturates at LUX_REF lux. Pure functions: tested on the host by scripts/test_lux_brightness.py.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#define LUX_BR_MIN   20      // curve floor, percent of the slider
#define LUX_BR_REF   100.0f  // lux that maps to 100 % (the sensor under-reads, so deliberately low)
#define LUX_BR_FRESH_MS 300000UL  // pushed lux older than this (daemon pushes every 30 s) = feeder gone: back to the slider
#define LUX_BR_HYST  5       // hold the applied value inside this many points (no flicker on jitter)

static inline uint8_t luxCurvePct(float lux) {
  if (!(lux > 0.0f)) lux = 0.0f;                       // also catches NaN
  float n = log10f(lux + 1.0f) / log10f(LUX_BR_REF + 1.0f);
  if (n > 1.0f) n = 1.0f;
  return (uint8_t)lroundf(LUX_BR_MIN + n * (100 - LUX_BR_MIN));
}

// Never 0: the panel treats 0 as off and a dark room should stay faintly lit.
static inline uint8_t luxBrightness(uint8_t slider, float lux) {
  if (slider == 0) return 0;                          // the owner chose off
  long v = lroundf((float)slider * luxCurvePct(lux) / 100.0f);
  return (uint8_t)(v < 1 ? 1 : v);
}

// prev < 0 = nothing applied yet. A moved slider always applies at once.
static inline int luxHold(int prev, int target, bool sliderMoved) {
  if (prev >= 0 && !sliderMoved && abs(target - prev) < LUX_BR_HYST) return prev;
  return target;
}
