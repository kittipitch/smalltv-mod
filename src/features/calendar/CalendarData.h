// CalendarData.h — runtime (volatile) next-event + weather/AQ snapshot.
#pragma once
#include <Arduino.h>

#define CAL_TITLE_LEN 48   // truncated for display well before this; room for the raw push
#define CAL_START_LEN 24   // ISO8601 datetime ("2026-07-27T10:00:00+01:00") or date-only
#define CAL_MAX_EVENTS 6   // agenda page shows 3 at a time, cycling through 2 pages when >3
#define CAL_ID_LEN 96      // a generated secondary calendar id is a 64-char hex hash plus
                            // "@group.calendar.google.com" (~91 chars); a primary calendar
                            // id is just an email address, well under this. Truncated
                            // (not rejected) if a real id somehow exceeds it -- see
                            // CalendarClient.cpp's parse -- since a truncated id just fails
                            // to match any configured override, it doesn't corrupt anything.

struct CalendarEventItem {
  char summary[CAL_TITLE_LEN];
  char start[CAL_START_LEN];
  char end[CAL_START_LEN];  // mirrors "start": full ISO8601 for timed events,
                            // "YYYY-MM-DD" for all-day. Stored RAW -- the
                            // all-day EXCLUSIVE-end minus-one-day adjustment
                            // is a display concern done at render time in
                            // CalendarMode.cpp, so this field always holds
                            // exactly what the daemon sent.
  bool hasEnd;              // false = daemon sent no "end" (old daemon, or a
                            // single-instant event) -- guarded the same way as
                            // hasColor, render as a plain same-day event
  bool allDay;
  uint16_t color;      // RGB565, source calendar's real Google color
  bool     hasColor;   // false = daemon sent none (old daemon, or the source
                        // calendar has no color set) -- render with the
                        // existing default accent color, not a bogus black
  char calId[CAL_ID_LEN];  // source calendar's own id, e.g. "you@gmail.com" --
                            // lets CalendarMode.cpp apply a device-local color
                            // override (Settings::CalendarSettings) independent
                            // of whatever color (if any) the daemon resolved
                            // above. Empty = daemon didn't send one (old daemon).
};

// Pushed by clawdmeter-daemon's --calendar feature (POST /api/calendar). The
// device never talks to Google directly — see clawdmeter-daemon's own README
// for why (OAuth secrets stay server-side).
struct CalendarEvent {
  CalendarEventItem items[CAL_MAX_EVENTS];
  uint8_t  count;      // 0 = daemon confirmed no upcoming events (not an error)
  bool     valid;      // populated at least once by a successful push
  uint32_t lastOkMs;

  void clear() {
    for (uint8_t i = 0; i < CAL_MAX_EVENTS; i++) {
      items[i].summary[0] = 0;
      items[i].start[0] = 0;
      items[i].end[0] = 0;
      items[i].hasEnd = false;
      items[i].allDay = false;
      items[i].color = 0;
      items[i].hasColor = false;
      items[i].calId[0] = 0;
    }
    count = 0;
    valid = false;
    lastOkMs = 0;
  }
};

// Filled either by a daemon push (POST /api/weather) or by the device's own
// Open-Meteo fetch when nothing is pushing (two independent endpoints — see
// config.h). Each field is independently optional: a temp-only response
// with no AQI (or vice versa) is a normal, expected state, not an error.
#define WX_CITY_LEN 24   // truncated for display well before this

#define WX_HR_DAYS 3   // the next three hours, for the hourly-forecast page
#define WX_FC_DAYS 3   // tomorrow, +2, +3 -- today's own conditions are
                        // already shown on the main weather page

