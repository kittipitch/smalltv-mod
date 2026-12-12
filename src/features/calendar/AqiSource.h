// Outdoor "now" AQI source pick (2026-12-12). The daemon pushes up to three outdoor AQI values:
//   aqiWaqi      - measured by the nearest WAQI air-quality station (may be absent)
//   aqiOpenMeteo - Open-Meteo's model estimate (may be absent)
//   aqiNow       - the old field (= aqiWaqi when present, else aqiOpenMeteo); old daemons and the
//                  device's own Open-Meteo fallback fetch only fill this one.
// The web UI setting "Outdoor AQI source" picks which one the weather page shows: the chosen source,
// then the other source, then aqiNow. Pure function: tested on the host by scripts/test_aqi_source.py.
#pragma once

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
