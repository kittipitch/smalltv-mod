// Room-light brightness (kitt42). Same maths as the home cron script smalltv_brightness.py, so a unit moved from
// the cron to this layer looks the same: final = slider * curve(lux) / 100, where the curve is 20..100 % on a
// log scale that saturates at `ref` lux (a user setting since kitt45, default LUX_BR_REF_DEFAULT). Pure functions: tested on the host by scripts/test_lux_brightness.py.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#define LUX_BR_MIN   20      // curve floor, percent of the slider
#define LUX_BR_REF_DEFAULT 35  // lux that maps to 100 % of the slider; the user can move it (Settings.luxRef). 35 = the owner's
                               // sensor: lamp on reads 30..34, max ~37 in 30 days. The old fixed value was 100 (still valid: ref 100).
#define LUX_BR_FRESH_MS 300000UL  // pushed lux older than this (daemon pushes every 30 s) = feeder gone: back to the slider
#define LUX_BR_HYST  5       // widest hold band, in points, at a slider near 100 (luxHyst() narrows it for low sliders)

static inline uint8_t luxCurvePct(float lux, float ref) {
  if (!(lux > 0.0f)) lux = 0.0f;                       // also catches NaN
  float n = log10f(lux + 1.0f) / log10f(ref + 1.0f);
  if (n > 1.0f) n = 1.0f;
  return (uint8_t)lroundf(LUX_BR_MIN + n * (100 - LUX_BR_MIN));
}

// Never 0: the panel treats 0 as off and a dark room should stay faintly lit.
static inline uint8_t luxBrightness(uint8_t slider, float lux, float ref) {
  if (slider == 0) return 0;                          // the owner chose off
  long v = lroundf((float)slider * luxCurvePct(lux, ref) / 100.0f);
  return (uint8_t)(v < 1 ? 1 : v);
}

// Smoothing (kitt45): the pushed lux jumps when a cloud passes or a lamp is switched, and the screen followed it
// every push. An exponential moving average, one step per LUX_SMOOTH_TICK_MS with weight 1/steps, spreads that over
// about steps * tick = 20 minutes. Long on purpose: the daemon's lux only changes every 10 min (weather poll), so a
// cloud arrives as one held sample; 20 min keeps it to a dip of about one brightness step. Same idea as the 5-reading
// (25 min) average the floor-lamp script on the home server uses. prev < 0 = no average yet: take the first sample as-is.
#define LUX_SMOOTH_TICK_MS 10000UL
#define LUX_SMOOTH_STEPS   120

static inline float luxSmooth(float prev, float lux, int steps) {
  if (!(lux > 0.0f)) lux = 0.0f;                       // also catches NaN
  if (prev < 0.0f) return lux;
  return prev + (lux - prev) / (float)steps;
}

// Hold band in brightness points, scaled with the slider (kitt45): about slider/20, clamped 1..5. A fixed 5 was right
// near slider 100 but froze low sliders: slider 14 spans only 3..14, so a bright room could never move 11 up to 14.
static inline int luxHyst(uint8_t slider) {
  int h = (slider + 10) / 20;
  return h < 1 ? 1 : (h > LUX_BR_HYST ? LUX_BR_HYST : h);
}

// prev < 0 = nothing applied yet. A moved slider always applies at once. Hold while |target-prev| < hyst.
static inline int luxHold(int prev, int target, bool sliderMoved, int hyst) {
  if (prev >= 0 && !sliderMoved && abs(target - prev) < hyst) return prev;
  return target;
}