struct HourFc {
  char time[7];   // "HH:MM" local, daemon-formatted ("15:00")
  int  code;      // WMO weather code, same table as WeatherData.weatherCode
  int  temp;      // whole degrees C (daemon-rounded)
  int  precip;    // precipitation probability for that hour, %
  int  aqi;       // US AQI from that hour's PM2.5 (same algorithm as aqiNow)
  bool hasAqi;    // independently optional: an hour with no PM2.5 reading omits it
  int  aqiW;      // WAQI's value for this hour (daemon key "aqiWaqi"); WAQI has no hourly forecast, so null
  bool hasAqiW;   // (a dash when WAQI is the selected source); see AqiSource.h aqiPickFc
  bool srcAware;  // the aqiWaqi KEY was present: a daemon that speaks per-source forecasts
  bool isDay;     // Open-Meteo's own per-hour daylight answer (same source as
  bool hasIsDay;  // WeatherData.isDay); absent = draw the sun, never a clock guess
};

struct ForecastDay {
  char day[6];    // "Tmr"/"Mon"/"Tue"/etc. Daemon-formatted when pushed; derived
                   // from the device clock when self-fetched (falls back to
                   // "+2d" style if the clock is unsynced). Fixed English
                   // 3-4 char labels either way, no i18n done here.
  int  code;      // WMO weather code, same table as WeatherData.weatherCode
  int  hi;        // daily max temp, whole degrees C (daemon-rounded)
  int  lo;        // daily min temp, whole degrees C (daemon-rounded)
  int  precip;    // max precipitation probability that day, %
  int  aqi;       // daily AQI: python-aqi/EPA on that day's max hourly PM2.5
                   // (daemon-side, same algorithm as WeatherData.aqiNow) --
                   // independently optional, see hasAqi below
  bool hasAqi;
  int  aqiW;      // WAQI's daily forecast max for this date (key "aqiWaqi"), when the daemon sent it
  bool hasAqiW;
  bool srcAware;  // the aqiWaqi KEY was present (null = WAQI has no such day); see AqiSource.h aqiPickFc
};

struct WeatherData {
  float    tempC;
  int      precipPct;
  bool     hasTemp;
  bool     hasPrecip;

  int      weatherCode;  // WMO weather code (Open-Meteo "current.weather_code")
  bool     hasWeatherCode;

  float    uvIndex;      // Open-Meteo "current.uv_index", same forecast call as tempC
  bool     hasUvIndex;
  // Open-Meteo "current.is_day" (1 day / 0 night), same forecast call again -- the
  // API's own daylight answer for this lat/lon, not a guess from the clock. Only
  // effect is swapping the clear-sky sun for a crescent moon after dark. Absent
  // (hasIsDay false) means the daemon predates this key or the fetch half failed:
  // draw the sun, exactly as before. Do NOT substitute an hour-of-day heuristic --
  // that is invented sunrise data, the same class of mistake as the fabricated
  // "7d 0%" card and the weather page reading 0 as a measurement.
  bool     isDay;
  bool     hasIsDay;

  float    pm25;
  int      aqi;         // US AQI, Open-Meteo's own 24h-rolling-average-derived value
  int      aqiNow;       // US AQI computed from THIS hour's pm25 alone, daemon-side
                          // when pushed or on-device when self-fetched (same table)
                          // (python-aqi, classic pre-2024 EPA breakpoints) -- a fast-
                          // reacting complement to aqi, not a replacement for it.
  bool     hasPm25;
  bool     hasAqi;
  bool     hasAqiNow;
  // Per-source outdoor "now" AQI (daemon push, 2026-12-12): aqiWaqi = nearest WAQI station
  // (measured), aqiOpenMeteo = Open-Meteo model estimate. The weather page shows the source picked
  // in the web UI (CalendarSettings::aqiModel), falling back to the other one, then aqiNow.
  // See AqiSource.h. Old daemons and the device's own fallback fetch never set these.
  int      aqiWaqi;
  int      aqiOpenMeteo;
  bool     hasAqiWaqi;
  bool     hasAqiOpenMeteo;

