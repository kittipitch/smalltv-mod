// Outdoor "now" AQI source pick (2026-12-12). The daemon pushes up to three outdoor AQI values:
//   aqiWaqi      - measured by the nearest WAQI air-quality station (may be absent)
//   aqiOpenMeteo - Open-Meteo's model estimate (may be absent)
//   aqiNow       - the old field (= aqiWaqi when present, else aqiOpenMeteo); old daemons and the
//                  device's own Open-Meteo fallback fetch only fill this one.
// The web UI setting "Outdoor AQI source" picks which one the weather page shows: the chosen source,
// then the other source, then aqiNow. Pure function: tested on the host by scripts/test_aqi_source.py.
#pragma once
#include <stdio.h>
#include <string.h>

static inline int aqiClamp500(int a) { return a < 0 ? 0 : (a > 500 ? 500 : a); }

// preferModel false = WAQI (measured, the default), true = Open-Meteo (estimated).
// Returns false when no value is available; otherwise writes the clamped value to *out (if non-null).
static inline bool aqiPickNow(bool preferModel,
                              bool hasWaqi, int waqi,
                              bool hasModel, int model,
                              bool hasNow, int now,
                              int* out) {
  int v;
  if (preferModel) {
    if (hasModel)     v = model;
    else if (hasWaqi) v = waqi;
    else if (hasNow)  v = now;
    else return false;
  } else {
    if (hasWaqi)       v = waqi;
    else if (hasModel) v = model;
    else if (hasNow)   v = now;
    else return false;
  }
  if (out) *out = aqiClamp500(v);
  return true;
}

// Label for the small "now" AQI after the big "AQI N" on the weather page: "(21 now)" so it is not read as a
// second AQI. usedPx = width the big text took; the label is drawn 4px right of it, size-2 chars are 12px, the
// row budget is 226px (x=14..240). Does not fit (3-digit pair) -> "(N)" without the word; the number wins.
static inline void aqiNowLabel(char* buf, size_t n, int aqiN, int usedPx) {
  snprintf(buf, n, "(%d now)", aqiN);
  if (usedPx + 4 + (int)strlen(buf) * 12 > 226) snprintf(buf, n, "(%d)", aqiN);
}

// Forecast/hourly AQI (2026-12-13, owner: "if I select WAQI we use that for every AQI"). Each forecast day
// and hour carries "aqi" (Open-Meteo model) and, from a source-aware daemon, "aqiWaqi" (WAQI's daily
// forecast max; null for an hour, since WAQI publishes no hourly forecast, or for a day it lacks).
// srcAware = the aqiWaqi KEY was present (even null). WAQI selected + source-aware: show WAQI or nothing
// (a dash), never the Open-Meteo number under a WAQI setting. Open-Meteo selected, or an old daemon that
// never sends aqiWaqi: the old "aqi" field, exactly as before. Returns false = show "--".
static inline bool aqiPickFc(bool preferModel,
                             bool hasModel, int model,
                             bool srcAware, bool hasWaqi, int waqi,
                             int* out) {
  int v;
  if (preferModel || !srcAware) {
    if (!hasModel) return false;
    v = model;
  } else {
    if (!hasWaqi) return false;
    v = waqi;
  }
  if (out) *out = aqiClamp500(v);
  return true;
}