  // Indoor air (home_aqi SDS011 laser PM + mi-purifier temp/hum), fed ONLY by
  // the daemon push -- the device's own fetch never produces these, so they
  // retire exactly where the outdoor per-field flags retire. Nothing draws
  // them yet; display work is a later change.
  float    indoorPm25;
  int      indoorAqi;
  float    indoorTempC;
  float    indoorHum;
  float    indoorLux;    // a light sensor: real lux; a webcam feeder: webcam
                          // mean luma 0-255 with auto-exposure -- NOT lux. The
                          // indoor page shows the raw number, no scaling and
                          // no severity color (no standard chart exists).
  bool     hasIndoorPm25;
  bool     hasIndoorAqi;
  bool     hasIndoorTempC;
  bool     hasIndoorHum;
  bool     hasIndoorLux;

  char     city[WX_CITY_LEN];  // reverse-geocoded by the daemon, cached there
  bool     hasCity;

  ForecastDay fc[WX_FC_DAYS];
  uint8_t     fcCount;    // 0..WX_FC_DAYS, how many of fc[] are populated
                           // (gates access, same pattern as CalendarEvent.count)
  bool        hasForecast;

  HourFc     hc[WX_HR_DAYS];
  uint8_t    hcCount;     // 0..WX_HR_DAYS; 0 when the daemon predates "hourly"
  bool       hasHourly;

  bool     valid;        // at least one field populated at least once
  bool     forecastError; // last forecast (temp/precip) fetch failed
  bool     aqError;       // last air-quality fetch failed
  uint32_t lastOkMs;
  // Bumped on EVERY mutation, including retirement. lastOkMs only moves on a
  // SUCCESS, so a cycle that retired stale halves changed the data without
  // changing the renderers' dirty signal -- and the cached pixels kept showing
  // readings that had just been thrown away.
  uint32_t renderGen;


  void clear() {
    tempC = 0; precipPct = 0; hasTemp = hasPrecip = false;
    weatherCode = 0; hasWeatherCode = false;
    uvIndex = 0; hasUvIndex = false;
    isDay = true; hasIsDay = false;
    pm25 = 0; aqi = 0; aqiNow = 0; hasPm25 = hasAqi = hasAqiNow = false;
    aqiWaqi = 0; aqiOpenMeteo = 0; hasAqiWaqi = hasAqiOpenMeteo = false;
    indoorPm25 = 0; indoorAqi = 0; indoorTempC = 0; indoorHum = 0; indoorLux = 0;
    hasIndoorPm25 = hasIndoorAqi = hasIndoorTempC = hasIndoorHum = hasIndoorLux = false;
    city[0] = 0; hasCity = false;
    fcCount = 0; hasForecast = false;
    hcCount = 0; hasHourly = false;
    valid = false; forecastError = false; aqError = false;
    lastOkMs = 0;
    renderGen = 0;
  }
};

// Pushed by clawdmeter-daemon's --zai feature (POST /api/zai). z.ai's own
// quota endpoint (api.z.ai/api/monitor/usage/quota/limit) is undocumented
// and could change shape without notice -- kept to the two percentages
// this device actually needs, everything else parsed defensively.
// pct5h/r5h come from z.ai's "TOKENS_LIMIT" entry (the real rolling
// 5-hour cycle) and pctMcp/rMcp from "TIME_LIMIT" (the real monthly
// MCP-tools quota -- search-prime/web-reader/zread) -- deliberately NOT a
// literal 1:1 mapping of z.ai's own field names, which are backwards from
// what they sound like (TIME_LIMIT's own "usage" cap of 100 matches z.ai
// Lite's published 100/month MCP allowance, not its ~400/week prompt
// allowance). See the daemon's poll_zai() comment for the full evidence
// trail, including the first WRONG mapping this superseded.
struct ZaiData {
  int  pct5h;
  bool hasPct5h;
  int  r5h;           // minutes until the 5h quota resets, same shape as Claude's sr/wr
  bool hasR5h;
  int  pctMcp;
  bool hasPctMcp;
  int  rMcp;           // minutes until the monthly MCP-tools quota resets
  bool hasRMcp;
  int  pctWk;          // weekly cap (z.ai added it 2026-12-08); absent on a plan without one
  bool hasPctWk;
  int  rWk;            // minutes until the weekly cap resets
  bool hasRWk;

  bool     valid;      // populated at least once by a successful push
  uint32_t lastOkMs;

  void clear() {
    pct5h = 0; hasPct5h = false;
    r5h = 0; hasR5h = false;
    pctMcp = 0; hasPctMcp = false;
    rMcp = 0; hasRMcp = false;
    pctWk = 0; hasPctWk = false;
    rWk = 0; hasRWk = false;
    valid = false;
    lastOkMs = 0;
  }
};

// Pushed by clawdmeter-daemon's --codex feature (POST /api/codex). This is
// Codex CLI's real ChatGPT-plan rate-limit quota, read from its own session
// log after a real (free, plan-included) `codex exec` ping -- NOT an OpenAI
// API billing key (an earlier design that used x-ratelimit-* response
// headers was scrapped before ever flashing -- see CLAUDE.md for why: those
// headers reflect per-minute rate-limit headroom, not real usage/spend).
// pct5h/r5h track the shorter window (labeled "5h", when present -- was
// null on the account this was tested against), pctWeek/rWeek the longer
// weekly window (confirmed live: window_minutes=10080).
//
// resetCredits/resetCreditExpireMins: Codex accounts get occasional
// free "full rate-limit reset" credits (found live in the app-server
// RPC's `rateLimitResetCredits` field, alongside the rate limits
// themselves -- not documented anywhere, discovered by reading the raw
// response). resetCredits is how many are currently available;
// resetCreditExpireMins is minutes until the soonest-expiring one lapses
// unused -- the whole point of showing this is to use it before it's
// gone, not just know it exists.
struct CodexData {
  int  pct5h;
  bool hasPct5h;
  int  r5h;             // minutes until the shorter window resets
  bool hasR5h;
  int  pctWeek;
  bool hasPctWeek;
  int  rWeek;           // minutes until the weekly window resets
  bool hasRWeek;
  int  weekMins;        // true length of that long window: 10080 on Plus/Pro, 43200 on
  bool hasWeekMins;     // free. Absent from an older daemon, which means "call it 7d".

  int  resetCredits;              // count of available free rate-limit resets
  bool hasResetCredits;
  int  resetCreditExpireMins;     // minutes until the soonest one expires unused --
  bool hasResetCreditExpireMins;  // device computes its own urgency bar from this
                                   // against a fixed 7-day window, see CodexMode.cpp

  bool     valid;      // populated at least once by a successful push
  uint32_t lastOkMs;

  void clear() {
    pct5h = 0; hasPct5h = false;
    r5h = 0; hasR5h = false;
    pctWeek = 0; hasPctWeek = false;
    rWeek = 0; hasRWeek = false;
    weekMins = 0; hasWeekMins = false;
    resetCredits = 0; hasResetCredits = false;
    resetCreditExpireMins = 0; hasResetCreditExpireMins = false;
    valid = false;
    lastOkMs = 0;
  }
};

// Pushed by clawdmeter-daemon's --copilot feature (POST /api/copilot). GitHub
// Copilot exposes independent Chat and Completions allowances, not Claude-like
// rolling windows. rChat/rCompletions therefore carry the same next billing
// cycle reset from the account-wide quota_reset_date_utc field.
struct CopilotData {
  int  pctPremium;         // the paid-request allowance; the only snapshot with real usage
  bool hasPctPremium;      // live 2026-10-25; absent key = old daemon, whole-card layout
  int  rPremium;
  bool hasRPremium;
  int  pctChat;
  bool hasPctChat;
  int  rChat;
  bool hasRChat;
  int  pctCompletions;
  bool hasPctCompletions;
  int  rCompletions;
  bool hasRCompletions;
  bool     valid;
  uint32_t lastOkMs;

  void clear() {
    pctPremium = 0; hasPctPremium = false;
    rPremium = 0; hasRPremium = false;
    pctChat = 0; hasPctChat = false;
    rChat = 0; hasRChat = false;
    pctCompletions = 0; hasPctCompletions = false;
    rCompletions = 0; hasRCompletions = false;
    valid = false;
    lastOkMs = 0;
  }
};

// Antigravity CLI (`agy`) quota -- {ok,pctPro?,labelPro?,rPro?,pctFlash?,
// labelFlash?,rFlash?}. Two-window shape, same as Codex/z.ai. The daemon
// (parse_agy_quota()) reads `agy -p "/quota"` groups: the TOP card is the
// chosen group's (Gemini preferred) shortest window -- the shared 5h; the
// BOTTOM card is its longest window ("7d"). When the account also has a
// Gemini 4 Argon group (live 2026-10-19 it is the quota that runs out
// first), the daemon adds pctArgon/labelArgon/rArgon and the BOTTOM card is
// split into two half cards side by side, 7d on the left and Argon on the
// right; each half card's label row reads the window at the left and the
// model tag at the right ("7d ... Fl", "7d ... Ar"). Without those keys (old daemon, or no Argon group) the bottom
// card stays whole. The per-page value size decision lives in
// AntigravityMode.cpp's drawAntigravityPage().
struct AntigravityData {
  int  pctPro;
  bool hasPctPro;
  char labelPro[16];     // e.g. "5h"
  bool hasLabelPro;
  int  rPro;             // minutes until the top card's window resets
  bool hasRPro;

  int  pctFlash;
  bool hasPctFlash;
  char labelFlash[16];   // e.g. "7d"
  bool hasLabelFlash;
  int  rFlash;           // minutes until the bottom card's window resets
  bool hasRFlash;

  int  pctArgon;         // Gemini 4 Argon group's long window; bottom-right half card
  bool hasPctArgon;
  char labelArgon[16];   // the window, "7d"
  bool hasLabelArgon;
  int  rArgon;
  bool hasRArgon;

  char tagFlash[8];      // model tag at the right of the left half card's label row ("Fl")
  bool hasTagFlash;
  char tagArgon[8];      // ... and of the right half card ("Ar")
  bool hasTagArgon;

  bool     valid;      // populated at least once by a successful push
  uint32_t lastOkMs;

  void clear() {
    pctPro = 0; hasPctPro = false;
    labelPro[0] = 0; hasLabelPro = false;
    rPro = 0; hasRPro = false;
    pctFlash = 0; hasPctFlash = false;
    labelFlash[0] = 0; hasLabelFlash = false;
    rFlash = 0; hasRFlash = false;
    pctArgon = 0; hasPctArgon = false;
    labelArgon[0] = 0; hasLabelArgon = false;
    rArgon = 0; hasRArgon = false;
    tagFlash[0] = 0; hasTagFlash = false;
    tagArgon[0] = 0; hasTagArgon = false;
    valid = false;
    lastOkMs = 0;
  }
};

enum UptimeKind : uint8_t {
  UPTIME_KIND_NONE = 0,
  UPTIME_KIND_SITE = 1,
  UPTIME_KIND_BEAT = 2,
};

enum UptimeStatus : uint8_t {
  UPTIME_STATUS_UP = 0,
  UPTIME_STATUS_DOWN = 1,
  UPTIME_STATUS_PENDING = 2,
  UPTIME_STATUS_PAUSED = 3,
};

struct UptimeTarget {
  char     name[48];
  uint8_t  kind;      // UptimeKind
  uint8_t  status;    // UptimeStatus
  char     cause[48];
  bool     hasCause;
  uint32_t sinceS;
  bool     hasSinceS;
};

struct UptimeData {
  int          down;
  uint8_t      count;
  UptimeTarget targets[8];
  uint32_t     ageS;
  uint32_t     rxMillis;
  bool         valid;
  uint32_t     lastOkMs;
  uint32_t     renderGen;

  void clear() {
    down = 0;
    count = 0;
    for (int i = 0; i < 8; i++) {
      targets[i].name[0] = 0;
      targets[i].kind = UPTIME_KIND_NONE;
      targets[i].status = UPTIME_STATUS_UP;
      targets[i].cause[0] = 0;
      targets[i].hasCause = false;
      targets[i].sinceS = 0;
      targets[i].hasSinceS = false;
    }
    ageS = 0;
    rxMillis = 0;
    valid = false;
    lastOkMs = 0;
    renderGen = 0;
  }
};
