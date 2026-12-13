#include "CalendarMode.h"
#include <Arduino_GFX_Library.h>
#include "Gfx.h"
#include "CalendarClient.h"
#include "CalendarWeekday.h"
#include "Clock.h"
#include "WeatherIcons.h"
#include "AqiSource.h"

CalendarAgendaMode   g_calendarAgendaMode;
CalendarAgendaMode2  g_calendarAgendaMode2;
CalendarWeatherMode  g_calendarWeatherMode;
CalendarHourlyMode g_calendarHourlyMode;
CalendarForecastMode g_calendarForecastMode;
CalendarIndoorMode g_calendarIndoorMode;

// Local palette subset (same Anthropic-inspired hex values UsageMode.cpp
// uses — not shared/exported anywhere yet, so each mode defines what it needs).
#define C_ACCENT  0xDBAA   // terra-cotta 0xd97757 — hero line, "when"
#define C_UGREEN  0x7C6B   // sage green 0x788c5d — AQI good band
#define C_DIM     0xB574   // secondary/placeholder text, warm grey
#define C_SKY     0x5D9C   // muted blue — cloud/rain icon strokes
#define C_MOON    0xDF3E   // pale moonlight ~#dce6f0 — crescent, clear sky after dark
#define C_SUN     0xFE66   // sun yellow ~#ffcc33 — the clear-sky icon. Was C_ACCENT
                            // (terra-cotta #d97757), which reads as a RED sun at any hour
                            // and was wrong day or night (owner, 2026-09-27: "the sun
                            // shudnt be red day or night ... shud be yellowish"). Same
                            // yellow family as C_STORM below and not meaningfully
                            // distinguishable from it by eye; that is acceptable because
                            // exactly one weather icon is on screen at a time, so the two
                            // never appear together to be told apart.
#define C_STORM   0xFE01   // bright caution-sign yellow (~#FFC107) — thunderstorm icon. WMO
                            // codes >=95 are all thunderstorm variants, no separate "plain
                            // storm" category exists; rain (51-82) already stays C_SKY/blue,
                            // unchanged. Deliberately more saturated than this palette's usual
                            // muted tones (see C_DIM/C_SKY/C_ACCENT) -- explicit request to read
                            // as a caution/warning color, not the dark theme's normal restraint.
#define C_PANEL   0x18E3   // card fill 0x1f1f1e -- same gray card UsageMode's meters use
#define C_FRAME   0xDEDA   // 1px "starting within the hour" frame: light warm grey ~#dedbd6 (owner: grey-white, not yellow)

// Google's real 24-color CALENDAR palette (colorId 1-24), captured live via
// an authenticated GET https://www.googleapis.com/calendar/v3/colors --
// that endpoint requires a real OAuth token even just to read it (confirmed
// live, 403 unregistered-caller otherwise), so these are captured values,
// not something the device calls at runtime. Index 0 unused (Google's
// colorIds are 1-based). Converted to RGB565 with the same formula
// CalendarClient.cpp's hexToRGB565() uses.
static const uint16_t kGCalPalette[25] = {
  0x0000, //  0  unused
  0xAB8B, //  1  #ac725e
  0xD34C, //  2  #d06b64
  0xF9C4, //  3  #f83a22
  0xFAA7, //  4  #fa573c
  0xFBA6, //  5  #ff7537
  0xFD68, //  6  #ffad46
  0x46B2, //  7  #42d692
  0x152C, //  8  #16a765
  0x7E89, //  9  #7bd148
  0xB6ED, // 10  #b3dc6c
  0xFF50, // 11  #fbe983
  0xFE8C, // 12  #fad165
  0x9718, // 13  #92e1c0
  0x9F1C, // 14  #9fe1e7
  0x9E3C, // 15  #9fc6e7
  0x4C3C, // 16  #4986e7
  0x9CFF, // 17  #9a9cff
  0xBCDF, // 18  #b99aff
  0xC618, // 19  #c2c2c2
  0xCDF7, // 20  #cabdbf
  0xCD35, // 21  #cca6ac
  0xF496, // 22  #f691b2
  0xCBBC, // 23  #cd74e6
  0xA3DC, // 24  #a47ae2
};

// Device-local color override, looked up from Settings::calendar.ids/
// colorIds (comma-separated, index-aligned -- see Settings.h). Purely a
// display choice this device makes; never written back to Google. Returns
// false (no override) if calId is empty, no ids/colorIds are configured, or
// the matching slot is blank/out of range.
static bool calOverrideColor(const Settings& s, const char* calId, uint16_t* outColor) {
  if (!calId || !calId[0]) return false;
  if (s.calendar.ids.length() == 0 || s.calendar.colorIds.length() == 0) return false;
  int idIdx = 0, idStart = 0;
  const String& ids = s.calendar.ids;
  for (int i = 0; i <= ids.length(); i++) {
    if (i == ids.length() || ids[i] == ',') {
      String piece = ids.substring(idStart, i);
      piece.trim();
      if (piece == calId) {
        // Found the matching index -- now pull the same-numbered slot from
        // colorIds (also comma-separated; a blank/missing slot means auto).
        int cIdx = 0, cStart = 0;
        const String& cols = s.calendar.colorIds;
        for (int j = 0; j <= cols.length(); j++) {
          if (j == cols.length() || cols[j] == ',') {
            if (cIdx == idIdx) {
              String cpiece = cols.substring(cStart, j);
              cpiece.trim();
              int colorId = cpiece.toInt();
              if (colorId >= 1 && colorId <= 24) { *outColor = kGCalPalette[colorId]; return true; }
              return false;   // blank/invalid slot -- no override
            }
            cIdx++; cStart = j + 1;
          }
        }
        return false;   // colorIds has fewer entries than ids -- no override for this one
      }
      idIdx++; idStart = i + 1;
    }
  }
  return false;
}

// Muted 6-band US AQI colors (desaturated to match this palette's dark theme,
// not the harsh saturated colors AirNow-style widgets use).
#define C_AQI_GOOD             0x7C6B   // #788c5d sage green    (0-50)
#define C_AQI_MODERATE         0xBCC9   // #b89b4a muted gold    (51-100)
#define C_AQI_SENSITIVE        0xC3C8   // #c07840 muted orange  (101-150)
#define C_AQI_UNHEALTHY        0xB289   // #b5524a muted red     (151-200)
#define C_AQI_VERY_UNHEALTHY   0x8B53   // #8a6a9c muted purple  (201-300)
#define C_AQI_HAZARDOUS        0x69C7   // #6b3a3a muted maroon  (301+)

// EPA/WHO UV Index reference chart, exact hex-to-RGB565 conversion (user
// supplied the real 10-band chart -- not muted like C_AQI_*, since this is
// meant to read as the actual standard scale, not a reinterpretation).
// Ranges are half-open [lo, hi), matched to the same-rounded integer uv
// value the display already computes.
#define C_UV_0_1    0x4DA0   // #4eb400 -- Low        0 to 2
#define C_UV_2      0xA660   // #a0ce00 -- Low         2 to 3
#define C_UV_3      0xF720   // #f7e400 -- Moderate    3 to 4
#define C_UV_4      0xFDA0   // #f8b600 -- Moderate    4 to 5
#define C_UV_5      0xFC20   // #f88700 -- Moderate    5 to 6
#define C_UV_6      0xFAC0   // #f85900 -- High        6 to 7
#define C_UV_7      0xE961   // #e82c0e -- High        7 to 8
#define C_UV_8      0xD803   // #d8001d -- Very High   8 to 9
#define C_UV_9      0xF813   // #ff0099 -- Very High   9 to 10
#define C_UV_10     0xB27F   // #b54cff -- Extreme    10 to 11
#define C_UV_11PLUS 0x9C7F   // #998cff -- Extreme    11 or more

static const char* MONTH3[] = {
  "Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"
};

// ISO8601 "YYYY-MM-DDTHH:MM:SS[+-]HH:MM"/"Z" -> "HH:MM" (offset 11 is fixed
// for any compliant timestamp, so a substring beats a full datetime parser).
static void extractTimeHHMM(const char* iso, char* out, size_t n) {
  if (strlen(iso) < 16 || n < 6) { strlcpy(out, "--:--", n); return; }
  strlcpy(out, iso + 11, 6);   // "HH:MM" + NUL, n>=6 guaranteed above
}

// ISO date "YYYY-MM-DD" -> "Mon DD" for all-day events (no time-of-day to show).
static void extractMonthDay(const char* iso, char* out, size_t n) {
  if (strlen(iso) < 10) { strlcpy(out, "--", n); return; }
  int mon = (iso[5] - '0') * 10 + (iso[6] - '0');
  int day = (iso[8] - '0') * 10 + (iso[9] - '0');
  if (mon < 1 || mon > 12) { strlcpy(out, "--", n); return; }
  snprintf(out, n, "%s %d", MONTH3[mon - 1], day);
}

// Hard-truncate to maxChars, appending ".." when the source is longer (this
// font has no ellipsis glyph). maxChars includes the ".." itself.
static void truncateDots(const char* in, char* out, size_t outCap, int maxChars) {
  int len = (int)strlen(in);
  if (len <= maxChars) { strlcpy(out, in, outCap); return; }
  if (outCap < 4) { strlcpy(out, "..", outCap); return; }
  int keep = maxChars - 2;
  if (keep < 1) keep = 1;
  if ((size_t)(keep + 3) > outCap) keep = (int)outCap - 3;
  memcpy(out, in, keep);
  out[keep] = '.'; out[keep + 1] = '.'; out[keep + 2] = 0;
}

static void drawRow(Arduino_GFX* gfx, int y, uint8_t size, uint16_t color, const char* text) {
  gfx->setTextSize(size);
  gfx->setTextColor(color);
  gfx->setCursor(14, y);
  gfx->print(text);
}

// Same as drawRow but horizontally centered on cx -- this font is a fixed
// 6px-per-char advance at setTextSize(1), so width = strlen(text)*6*size
// with no need for gfx->getTextBounds().
static void drawRowCentered(Arduino_GFX* gfx, int cx, int y, uint8_t size, uint16_t color, const char* text) {
  int w = (int)strlen(text) * 6 * size;
  gfx->setTextSize(size);
  gfx->setTextColor(color);
  gfx->setCursor(cx - w / 2, y);
  gfx->print(text);
}

// Weather-code category, per Open-Meteo's WMO table (current.weather_code):
// https://open-meteo.com/en/docs — codes 0..99, grouped for icon purposes.
enum WxCat { WX_CLEAR, WX_CLOUD, WX_FOG, WX_RAIN, WX_SNOW, WX_STORM, WX_UNKNOWN };

static const char* wxLabel(WxCat cat) {
  switch (cat) {
    case WX_CLEAR: return "Clear";
    case WX_CLOUD: return "Cloudy";
    case WX_FOG:   return "Fog";
    case WX_RAIN:  return "Rain";
    case WX_SNOW:  return "Snow";
    case WX_STORM: return "Storm";
    case WX_UNKNOWN:
    default:       return "--";
  }
}

// True for the WMO codes whose own description says heavy/violent/dense. The
// six categories above collapse intensity completely -- 51 (light drizzle) and
// 82 (violent rain showers) are both just "Rain", drawn with the same icon --
// so a downpour looked identical to a drizzle (owner, 2026-10-03). This adds a
// single "+" to the label for the heavy end.
//
// A "+" and not a word: the condition row is shared with the UV segment and has
// ~10px of slack. Worst case today is "Cloudy (99)" (11 chars, 132px at size 2)
// plus " UVI 20" (84px) = 216px against a 226px budget, so "Heavy rain (82)"
// (180px) overflows, and even renaming Storm to "T-storm" (144px) exceeds it by
// 2px. "Storm+ (99)" is 11 chars -- exactly the existing worst case, so the
// layout arithmetic above stays true.
//
// Codes, with the meanings they carry in Open-Meteo's WMO table (verified
// against its own docs, not assumed): 55 dense drizzle, 57 dense freezing
// drizzle, 65 heavy rain, 67 heavy freezing rain, 75 heavy snow fall, 82
// violent rain showers, 86 heavy snow showers, 97 heavy thunderstorm, 99
// thunderstorm with heavy hail.
static bool wxHeavy(int code, bool has) {
  if (!has) return false;
  switch (code) {
    case 55: case 57: case 65: case 67:
    case 75: case 82: case 86: case 97: case 99: return true;
    default: return false;
  }
}

static WxCat wxCategory(int code, bool has) {
  if (!has) return WX_UNKNOWN;
  if (code == 0 || code == 1) return WX_CLEAR;
  if (code == 2 || code == 3) return WX_CLOUD;
  if (code == 45 || code == 48) return WX_FOG;
  if ((code >= 51 && code <= 67) || (code >= 80 && code <= 82)) return WX_RAIN;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return WX_SNOW;
  if (code >= 95) return WX_STORM;
  return WX_UNKNOWN;
}

// Real icon art (erikflowers/weather-icons, SIL OFL 1.1) baked into flash as
// 1-bit PROGMEM masks -- see WeatherIcons.h. Replaced the earlier hand-drawn
// vector shapes (circle+rays/roundrect+circles) per explicit request for
// nicer icons; baked-in rather than fetched live, so it doesn't reopen the
// device-side network/heap complexity that got weather itself moved to the
// daemon. Drawn via the library's own gfx->drawBitmap(mask,w,h,color) --
// the PROGMEM-safe 1-bit path (pgm_read_byte), same mechanism this codebase
// already uses for font glyphs. An earlier RGB565-array version crashed
// on-device (LoadStoreError reading a uint16_t PROGMEM array via
// pgm_read_word) -- byte-wide reads don't hit that fault.

// True if this ISO8601 date's Y/M/D matches `now` (device local time).
static bool isSameLocalDay(const char* iso, const struct tm& now) {
  if (strlen(iso) < 10) return false;
  int y  = (iso[0]-'0')*1000 + (iso[1]-'0')*100 + (iso[2]-'0')*10 + (iso[3]-'0');
  int mo = (iso[5]-'0')*10 + (iso[6]-'0');
  int d  = (iso[8]-'0')*10 + (iso[9]-'0');
  return y == now.tm_year + 1900 && mo == now.tm_mon + 1 && d == now.tm_mday;
}

// Pull Y/M/D out of the first 10 chars ("YYYY-MM-DD") of an ISO8601 string.
// Same per-field digit math isSameLocalDay() above uses (no full datetime
// parse -- the date prefix is fixed-position in any compliant timestamp).
// Returns false if the string is too short; caller then treats the date as
// unusable and falls back to the single-day rendering path. Assumes digit
// chars, matching every other date helper in this file.
static bool parseIsoDate(const char* iso, int& y, int& mo, int& d) {
  if (strlen(iso) < 10) return false;
  y  = (iso[0]-'0')*1000 + (iso[1]-'0')*100 + (iso[2]-'0')*10 + (iso[3]-'0');
  mo = (iso[5]-'0')*10 + (iso[6]-'0');
  d  = (iso[8]-'0')*10 + (iso[9]-'0');
  return true;
}

// Decrement a Y/M/D date by one calendar day. Used to turn an all-day
// event's EXCLUSIVE Google end date into its real last day (a 1-day all-day
// event on Aug 6 arrives as start="2026-08-06", end="2026-08-07"). Correctly
// rolls month/year boundaries and handles Feb's leap-day -- needed so the
// multi-day range string doesn't claim a phantom extra day. Pure date math,
// no string I/O.
static void decCalendarDay(int& y, int& mo, int& d) {
  static const int DIM[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
  if (d > 1) { d--; return; }
  // Day 1 rolls back into the previous month's last day.
  if (mo <= 1) { y--; mo = 12; d = 31; return; }
  mo--;
  d = DIM[mo - 1];
  if (mo == 2) {  // Feb's real length depends on whether (new) y is leap.
    bool leap = ((y % 4 == 0) && (y % 100 != 0)) || (y % 400 == 0);
    if (leap) d = 29;
  }
}

// Format a multi-day range "Mon DD-DD" (same month) or "Mon DD-Mon DD"
// (cross-month) from already-parsed start/end Y/M/D. The caller has ALREADY
// applied decCalendarDay() to the end for all-day events, so `ed` is the
// event's true last calendar day. Mirrors extractMonthDay()'s "Mon DD" style
// so a range reads as a natural extension of the single-day label, not a
// different format. Worst case "Aug 31-Sep 30" = 12 chars at size 2 = 144px,
// inside the row's ~200px budget (the time text is dropped on multi-day, see
// drawAgendaPage(), so the date owns the full row width).
static void formatDayRange(int sm, int sd, int em, int ed, char* out, size_t n) {
  if (sm >= 1 && sm <= 12 && em >= 1 && em <= 12 && !(sm == em && sd == ed)) {
    if (sm == em) snprintf(out, n, "%s %d-%d", MONTH3[sm - 1], sd, ed);
    else          snprintf(out, n, "%s %d-%s %d", MONTH3[sm - 1], sd, MONTH3[em - 1], ed);
  } else {
    strlcpy(out, "", n);  // malformed -> caller falls back to single-day label
  }
}

// `night` swaps the clear-sky sun for a crescent moon. Defaulted false so the
// 3-day forecast rows keep calling this unchanged: is_day describes RIGHT NOW,
// so putting a moon on tomorrow's row would be asserting something the API
// never said. Only the current-conditions call passes it.
static void drawWeatherIcon(Arduino_GFX* gfx, int cx, int cy, WxCat cat,
                            bool night = false) {
  const uint8_t* mask;
  uint16_t color;
  switch (cat) {
    case WX_CLEAR:
      if (night) { mask = kWxIconMoon;  color = C_MOON; }
      else       { mask = kWxIconClear; color = C_SUN;  }
      break;
    case WX_CLOUD: mask = kWxIconCloud; color = C_SKY;    break;
    case WX_FOG:   mask = kWxIconFog;   color = C_DIM;    break;
    case WX_RAIN:  mask = kWxIconRain;  color = C_SKY;    break;
    case WX_SNOW:  mask = kWxIconSnow;  color = C_WHITE;  break;
    case WX_STORM: mask = kWxIconStorm; color = C_STORM;  break;
    case WX_UNKNOWN:
    default:
      gfx->drawCircle(cx, cy, WX_ICON_SIZE * 3 / 10, C_DIM);
      gfx->setTextSize(3);
      gfx->setTextColor(C_DIM);
      gfx->setCursor(cx - 6, cy - 12);
      gfx->print("?");
      return;
  }
  gfx->drawBitmap(cx - WX_ICON_SIZE / 2, cy - WX_ICON_SIZE / 2, mask, WX_ICON_SIZE, WX_ICON_SIZE, color);
}

// ---- render (3 independent modes, each its own carousel entry) -------------
// Agenda reuses the gray card panel look from UsageMode.cpp's drawMeter()
// (fillRoundRect at x=8, w=224, radius 8, C_PANEL) per explicit request --
// "steal that gray frame" -- one card per upcoming event, up to
// EVENTS_PER_PAGE stacked on one screen exactly like the 5h/7d meter cards.
// With CAL_MAX_EVENTS raised to 6, events 4-6 get their own carousel entry
// (CalendarAgendaMode2, "page" 1 here) rather than an internal auto-flip
// timer within this mode -- see CalendarMode.h's header comment for why
// that first attempt (a PAGE_DWELL_MS timer) didn't reliably show page 2 at
// all (needed PAGE_DWELL_MS < the carousel's own carouselSec, not
// guaranteed) and was replaced with a real second mode instead.
#define EVENTS_PER_PAGE 3

// Minutes from `now` until a single-day TIMED event's displayed start ("HH:MM", the same wall
// clock the card shows), for an event today or tomorrow; a large sentinel (never "soon") when it
// is an all-day/date-only event, on another day, or the clock is unsynced. Compared on the
// displayed wall-clock minutes on purpose: the card prints the event's own HH:MM, so "soon" must
// agree with what the owner reads. Tomorrow counts so 00:15 at 23:30 still highlights.
// Known, accepted limits (pre-flash audit): on a DST change night "tomorrow" is 1380/1500 real
// minutes away, not 1440, so the highlight can be up to an hour early/late that one night (the
// owner's location has no DST); and a backward NTP step can repeat a wall-clock minute, which
// skips one repaint tick and self-heals on the next minute.
static const int kAgendaFar = 100000;
// Same contract as agendaMinutesToStart() but for ev.end: minutes until the
// event's end (negative once it has ended). Only meaningful when hasEnd.
static int agendaMinutesToEnd(const CalendarEventItem& ev, const struct tm& now, bool haveNow,
                              const struct tm& tomorrow, bool haveTomorrow) {
  if (!haveNow || ev.allDay || !ev.hasEnd) return kAgendaFar;
  if (strlen(ev.end) < 16 || ev.end[10] != 'T') return kAgendaFar;
  const char* t = ev.end + 11;
  if (t[0] < '0' || t[0] > '2' || t[1] < '0' || t[1] > '9' || (t[0] == '2' && t[1] > '3') ||
      t[2] != ':' || t[3] < '0' || t[3] > '5' || t[4] < '0' || t[4] > '9') return kAgendaFar;
  const int evMin = ((t[0] - '0') * 10 + (t[1] - '0')) * 60 + (t[3] - '0') * 10 + (t[4] - '0');
  int dayOff;
  if (isSameLocalDay(ev.end, now)) dayOff = 0;
  else if (haveTomorrow && isSameLocalDay(ev.end, tomorrow)) dayOff = 1;
  else return kAgendaFar;
  return dayOff * 1440 + evMin - (now.tm_hour * 60 + now.tm_min);
}
static int agendaMinutesToStart(const CalendarEventItem& ev, const struct tm& now, bool haveNow,
                                const struct tm& tomorrow, bool haveTomorrow) {
  if (!haveNow || ev.allDay) return kAgendaFar;
  if (strlen(ev.start) < 16 || ev.start[10] != 'T') return kAgendaFar;   // date-only, no time
  const char* t = ev.start + 11;
  if (t[0] < '0' || t[0] > '2' || t[1] < '0' || t[1] > '9' || (t[0] == '2' && t[1] > '3') ||
      t[2] != ':' || t[3] < '0' || t[3] > '5' || t[4] < '0' || t[4] > '9') return kAgendaFar;
  int evMin = ((t[0] - '0') * 10 + (t[1] - '0')) * 60 + (t[3] - '0') * 10 + (t[4] - '0');
  int dayOff;
  if (isSameLocalDay(ev.start, now)) dayOff = 0;
  else if (haveTomorrow && isSameLocalDay(ev.start, tomorrow)) dayOff = 1;
  else return kAgendaFar;
  return dayOff * 1440 + evMin - (now.tm_hour * 60 + now.tm_min);
}

// Bell for "starts within the hour": 7x7 cells drawn at 2px = 14x14, the grain and height of the
// size-2 text beside it. Bytes in PROGMEM, read with pgm_read_byte only (bit 6 = leftmost cell).
static const uint8_t kAgendaBell[7] PROGMEM = { 0x08, 0x1C, 0x3E, 0x3E, 0x3E, 0x7F, 0x1C };
static void drawAgendaBell(Arduino_GFX* gfx, int x, int y) {
  for (int r = 0; r < 7; r++) {
    const uint8_t bits = pgm_read_byte(&kAgendaBell[r]);
    for (int c = 0; c < 7; c++)
      if (bits & (0x40 >> c)) gfx->fillRect(x + c * 2, y + r * 2, 2, 2, C_YELLOW);
  }
}

static void drawAgendaPage(Arduino_GFX* gfx, const Settings& s, const CalendarEvent& c, uint8_t page) {
  gfx->fillScreen(C_BLACK);
  const int x = 8, w = 224;
  bool connected = c.valid;
  uint8_t total = connected ? c.count : 0;

  if (total == 0) {
    const int top = 20, h = 200;
    gfx->fillRoundRect(x, top, w, h, 8, C_PANEL);
    gfx->setTextSize(2);
    gfx->setTextColor(C_DIM, C_PANEL);
    gfx->setCursor(x + 14, top + 12);
    gfx->print(connected ? "NEXT EVENT" : "CALENDAR");
    gfx->setTextSize(3);
    gfx->setTextColor(C_DIM, C_PANEL);
    gfx->setCursor(x + 14, top + 90);
    gfx->print(connected ? "No events" : "No data");
    return;
  }

  uint8_t startIdx = page * EVENTS_PER_PAGE;
  if (startIdx >= total) startIdx = 0;   // stale page index after a shrinking push
  uint8_t n = total - startIdx;
  if (n > EVENTS_PER_PAGE) n = EVENTS_PER_PAGE;

  struct tm now;
  bool haveNow = clockNow(now);
  struct tm tomorrow = {};
  bool haveTomorrow = false;
  if (haveNow) {
    tomorrow = now;
    tomorrow.tm_mday++;
    tomorrow.tm_hour = 12;
    tomorrow.tm_isdst = -1;
    haveTomorrow = mktime(&tomorrow) != (time_t)-1;
  }

  const int top0 = 6, gap = 6, bottom = 234;
  const int h = (bottom - top0 - gap * (n - 1)) / n;
  for (uint8_t i = 0; i < n; i++) {
    int top = top0 + i * (h + gap);
    gfx->fillRoundRect(x, top, w, h, 8, C_PANEL);

    const CalendarEventItem& ev = c.items[startIdx + i];
    // Date/time text tints to the source Google Calendar's own color when
    // the daemon sent one (multiple calendars merged into one agenda --
    // this is how you tell which calendar an event came from at a
    // glance), falling back to the existing fixed accent otherwise. A
    // device-local override (Settings::calendar.ids/colorIds, set in the
    // web UI) wins over both when configured for this event's calendar --
    // purely a display choice this device makes, never written back to
    // Google.
    uint16_t eventColor = ev.hasColor ? ev.color : C_ACCENT;
    uint16_t overrideColor;
    if (calOverrideColor(s, ev.calId, &overrideColor)) eventColor = overrideColor;

    // Date, left-aligned: "Today" or "Tomorrow" for the device's local date,
    // otherwise a weekday prefix and "Mon DD". Multiple LOCAL calendar
    // days (start and effective-last-day differ on Y/M/D), the label becomes
    // a compact range "Mon DD-DD" instead. An event that merely starts today
    // but runs into tomorrow is NOT shown as "Today" -- that would imply a
    // single day -- so the explicit range wins over the "Today" shortcut
    // whenever multiDay is set.
    //
    // All-day events ship Google's EXCLUSIVE end date (a 1-day all-day event
    // on Aug 6 arrives as end="2026-08-07"), so the real last day is one day
    // earlier -- decCalendarDay() corrects that BEFORE the compare/format, or
    // every single-day all-day event would render as a bogus "Aug 6-7" span.
    // Timed events' end is not exclusive -- used as-is. This is the ONLY place
    // the adjustment is applied (the stored `end` field stays raw, see
    // CalendarData.h), done once here at render time.
    char dateBuf[16];
    bool relativeDay = false;
    bool multiDay = false;
    int sy = 0, sm = 0, sd = 0, ey = 0, em = 0, ed = 0;
    if (ev.hasEnd && parseIsoDate(ev.start, sy, sm, sd) && parseIsoDate(ev.end, ey, em, ed)) {
      if (ev.allDay) decCalendarDay(ey, em, ed);
      if (!(sy == ey && sm == em && sd == ed)) {
        char rangeBuf[16];
        formatDayRange(sm, sd, em, ed, rangeBuf, sizeof(rangeBuf));
        if (rangeBuf[0]) { multiDay = true; strlcpy(dateBuf, rangeBuf, sizeof(dateBuf)); }
      }
    }
    if (!multiDay) {
      if (haveNow && isSameLocalDay(ev.start, now)) {
        strlcpy(dateBuf, "Today", sizeof(dateBuf));
        relativeDay = true;
      } else if (haveTomorrow && isSameLocalDay(ev.start, tomorrow)) {
        strlcpy(dateBuf, "Tomorrow", sizeof(dateBuf));
        relativeDay = true;
      } else extractMonthDay(ev.start, dateBuf, sizeof(dateBuf));
    }
    // "Starts within the hour" (0 <= minutes < 60): the bell is always drawn (below, beside the
    // time); the 1px frame follows the web-UI checkbox. Multi-day events carry no time label,
    // so they never qualify.
    const int minsToStart = multiDay ? kAgendaFar
                                     : agendaMinutesToStart(ev, now, haveNow, tomorrow, haveTomorrow);
// "Soon" = starts within the hour, and now also STAYS on while the event runs
// (owner 2026-10-26: persist through the event), clearing at the end. An event
// without a parseable end keeps the old pre-start-only behaviour.
    const int minsToEnd = agendaMinutesToEnd(ev, now, haveNow, tomorrow, haveTomorrow);
    const bool soon = (minsToStart >= 0 && minsToStart < 60) ||
                      (minsToStart < 0 && minsToEnd > 0);
    if (soon && s.calendar.soonFrame) gfx->drawRoundRect(x, top, w, h, 8, C_FRAME);
    gfx->setTextSize(2);
    gfx->setTextColor(eventColor, C_PANEL);
    const int headerY = top + 8;
    int dateX = x + 12;
    const char weekday = calendarStartWeekday(ev.start);
    if (s.calendar.showWeekday && weekday && !relativeDay) {
      static const char* const labels[] = {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"};
      static const char codes[] = "UMTWRFS";
      const char* day = strchr(codes, weekday);
      gfx->fillCircle(dateX + 31, headerY + 7, 3, C_YELLOW);
      gfx->setCursor(dateX, headerY);
      gfx->print(labels[day - codes]);
      dateX += 42;  // Reserve the same weekday/date slot for every label.
    }
    gfx->setCursor(dateX, headerY);
    // Keep month/day spaces narrower than the weekday/date separator.
    int dateEndX = dateX;
    char* part = dateBuf;
    char* space;
    while ((space = strchr(part, ' '))) {
      *space = '\0';
      gfx->print(part);
      dateEndX += (int)strlen(part) * 12 + 6;
      gfx->setCursor(dateEndX, headerY);
      part = space + 1;
    }
    gfx->print(part);
    dateEndX += (int)strlen(part) * 12;

    // Only single-day timed events need a time label. All-day and multi-day
    // events leave the date and weekday alone on this row.
    if (!ev.allDay && !multiDay) {
      char timeBuf[8];
      extractTimeHHMM(ev.start, timeBuf, sizeof(timeBuf));
      int timeX = x + w - 12 - (int)strlen(timeBuf) * 12;
      if (timeX - dateEndX >= 12) {  // Keep one glyph width between date and time.
        gfx->setTextColor(eventColor, C_PANEL);
        gfx->setCursor(timeX, headerY);
        gfx->print(timeBuf);
        // bell in the free gap left of the time (6px clear of it), only when it fits clear of
        // the date text too; the frame (if on) still marks the card either way
        const int bellX = timeX - 6 - 14;
        if (soon && bellX - dateEndX >= 6) drawAgendaBell(gfx, bellX, headerY);
      }
    }

    // Card usable width is w-24 (12px margin each side) = 200px; size-2 glyphs
    // are 12px wide, so 16 chars is the hard ceiling before writing past the
    // card's right edge -- was 20, overflowed the frame border.
    char titleBuf[24];
    truncateDots(ev.summary, titleBuf, sizeof(titleBuf), 16);
    gfx->setTextSize(2);
    gfx->setTextColor(C_WHITE, C_PANEL);
    gfx->setCursor(x + 12, top + h - 32);
    gfx->print(titleBuf);
  }
}

// ---- 30s-push flicker fix -----------------------------------------------
// The daemon pushes a full weather snapshot every ~30 s and every push does
// g_weather.renderGen++ (CalendarClient.cpp), so the old
// `renderGen != wxRenderedOk_` dirty test made each weather page repaint
// wholesale twice a minute even when the pushed values were bit-identical --
// on the real panel that reads as constant flashing. Each page now keeps an
// FNV-1a 32-bit signature over exactly the fields that page DRAWS (plus the
// state flags its drawing branches on) and repaints only when the signature
// moves; begin()/invalidate() still force one repaint via needRender_.
// Hashed field-by-field, never over the struct: no pointers, no padding, and
// a change in fields this page never draws doesn't force its repaint.
// Floats are hashed at display precision (same clamp/round the renderer
// applies) so sub-degree daemon jitter doesn't repaint unchanged pixels.
static const uint32_t kFnvBasis = 2166136261u;
static uint32_t sigByte(uint32_t h, uint8_t b) { return (h ^ b) * 16777619u; }
static uint32_t sigStr(uint32_t h, const char* s) {
  while (*s) h = sigByte(h, (uint8_t)*s++);
  return sigByte(h, 0);   // terminator: "1" must hash differently from "10"
}
static uint32_t sigInt(uint32_t h, int v) {
  uint32_t u = (uint32_t)v;
  for (int i = 0; i < 4; i++) h = sigByte(h, (uint8_t)(u >> (i * 8)));
  return h;
}
static uint32_t sigBool(uint32_t h, bool b) { return sigByte(h, b ? 1 : 0); }
// Clamp+round a daemon float EXACTLY the way drawWeatherPage displays it, so
// the hash tracks what's on screen, not raw float bits (a 30.4 -> 30.6 push
// paints identical pixels and must not repaint).
static int wxSigTemp(float t) { return (int)lroundf(constrain(t, -99.0f, 199.0f)); }
static int wxSigUv(float u)   { return (int)lroundf(constrain(u, 0.0f, 20.0f)); }
static int wxSigPm(float p)   { return (int)lroundf(constrain(p, 0.0f, 999.9f) * 10.0f); }  // 0.1 steps = the format's own precision
// Precip/AQI post-clamp exactly as the rows draw them (negative precip =
// "not drawn at all", which is itself part of the page's look).
static int wxSigPrecip(int p) { return p >= 0 ? (p > 100 ? 100 : p) : -1; }
static int wxSigAqi(const int& a, bool has) { return has ? (a < 0 ? 0 : (a > 500 ? 500 : a)) : 0; }

// current-conditions page: every field drawWeatherPage() branches on or
// prints (header city, icon, condition+UV row, temp, rain, AQI(+now),
// PM 2.5). Settings-driven text (place/lat/lon) is NOT hashed: a settings
// save calls invalidate(), which forces one repaint anyway.
static uint32_t weatherPageSig(const WeatherData& w, bool aqiModel) {
  uint32_t h = kFnvBasis;
  h = sigBool(h, w.valid); h = sigBool(h, w.forecastError); h = sigBool(h, w.aqError);
  h = sigStr(h, w.hasCity ? w.city : "");
  h = sigBool(h, w.hasTemp);        h = sigInt(h, wxSigTemp(w.tempC));
  h = sigBool(h, w.hasPrecip);      h = sigInt(h, w.precipPct);
  h = sigBool(h, w.hasWeatherCode); h = sigInt(h, w.weatherCode);
  h = sigBool(h, w.hasUvIndex);     h = sigInt(h, wxSigUv(w.uvIndex));
  h = sigBool(h, w.hasIsDay);       h = sigBool(h, w.isDay);
  h = sigBool(h, w.hasAqi);         h = sigInt(h, wxSigAqi(w.aqi, w.hasAqi));
  // The parenthetical "now" AQI: hash the value actually drawn (the source picked in the web UI,
  // AqiSource.h), so a change in either per-source value repaints only when it is the one shown.
  { int an = 0; bool han = aqiPickNow(aqiModel, w.hasAqiWaqi, w.aqiWaqi, w.hasAqiOpenMeteo, w.aqiOpenMeteo,
                                      w.hasAqiNow, w.aqiNow, &an);
    h = sigBool(h, han);            h = sigInt(h, han ? an : 0); }
  h = sigBool(h, w.hasPm25);        h = sigInt(h, wxSigPm(w.pm25));
  h = sigBool(h, w.hasForecast);
  return h;
}

// ---- indoor condition page (owner 2026-12-05): the current-conditions page's
// skeleton over the indoor fields. House icon instead of a sky condition (an
// indoor reading has no WMO code); AQI band word where the condition sits;
static int  wxTempOut(int degC, bool fahrenheit);   // defined below (weather temp helpers)
static char wxTempUnitChar(bool fahrenheit);
// lux where UVI sits (no standard severity chart for lux/luma, so C_DIM --
// silverorange's source is webcam luma 0-255, not lux; the row shows the raw
// number either way, deliberately unconverted); humidity where rain sits;
// indoor AQI and PM 2.5 rows where the outdoor pair sits.
static uint16_t indoorAqiColor(int a) {
  return (a <= 50)  ? C_AQI_GOOD :
         (a <= 100) ? C_AQI_MODERATE :
         (a <= 150) ? C_AQI_SENSITIVE :
         (a <= 200) ? C_AQI_UNHEALTHY :
         (a <= 300) ? C_AQI_VERY_UNHEALTHY : C_AQI_HAZARDOUS;
}
static const char* indoorAqiWord(int a) {
  // Same 6 bands as indoorAqiColor() -- the word and its color must not
  // disagree (the 5-word set shifted meaning for 101..300; audit finding).
  return (a <= 50)  ? "Good" :
         (a <= 100) ? "Moderate" :
         (a <= 150) ? "Sensitive" :
         (a <= 200) ? "Unhealthy" :
         (a <= 300) ? "Very Unhealthy" : "Hazardous";
}
// Short word set + per-segment gfxFitSize: the two-segment row (word + lux)
// hand-centres exactly like the condition+UVI row above, but the worst cases
// ("V.Unhealthy" 11 chars, "Lux 99999" 9 chars) would overflow one size-2 row,
// so each segment gets its own pixel budget and shrinks before it clips.
static void drawIndoorPage(Arduino_GFX* gfx, const WeatherData& w, const Settings& s) {
  gfx->fillScreen(C_BLACK);
  drawRow(gfx, 10, 2, C_DIM, "INDOOR");
  bool any = w.hasIndoorTempC || w.hasIndoorHum || w.hasIndoorAqi ||
             w.hasIndoorPm25 || w.hasIndoorLux;
  gfx->drawBitmap(120 - WX_ICON_SIZE / 2, 54 - WX_ICON_SIZE / 2, kWxIconHouse,
                  WX_ICON_SIZE, WX_ICON_SIZE, C_DIM);
  if (!any) {
    gfxDrawCentered("waiting for daemon", 130, 1, C_DIM);
    return;
  }
  // Condition row: band word (its severity color) + " Lux N" (C_DIM). Both
  // segments drawn from one shared start x -- drawRowCentered() is single-color.
  char word[16] = "";
  uint16_t wordColor = C_DIM;
  if (w.hasIndoorAqi) {
    int a = w.indoorAqi; if (a < 0) a = 0; if (a > 500) a = 500;
    strlcpy(word, indoorAqiWord(a), sizeof(word));
    wordColor = indoorAqiColor(a);
  } else {
    strlcpy(word, "--", sizeof(word));
  }
  char luxBuf[12] = "";
  if (w.hasIndoorLux) {
    // Same UB guard as every other daemon float on these pages.
    float l = constrain(w.indoorLux, 0.0f, 100000.0f);
    // Round with lroundf and print %d -- printf's %.0f rounds half-to-EVEN,
    // the sig hashes lroundf (half-away), and the two disagreed on .5 values:
    // pixels showed "2" while the sig hashed 3, so a 2.5 -> 2.6 push looked
    // unchanged and the row stuck (pre-flash audit finding).
    snprintf(luxBuf, sizeof(luxBuf), " Lux %d", (int)lroundf(l));
  }
  uint8_t wordSz = gfxFitSize(word, 130, 2);
  uint8_t luxSz  = luxBuf[0] ? gfxFitSize(luxBuf, 90, 2) : 2;
  int wordW = gfxTextW(word, wordSz);
  int luxW  = luxBuf[0] ? gfxTextW(luxBuf, luxSz) : 0;
  int x = 120 - (wordW + luxW) / 2;
  if (x < 0) x = 0;
  gfx->setTextSize(wordSz);
  gfx->setTextColor(wordColor);
  gfx->setCursor(x, 80);
  gfx->print(word);
  if (luxBuf[0]) {
    gfx->setTextSize(luxSz);
    gfx->setTextColor(C_DIM);
    gfx->setCursor(x + wordW, 80);
    gfx->print(luxBuf);
  }

  // Temp: same unit setting and guards as the outdoor page's big temp.
  char tempPart[8] = "--";
  if (w.hasIndoorTempC) {
    float tC = constrain(w.indoorTempC, -99.0f, 199.0f);
    snprintf(tempPart, sizeof(tempPart), "%d\xF8%c",
             wxTempOut((int)lroundf(tC), s.calendar.tempF), wxTempUnitChar(s.calendar.tempF));
  }
  drawRow(gfx, 116, 3, w.hasIndoorTempC ? C_WHITE : C_DIM, tempPart);

  // Humidity: mirrors the rain row's slot and color.
  char hum[16] = "-- RH";
  if (w.hasIndoorHum) {
    int h = (int)lroundf(constrain(w.indoorHum, 0.0f, 100.0f));
    snprintf(hum, sizeof(hum), "%d%% RH", h);
  }
  drawRow(gfx, 148, 3, w.hasIndoorHum ? C_SKY : C_DIM, hum);

  // Indoor AQI: home_aqi's own US-AQI figure (read_sensor.py, classic EPA
  // breakpoints) -- same ladder as the outdoor row.
  char aqiBuf[16] = "AQI --";
  uint16_t aqiColor = C_DIM;
  if (w.hasIndoorAqi) {
    int a = w.indoorAqi; if (a < 0) a = 0; if (a > 500) a = 500;
    snprintf(aqiBuf, sizeof(aqiBuf), "AQI %d", a);
    aqiColor = indoorAqiColor(a);
  }
  drawRow(gfx, 180, 3, aqiColor, aqiBuf);

  // PM 2.5: mirrors the outdoor row's slot, format and C_DIM (its own severity
  // already colors the word row; repeating it here would read as two scales).
  char pm[24] = "PM 2.5 --";
  if (w.hasIndoorPm25) {
    float pm25c = constrain(w.indoorPm25, 0.0f, 999.9f);
    char pmVal[10];
    if (fabsf(pm25c - roundf(pm25c)) < 0.05f)
      snprintf(pmVal, sizeof(pmVal), "%d", (int)lroundf(pm25c));
    else
      snprintf(pmVal, sizeof(pmVal), "%.1f", pm25c);
    snprintf(pm, sizeof(pm), "PM 2.5 %s\xE6g/m3", pmVal);
  }
  drawRow(gfx, 212, gfxFitSize(pm, 226, 2), C_DIM, pm);
}

// Everything drawIndoorPage() branches on or prints. Same display-precision
// hashing rule as weatherPageSig: a 30 s push with unchanged values must not
// repaint.
static uint32_t indoorPageSig(const WeatherData& w) {
  uint32_t h = kFnvBasis;
  h = sigBool(h, w.hasIndoorTempC); h = sigInt(h, wxSigTemp(w.indoorTempC));
  h = sigBool(h, w.hasIndoorHum);   h = sigInt(h, (int)lroundf(constrain(w.indoorHum, 0.0f, 100.0f)));
  h = sigBool(h, w.hasIndoorAqi);   h = sigInt(h, wxSigAqi(w.indoorAqi, w.hasIndoorAqi));
  h = sigBool(h, w.hasIndoorPm25);  h = sigInt(h, wxSigPm(w.indoorPm25));
  h = sigBool(h, w.hasIndoorLux);   h = sigInt(h, (int)lroundf(constrain(w.indoorLux, 0.0f, 100000.0f)));
  return h;
}

// Which source the forecast/hourly AQI cells show (web-UI "Outdoor AQI source"), refreshed by each forecast
// page's service() before it hashes or draws. WAQI selected = WAQI's daily forecast or a dash; see
// AqiSource.h aqiPickFc.
static bool g_fcPreferModel = false;
static inline bool hourAqiShown(const HourFc& r, int* out) {
  return aqiPickFc(g_fcPreferModel, r.hasAqi, r.aqi, r.srcAware, r.hasAqiW, r.aqiW, out);
}
static inline bool dayAqiShown(const ForecastDay& d, int* out) {
  return aqiPickFc(g_fcPreferModel, d.hasAqi, d.aqi, d.srcAware, d.hasAqiW, d.aqiW, out);
}

// hourly page: hcCount + the rows drawHourlyPage() prints (the empty-page
// branch flips on hcCount, isDay/hasIsDay pick sun vs moon per row).
static uint32_t hourlyPageSig(const WeatherData& w) {
  uint32_t h = kFnvBasis;
  h = sigBool(h, w.valid); h = sigBool(h, w.forecastError); h = sigBool(h, w.aqError);
  h = sigBool(h, w.hasHourly);
  h = sigInt(h, w.hcCount);
  for (uint8_t i = 0; i < w.hcCount && i < WX_HR_DAYS; i++) {
    const HourFc& r = w.hc[i];
    h = sigStr(h, r.time);
    h = sigInt(h, r.code);
    h = sigInt(h, r.temp < -99 ? -99 : (r.temp > 199 ? 199 : r.temp));
    h = sigInt(h, wxSigPrecip(r.precip));
    { int a = 0; const bool ha = hourAqiShown(r, &a); h = sigBool(h, ha); h = sigInt(h, ha ? a : 0); }
    h = sigBool(h, r.isDay); h = sigBool(h, r.hasIsDay);
  }
  return h;
}

// 3-day forecast page: fcCount + the per-day fields drawForecastPage()
// prints (the empty-page branch flips on fcCount, hasAqi flips the AQI
// row's "--" placeholder).
static uint32_t forecastPageSig(const WeatherData& w) {
  uint32_t h = kFnvBasis;
  h = sigBool(h, w.valid); h = sigBool(h, w.forecastError); h = sigBool(h, w.aqError);
  h = sigBool(h, w.hasForecast);
  h = sigInt(h, w.fcCount);
  for (uint8_t i = 0; i < w.fcCount && i < WX_FC_DAYS; i++) {
    const ForecastDay& d = w.fc[i];
    h = sigStr(h, d.day);
    h = sigInt(h, d.code);
    h = sigInt(h, d.hi < -99 ? -99 : (d.hi > 199 ? 199 : d.hi));
    h = sigInt(h, d.lo < -99 ? -99 : (d.lo > 199 ? 199 : d.lo));
    h = sigInt(h, wxSigPrecip(d.precip));
    { int a = 0; const bool ha = dayAqiShown(d, &a); h = sigBool(h, ha); h = sigInt(h, ha ? a : 0); }
  }
  return h;
}

// Combined weather + air quality on one screen (was 2 separate sub-pages,
// lumped together per explicit request). Compact layout to fit both in the
// 240px screen height: label, smaller icon, temp+rain on one line, then
// AQI + PM2.5.
// Local copy of CalendarClient.cpp's filter (that one is file-static). The
// renderer is a CP437 path: a UTF-8 label from the browser's reverse-geocode
// ("Munchen", Thai localities) draws as garbage glyphs, and truncating by bytes
// can split a multi-byte sequence.
static void wxAsciiOnly(const char* in, char* out, size_t outCap) {
  size_t o = 0;
  for (const char* p = in; *p && o + 1 < outCap; p++) {
    unsigned char c = (unsigned char)*p;
    if (c >= 0x20 && c < 0x7F) out[o++] = (char)c;
  }
  out[o] = 0;
}

// ---- temp unit
// Temperature unit conversion for the whole weather set (current, 3-day and hourly). The daemon
// always pushes Celsius (Open-Meteo is asked for celsius; the wire format is unchanged), so the
// unit's own setting converts at draw time. Same rounding band as Open-Meteo's own fahrenheit
// output (27.4 C -> 81.3 -> 81), so the two agree after the daemon's rounding.
static int wxTempOut(int degC, bool fahrenheit) {
  if (!fahrenheit) return degC;
  return (int)lroundf(degC * 1.8f + 32.0f);
}

static char wxTempUnitChar(bool fahrenheit) { return fahrenheit ? 'F' : 'C'; }
// ---- end temp unit


static void drawWeatherPage(Arduino_GFX* gfx, const WeatherData& w, const Settings& s) {
  gfx->fillScreen(C_BLACK);
  // City name doubles as the page header -- the weather/AQI content below
  // already makes clear what kind of page this is, so a separate "WEATHER"
  // label is redundant once a city is known. Falls back to "WEATHER" only
  // when no city has arrived yet (e.g. daemon not yet updated/restarted).
  // City is reverse-geocoded by the daemon (same free lookup the web UI's
  // "Use my location" button already does) -- truncated to fit, not sent
  // through any AI/LLM abbreviation (would add cost/latency for a string
  // that barely ever changes).
  // Precedence, most specific first. `place` is the user's own label, set in
  // the web UI (and auto-filled by the browser's reverse-geocode), so it is the
  // only source a daemonless unit can have -- without it such a unit showed the
  // literal "WEATHER" forever. Coordinates beat that generic word: they at least
  // say WHERE the numbers are from.
  {
    char hdr[20];
    if (s.calendar.place.length()) {
      // Sanitize like the pushed city does. `place` can be auto-filled by the
      // browser's reverse-geocode, so "Munchen" or a Thai locality arrives as
      // UTF-8 -- and this renderer is a CP437 path, where those bytes become
      // garbage glyphs and a byte truncation can split a sequence mid-character.
      char clean[24];
      wxAsciiOnly(s.calendar.place.c_str(), clean, sizeof(clean));
      truncateDots(clean, hdr, sizeof(hdr), 18);
    } else if (w.hasCity) {
      truncateDots(w.city, hdr, sizeof(hdr), 18);
    } else if (s.calendar.lat != 0.0f || s.calendar.lon != 0.0f) {
      snprintf(hdr, sizeof(hdr), "%.2f%c %.2f%c",
               fabsf(s.calendar.lat), s.calendar.lat < 0 ? 'S' : 'N',
               fabsf(s.calendar.lon), s.calendar.lon < 0 ? 'W' : 'E');
    } else {
      strlcpy(hdr, "WEATHER", sizeof(hdr));
    }
    drawRow(gfx, 10, 2, C_DIM, hdr);
  }

  // Location never set: say so. The web UI claims this screen prompts for it
  // (webui.h), but nothing here ever tested the coordinates -- a new owner just
  // saw empty placeholders and had no way to know what was missing.
  // Only when there is genuinely nothing to show. A daemon-fed unit can have
  // lat/lon left at 0,0 and still receive perfectly good pushed readings --
  // gating on coordinates alone replaced live data with a setup prompt.
  if (s.calendar.lat == 0.0f && s.calendar.lon == 0.0f &&
      // Every has* flag, not a subset: weatherApply() accepts a push carrying
      // only uvIndex or only aqiNow, and omitting those two let the setup prompt
      // replace a live reading the device actually had.
      !w.hasTemp && !w.hasPrecip && !w.hasWeatherCode && !w.hasAqi && !w.hasPm25 &&
      !w.hasUvIndex && !w.hasAqiNow && !w.hasForecast) {
    gfxDrawCentered("SET LOCATION", 100, 2, C_YELLOW);
    gfxDrawCentered("web UI -> Calendar", 130, 1, C_DIM);
    return;
  }

  bool wxOk = w.hasTemp || w.hasPrecip;
  WxCat cat = wxCategory(w.weatherCode, w.hasWeatherCode);
  // Night only when the daemon actually said so. hasIsDay false (older daemon,
  // or the forecast half of the fetch failed) keeps the sun.
  drawWeatherIcon(gfx, 120, 54, wxOk ? cat : WX_UNKNOWN,
                  w.hasIsDay && !w.isDay);

  // Current-condition word + raw WMO code, centered directly under the icon
  // (icon bottom is cy=54 + WX_ICON_SIZE/2=20 = 74). Independent of rain
  // probability below -- e.g. "Clear" above "Rain 60%" is a real, expected
  // combination from Open-Meteo's separate weather_code/
  // precipitation_probability fields, not a bug.
  char cond[20] = "--";
  const char* heavy = wxHeavy(w.weatherCode, w.hasWeatherCode) ? "+" : "";
  if (wxOk && w.hasWeatherCode) snprintf(cond, sizeof(cond), "%s%s (%d)", wxLabel(cat), heavy, w.weatherCode);
  else if (wxOk) snprintf(cond, sizeof(cond), "%s%s", wxLabel(cat), heavy);

  // UVI shares the condition row (same size 2, centered) rather than the
  // temp row or a row of its own -- the page is already floor-to-ceiling
  // packed (PM 2.5 row ends at y=228 on a 240px panel). Drawn as a second
  // segment, not appended into cond's own string, so it keeps its own
  // EPA/WHO-chart severity color (C_UV_*, the exact reference chart's
  // saturated values, not a reuse of C_AQI_*'s muted palette) independent
  // of the condition text's C_DIM. Centered as one unit: total width
  // computed first, then both segments drawn from that shared start x --
  // drawRowCentered() only supports a single color, so this is done by
  // hand instead. Worst case: cond max "Cloudy (99)" (11 chars, 132px at
  // size 2) + uvBuf max " UVI 20" (7 chars, 84px) = 216px, inside the
  // 226px budget (240px screen, drawRow's real x=14 origin, not assumed).
  char uvBuf[10] = "";
  uint16_t uvColor = C_DIM;
  if (w.hasUvIndex) {
    // Same UB guard as tempC/pm25: constrain() before lroundf(), since
    // uvIndex is equally an unvalidated daemon push.
    int uv = (int)lroundf(constrain(w.uvIndex, 0.0f, 20.0f));
    snprintf(uvBuf, sizeof(uvBuf), " UVI %d", uv);
    uvColor = (uv <= 1)  ? C_UV_0_1 :
              (uv == 2) ? C_UV_2 :
              (uv == 3) ? C_UV_3 :
              (uv == 4) ? C_UV_4 :
              (uv == 5) ? C_UV_5 :
              (uv == 6) ? C_UV_6 :
              (uv == 7) ? C_UV_7 :
              (uv == 8) ? C_UV_8 :
              (uv == 9) ? C_UV_9 :
              (uv == 10) ? C_UV_10 : C_UV_11PLUS;
  }
  int condW = gfxTextW(cond, 2);
  int uvW = uvBuf[0] ? gfxTextW(uvBuf, 2) : 0;
  int condRowX = 120 - (condW + uvW) / 2;
  if (condRowX < 0) condRowX = 0;
  gfx->setTextSize(2);
  gfx->setTextColor(C_DIM);
  gfx->setCursor(condRowX, 80);
  gfx->print(cond);
  if (uvBuf[0]) {
    gfx->setTextColor(uvColor);
    gfx->setCursor(condRowX + condW, 80);
    gfx->print(uvBuf);
  }

  char tempPart[8] = "--";
  // Degree sign is 0xF8 in this font's glyph table (CP437 layout, not
  // Latin-1/0xB0 -- verified by rendering the actual glyph bitmap before
  // trusting the byte value).
  // constrain() before lroundf(): tempC comes straight from a daemon push
  // with no range validation upstream (weatherApply()/CalendarClient.cpp),
  // and (int)lroundf() on an extreme/non-finite float (e.g. a malformed or
  // malicious POST /api/weather {"tempC":1e10}, unauthenticated by default
  // with no secret key set) is undefined behavior on this platform, not
  // just a display glitch -- clamp first so the cast is always well-defined.
  if (w.hasTemp) {
    float tC = constrain(w.tempC, -99.0f, 199.0f);
    snprintf(tempPart, sizeof(tempPart), "%d\xF8%c", wxTempOut((int)lroundf(tC), s.calendar.tempF), wxTempUnitChar(s.calendar.tempF));
  }
  drawRow(gfx, 116, 3, wxOk ? C_WHITE : C_DIM, tempPart);

  char p[16] = "Rain --";
  if (w.hasPrecip) snprintf(p, sizeof(p), "Rain %d%%", w.precipPct);
  drawRow(gfx, 148, 3, w.hasPrecip ? C_SKY : C_DIM, p);

  // Full 6-band US AQI color scale, muted to match this palette's dark theme
  // (not AirNow's harsh saturated colors) -- see C_AQI_* above.
  char aqiBuf[16];
  uint16_t aqiColor = C_DIM;
  if (w.hasAqi) {
    // Clamp: w.aqi comes straight off an unauthenticated-by-default POST
    // with no upstream range check -- an out-of-range value (e.g. a
    // negative or 5-digit aqi) would both feed a meaningless color-ladder
    // bucket and blow "AQI %d" past the width this row (and the
    // parenthetical appended after it, below) was budgeted for.
    int aqiV = w.aqi;
    if (aqiV < 0) aqiV = 0;
    if (aqiV > 500) aqiV = 500;
    snprintf(aqiBuf, sizeof(aqiBuf), "AQI %d", aqiV);
    aqiColor = (aqiV <= 50)  ? C_AQI_GOOD :
               (aqiV <= 100) ? C_AQI_MODERATE :
               (aqiV <= 150) ? C_AQI_SENSITIVE :
               (aqiV <= 200) ? C_AQI_UNHEALTHY :
               (aqiV <= 300) ? C_AQI_VERY_UNHEALTHY : C_AQI_HAZARDOUS;
  } else {
    strlcpy(aqiBuf, "AQI --", sizeof(aqiBuf));
  }
  drawRow(gfx, 180, 3, aqiColor, aqiBuf);

  // aqiNow: real-time AQI computed daemon-side from THIS hour's PM2.5 alone
  // (python-aqi, classic EPA breakpoints) -- the AQI row above is
  // Open-Meteo's own 24h-rolling-average us_aqi and can stay elevated for
  // hours after a real spike has already passed (confirmed live this
  // session). Shown as a smaller parenthetical right after "AQI N" on the
  // same line, own severity color, so a fresh spike is visible immediately
  // instead of waiting on the rolling average to catch up -- own line
  // avoided since the two numbers usually disagree by design and reading
  // as one contradictory "AQI" would be more confusing, not less. Gated on
  // hasAqi too, not just hasAqiNow: a live colored "(25)" stapled onto a
  // dim placeholder "AQI --" would be exactly that same contradiction, in
  // reverse -- reachable, since aqiNow's computation is independent of
  // whether Open-Meteo's own us_aqi came back in the same poll.
  // Which "now" value: the outdoor AQI source picked in the web UI (WAQI measured, or
  // Open-Meteo estimated), falling back to the other source, then the old aqiNow --
  // AqiSource.h. aqiPickNow() also re-clamps to 0..500 (the same UB guard as every
  // other daemon-pushed field on this page, since /api/weather can be hit directly).
  int aqiN = 0;
  const bool hasNowPick = aqiPickNow(s.calendar.aqiModel, w.hasAqiWaqi, w.aqiWaqi,
                                     w.hasAqiOpenMeteo, w.aqiOpenMeteo, w.hasAqiNow, w.aqiNow, &aqiN);
  if (w.hasAqi && hasNowPick) {
    char nowBuf[10];
    snprintf(nowBuf, sizeof(nowBuf), " (%d)", aqiN);
    uint16_t nowColor = (aqiN <= 50)  ? C_AQI_GOOD :
                         (aqiN <= 100) ? C_AQI_MODERATE :
                         (aqiN <= 150) ? C_AQI_SENSITIVE :
                         (aqiN <= 200) ? C_AQI_UNHEALTHY :
                         (aqiN <= 300) ? C_AQI_VERY_UNHEALTHY : C_AQI_HAZARDOUS;
    // Worst case "AQI 100" (7 chars) at size 3 + " (500)" (6 chars) at
    // size 2 = 126px + 72px = 198px, inside the 226px row budget -- no
    // gfxFitSize needed, same as the plain AQI row this replaces.
    int aqiW = gfxTextW(aqiBuf, 3);
    // Size-2 text is 16px tall vs size-3's 24px; nudge down 4px so the
    // parenthetical sits vertically centered against "AQI N", not
    // top-aligned against it (this font draws from the glyph's top-left,
    // no baseline metric to align on instead).
    gfx->setTextSize(2);
    gfx->setTextColor(nowColor);
    gfx->setCursor(14 + aqiW, 180 + 4);
    gfx->print(nowBuf);
  }

  // Unit is "\xE6g/m3" -- 0xE6 is the micro sign (µ) in this font's CP437
  // layout, verified against the actual glyph bitmap before trusting the
  // byte value. No superscript-3 glyph exists in this font's 256-char
  // set, so "m3" not "m³" -- a real constraint, not an oversight. No
  // space before the unit, same reasoning as when this was first added:
  // worst case at the 999.9 clamp below, "PM 2.5 999.9\xE6g/m3" is 17
  // chars at size 2 = 204px, inside the 226px row budget -- gfxFitSize
  // (not a fixed size) is a defensive fallback, not load-bearing here.
  char pm[24] = "PM 2.5 --";
  if (w.hasPm25) {
    // constrain() before lroundf()/formatting: pm25 comes straight from a
    // daemon push with no range validation upstream, same UB risk as tempC
    // above -- clamp to what this line's width budget was actually sized
    // for (never assume a source float is sane).
    float pm25c = constrain(w.pm25, 0.0f, 999.9f);
    char pmVal[10];
    // Drop the ".0" when the source value is a whole number (Open-Meteo
    // often reports e.g. 12.0) -- keep one decimal otherwise.
    if (fabsf(pm25c - roundf(pm25c)) < 0.05f)
      snprintf(pmVal, sizeof(pmVal), "%d", (int)lroundf(pm25c));
    else
      snprintf(pmVal, sizeof(pmVal), "%.1f", pm25c);
    snprintf(pm, sizeof(pm), "PM 2.5 %s\xE6g/m3", pmVal);
  }
  drawRow(gfx, 212, gfxFitSize(pm, 226, 2), C_DIM, pm);
}

// ---- DisplayMode: Agenda -----------------------------------------------
void CalendarAgendaMode::begin(const Settings& s) {
  calendarInit(s);
  needRender_ = true;
  calRenderedOk_ = 0xFFFFFFFF;
}

void CalendarAgendaMode::invalidate(const Settings& s) {
  (void)s;
  // Just force a redraw -- don't clear cal/weather data here. Both arrive
  // purely via daemon push (no device-side re-fetch to trigger), so wiping
  // them on every settings save would blank the screen until the next push
  // lands, for no benefit.
  needRender_ = true;
  calRenderedOk_ = 0xFFFFFFFF;
}

// True once per wall-clock minute while a card on this page starts within the next ~hour (or just
// started): the bell/frame appear at 59 minutes and clear after the start even if nothing else
// repaints the page (standalone Next-event mode never wake()s). Idle otherwise: no timer, no
// extra redraws when nothing is near. `lastMinute` is the caller's state.
// Lower bound is -3, not -1: the main loop can spend the single m == -1 minute inside a long
// blocking fetch and never call service() for it, so a window that closes at -1 could skip the
// only tick that would have cleared the stale bell -- audit finding, real. -3 gives that minute
// two more chances to run.// While an event runs, its end minutes are checked the same way: the bell now persists
// through the event (owner 2026-10-26), so the tick keeps firing until 3 min past the end.
static bool agendaSoonTick(const CalendarEvent& c, uint8_t page, int& lastMinute) {
  struct tm now;
  if (!clockNow(now)) return false;
  const int curMinute = now.tm_hour * 60 + now.tm_min;
  if (curMinute == lastMinute) return false;
  lastMinute = curMinute;
  if (!c.valid) return false;
  struct tm tomorrow = now;
  tomorrow.tm_mday++; tomorrow.tm_hour = 12; tomorrow.tm_isdst = -1;
  const bool haveTomorrow = mktime(&tomorrow) != (time_t)-1;
  const uint8_t start = page * EVENTS_PER_PAGE;
  for (uint8_t i = 0; i < EVENTS_PER_PAGE && start + i < c.count; i++) {
    const CalendarEventItem& ev = c.items[start + i];
    const int m = agendaMinutesToStart(ev, now, true, tomorrow, haveTomorrow);
    if (m >= -3 && m <= 61) return true;
    // while the event runs (and 3 min past its end): repaint each minute so a
    // bell persisting through the event is kept fresh and cleared after it
    const int me = agendaMinutesToEnd(ev, now, true, tomorrow, haveTomorrow);
    if (m < 0 && me >= -3 && me <= 61) return true;
  }
  return false;
}

void CalendarAgendaMode::service(const Settings& s) {
  const CalendarEvent& c = calendarGet();
  if (c.lastOkMs != calRenderedOk_) { calRenderedOk_ = c.lastOkMs; needRender_ = true; }
  if (agendaSoonTick(c, 0, soonMinute_)) needRender_ = true;
  if (needRender_) {
    Arduino_GFX* gfx = gfxDev();
    if (gfx) drawAgendaPage(gfx, s, c, 0);
    needRender_ = false;
  }
}

// ---- DisplayMode: Agenda page 2 (events 4-6) ----------------------------
void CalendarAgendaMode2::begin(const Settings& s) {
  calendarInit(s);
  needRender_ = true;
  calRenderedOk_ = 0xFFFFFFFF;
}

void CalendarAgendaMode2::invalidate(const Settings& s) {
  (void)s;
  needRender_ = true;
  calRenderedOk_ = 0xFFFFFFFF;
}

void CalendarAgendaMode2::service(const Settings& s) {
  const CalendarEvent& c = calendarGet();
  if (c.lastOkMs != calRenderedOk_) { calRenderedOk_ = c.lastOkMs; needRender_ = true; }
  if (agendaSoonTick(c, 1, soonMinute_)) needRender_ = true;
  if (needRender_) {
    Arduino_GFX* gfx = gfxDev();
    if (gfx) drawAgendaPage(gfx, s, c, 1);
    needRender_ = false;
  }
}

// ---- DisplayMode: Indoor ------------------------------------------------
void CalendarIndoorMode::begin(const Settings& s) {
  calendarInit(s);
  needRender_ = true;
  wxRenderedOk_ = 0xFFFFFFFF;
}

void CalendarIndoorMode::invalidate(const Settings& s) {
  (void)s;
  needRender_ = true;
  wxRenderedOk_ = 0xFFFFFFFF;
}

void CalendarIndoorMode::service(const Settings& s) {
  const WeatherData& w = weatherGet();
  const uint32_t sig = indoorPageSig(w);
  if (sig != wxSig_) { wxSig_ = sig; wxRenderedOk_ = w.renderGen; needRender_ = true; }
  if (needRender_) {
    Arduino_GFX* gfx = gfxDev();
    if (gfx) drawIndoorPage(gfx, w, s);
    needRender_ = false;
  }
}

// ---- DisplayMode: Weather -----------------------------------------------
void CalendarWeatherMode::begin(const Settings& s) {
  calendarInit(s);
  needRender_ = true;
  wxRenderedOk_ = 0xFFFFFFFF;
}

void CalendarWeatherMode::invalidate(const Settings& s) {
  (void)s;
  needRender_ = true;
  wxRenderedOk_ = 0xFFFFFFFF;
}

void CalendarWeatherMode::service(const Settings& s) {
  const WeatherData& w = weatherGet();
  // Repaint only when this page's DRAWN content changed (weatherPageSig());
  // renderGen alone fires on every ~30 s daemon push, identical data or
  // not, which the panel shows as constant flicker. wxRenderedOk_ is kept
  // (updated, no longer load-bearing) as a record of the last gen seen.
  const uint32_t sig = weatherPageSig(w, s.calendar.aqiModel);
  if (sig != wxSig_) { wxSig_ = sig; wxRenderedOk_ = w.renderGen; needRender_ = true; }
  if (needRender_) {
    Arduino_GFX* gfx = gfxDev();
    if (gfx) drawWeatherPage(gfx, w, s);
    needRender_ = false;
  }
}

// 3-day forecast (tomorrow..+3) -- today's own conditions are already on
// the main weather page, so this list starts at tomorrow (daemon already
// skips today when building the "forecast" array).
static void drawForecastEmpty(Arduino_GFX* gfx) {
  gfx->fillScreen(C_BLACK);
  gfx->setTextSize(2);
  gfx->setTextColor(C_DIM);
  gfx->setCursor(14, 110);
  gfx->print("No forecast yet");
}

// 3 columns (80px each), one per day, stacked top-to-bottom within each
// column. Started as one of two layouts (the other was 3 horizontal
// rows) compared live against the real device; the horizontal version
// was removed once this one was picked -- see pre-squash-backup history
// if it's ever wanted again. Iterated through several rounds against the
// real screen: day label went size2->3->back to 2 (3 read as too large),
// precip moved under the icon then relocated again to sit after hi/lo,
// icon stays at the top (an "icon after hi/lo" reorder was tried in an
// intermediate round and explicitly declined -- "no icon at top is ok").
// Final order top to bottom: day, icon, hi, lo, precip, AQI. hi/lo share
// one size (size 3, was hi=4/lo=3 in round 1 -- asymmetric for no real
// reason). No "AQI "/degree-symbol prefixes -- both overflow 80px at
// size >=2 (see width table below), so severity color alone carries the
// AQI meaning and the white-over-dim vertical pair reads as the hi/lo
// pairing instead of a label.
//
// Worst-case width per element (fixed 6*size px/char font), all must
// clear the 80px column:
//   day    "Tmr"/3-letter abbr, 3 chars * 6*2=12     = 36px
//   hi/lo  "-99\xF8"/"199\xF8", 4 chars * 6*3=18     = 72px -- tight (4px margin
//          each side) but legal, same as precip; digits-only stay optically
//          centred, see drawDegreeTemp()
//   precip "100%" (clamped 0-100), 4 chars * 6*3=18  = 72px -- tight
//          (4px margin each side) but legal, bumped to size 3 on request
//   aqi    "500" (clamped 0-500) or "--", 3 chars * 6*3=18 = 54px --
//          explicitly re-verified for the 3-digit case per live feedback,
//          not just carried over from an earlier round's math.
// Vertical stack: 27 top + 16 day + 6 gap + 40 icon + 8 gap + 24 hi +
// 6 gap + 24 lo + 10 gap + 24 precip + 18 gap + 24 aqi = 227, 13px
// bottom clearance -- precip grew from size 2 (16px) to size 3 (24px)
// on request, and the precip-AQI gap widened from 12 to 18 on request
// ("a little space before the aqi value"), still fits.
// Icon is a fixed 40x40 1-bit PROGMEM bitmap (see WeatherIcons.h) with
// no scaling path in this codebase's drawBitmap call -- a real ask to
// make it visually bigger needs a new baked icon asset at a larger
// resolution, not a coordinate change, and is deliberately not done
// here.
// Optically centred temperature for the 3-day page's hi/lo rows: the DIGITS
// (minus sign included) sit on the same column centre they had before the
// degree sign existed, and the degree glyph hangs just to the right of the
// digits (owner 2026-10-25: centring the whole digit+glyph string made the
// numbers look off-centre -- the number is centred, the degree is not
// counted). x = colX + (80 - w)/2 keeps digit centre at colX+40 for every
// width, so 1- and 2-digit values keep their exact pre-degree position; a
// 3-char value ("-12", or the clamped "-99"/"199" extremes) would push the
// glyph past the 80px column edge, so just those shift left the minimum
// needed to keep the glyph inside (digits land 5px left of the old centre).
static void drawDegreeTemp(Arduino_GFX* gfx, int colX, int y, uint16_t color, int degC) {
  char num[6];
  snprintf(num, sizeof(num), "%d", degC);
  const int w = gfxTextW(num, 3);
  int x = colX + (80 - w) / 2;
  if (x + w + 18 > colX + 80) x = colX + 80 - 18 - w;   // 18px = one size-3 glyph cell
  gfx->setTextSize(3);
  gfx->setTextColor(color);
  gfx->setCursor(x, y);
  gfx->print(num);
  gfx->print("\xF8");
}

static void drawForecastPage(Arduino_GFX* gfx, const WeatherData& w, bool tempF) {
  if (w.fcCount == 0) { drawForecastEmpty(gfx); return; }
  gfx->fillScreen(C_BLACK);
  // Only draw the divider between two populated columns -- fcCount < 3
  // is rare (daemon sends all 3 or none in practice) but reachable via a
  // direct /api/weather push, and an unconditional divider there drew a
  // line in front of two empty columns.
  // Content band is y=27..213 (see the +19 shift below) -- dividers match
  // that span instead of the full 8..232, so they don't run past the
  // bottom of the last element into empty space (advisor-audit finding).
  if (w.fcCount > 1) gfx->drawFastVLine(80, 27, 186, C_PANEL);
  if (w.fcCount > 2) gfx->drawFastVLine(160, 27, 186, C_PANEL);

  for (uint8_t i = 0; i < w.fcCount; i++) {
    const ForecastDay& d = w.fc[i];
    int colX = i * 80;
    int cx = colX + 40;

    // Every y below is the un-centered value +19 -- content spanned
    // y=8..194 on the 240px column (8 top margin, 46 bottom), which read
    // top-heavy on the real panel (advisor-audit finding); +19 centers
    // the same content vertically (27 top margin, 27 bottom).
    gfx->setTextSize(2);
    gfx->setTextColor(C_WHITE);
    gfx->setCursor(colX + (80 - gfxTextW(d.day, 2)) / 2, 27);
    gfx->print(d.day);

    WxCat cat = wxCategory(d.code, true);
    drawWeatherIcon(gfx, cx, 69, cat);

    int hiC = d.hi; if (hiC < -99) hiC = -99; if (hiC > 199) hiC = 199; hiC = wxTempOut(hiC, tempF);
    int loC = d.lo; if (loC < -99) loC = -99; if (loC > 199) loC = 199; loC = wxTempOut(loC, tempF);
    // Degree sign (0xF8, same glyph as the current-weather page), no "C"
    // (the white-over-dim pair reads as hi/lo from context). Optically
    // centred -- see drawDegreeTemp().
    drawDegreeTemp(gfx, colX, 97, C_WHITE, hiC);
    drawDegreeTemp(gfx, colX, 127, C_DIM, loC);

    if (d.precip >= 0) {
      int precipV = d.precip; if (precipV > 100) precipV = 100;
      char precipBuf[6];
      snprintf(precipBuf, sizeof(precipBuf), "%d%%", precipV);
      gfx->setTextSize(3);
      gfx->setTextColor(C_SKY);
      gfx->setCursor(colX + (80 - gfxTextW(precipBuf, 3)) / 2, 161);
      gfx->print(precipBuf);
    }

    // Faint separator in the precip-AQI gap, marking the AQI value as
    // its own thing rather than a continuation of the temp/precip block
    // above it.
    gfx->drawFastHLine(colX + 12, 194, 56, C_PANEL);

    char aqiBuf[6];
    uint16_t aqiColor;
    int aqiV = 0;
    if (dayAqiShown(d, &aqiV)) {
      snprintf(aqiBuf, sizeof(aqiBuf), "%d", aqiV);
      aqiColor = (aqiV <= 50)  ? C_AQI_GOOD :
                 (aqiV <= 100) ? C_AQI_MODERATE :
                 (aqiV <= 150) ? C_AQI_SENSITIVE :
                 (aqiV <= 200) ? C_AQI_UNHEALTHY :
                 (aqiV <= 300) ? C_AQI_VERY_UNHEALTHY : C_AQI_HAZARDOUS;
    } else {
      strlcpy(aqiBuf, "--", sizeof(aqiBuf));
      aqiColor = C_DIM;
    }
    gfx->setTextSize(3);
    gfx->setTextColor(aqiColor);
    gfx->setCursor(colX + (80 - gfxTextW(aqiBuf, 3)) / 2, 203);
    gfx->print(aqiBuf);
  }
}

// ---- DisplayMode: Hourly (next 3 hours) ----------------------------------
static void drawHourlyPage(Arduino_GFX* gfx, const WeatherData& w, bool tempF);

// Three thin-line-separated rows, one per hour (see drawHourlyPage). Same dirty
// tracking as the forecast mode (renderGen), and the same independent-optional
// data contract.
void CalendarHourlyMode::begin(const Settings& s) {
  calendarInit(s);
  needRender_ = true;
  wxRenderedOk_ = 0xFFFFFFFF;
}

void CalendarHourlyMode::invalidate(const Settings& s) {
  (void)s;
  needRender_ = true;
  wxRenderedOk_ = 0xFFFFFFFF;
}

void CalendarHourlyMode::service(const Settings& s) {
  g_fcPreferModel = s.calendar.aqiModel;
  const WeatherData& w = weatherGet();
  // Same flicker fix as the current-weather page: repaint only when this
  // page's drawn content (hourlyPageSig()) moves, not on every renderGen
  // bump the daemon's 30 s push cycle produces.
  const uint32_t sig = hourlyPageSig(w);
  if (sig != wxSig_) { wxSig_ = sig; wxRenderedOk_ = w.renderGen; needRender_ = true; }
  if (needRender_) {
    Arduino_GFX* gfx = gfxDev();
    if (gfx) drawHourlyPage(gfx, w, s.calendar.tempF);
    needRender_ = false;
  }
}

static void drawHourlyEmpty(Arduino_GFX* gfx) {
  gfx->fillScreen(C_BLACK);
  gfx->setTextSize(2);
  gfx->setTextColor(C_DIM);
  gfx->setCursor(14, 110);
  gfx->print("No hourly forecast yet");
}

// Three horizontal rows divided by thin lines, like the 3-day forecast page's
// column dividers (owner 2026-10-25: "maybe dont do card but thin line separator").
// No card fills, black background; rows 74px with the block starting at y=11, so the
// separators sit at y=85 and y=159 and the ink spans ~17..225.
// Per row (owner's layout, then an Opus pixel QC against the 3-day page's standard):
//   left   hour only, no ":00", size 2, vertically centred on the temp's axis; the first
//          row says "Next" instead (owner 2026-10-27)
//   middle the 40x40 condition icon, its word under it (+ for heavy), centred midway
//          between the left column's widest ink and the right column's nearest ink over
//          all rows (one x per page; live fixture: icon ink 109.5 in the span 47..172).
//          History: fixed 112 until 2026-10-25, then screen centre 120, which left the
//          right-hand gap visibly smaller (owner 2026-10-27). The rain-% clamp still applies.
//   right  temp (size 3, degree sign included), right-aligned at x=226
//   bottom ONE shared line: AQI (left, severity colour) / condition word / rain % (right)
//          -- AQI and rain % are size 3 like every number on the 3-day page (and the
//          dark-maroon "hazardous" step is legible there), the word stays size 2.
// Column slots at the worst case (no value can run into its neighbour):
//   AQI "500" size 3  x=14..68     word "Storm+"/"Cloudy" size 2 x=84..156
//   rain "100%" size 3 x=154..226  temp "-99\xF8" size 3 x=154..226 (on the line above
//   the bottom one). The word's right-hand neighbour is the RAIN %; in that worst case
//   the span centre is ~111 and the word keeps 13px of ink gap (preview_hourly.py checks).
static void drawHourlyPage(Arduino_GFX* gfx, const WeatherData& w, bool tempF) {
  if (w.hcCount == 0) { drawHourlyEmpty(gfx); return; }
  gfx->fillScreen(C_BLACK);
  const int top0 = 11, rowH = 74;
  // Only draw a separator between two populated rows (a direct push can carry < 3 hours).
  for (uint8_t i = 1; i < w.hcCount; i++)
    gfx->drawFastHLine(14, top0 + i * rowH, 212, C_PANEL);
  // Icon/word centre: the middle of the free span between the left column's widest ink
  // (hour size 2, AQI size 3, both from x=14) and the right column's nearest ink (temp and
  // rain %, size 3, right-aligned at 226), over ALL rows so the icons stay in one column.
  // Owner 2026-10-27: on x=120 "the space on the right looks smaller" (live: 51 vs 32 px).
  int leftInk = 14, rightInk = 226;
  for (uint8_t i = 0; i < w.hcCount; i++) {
    const HourFc& h = w.hc[i];
    char b[6];
    int l = 14 + gfxTextW(i == 0 ? "Next" : "00h", 2) - 2;     // hour label (row 0 says "Next")
    int a = 0;
    if (hourAqiShown(h, &a)) {
      snprintf(b, sizeof(b), "%d", a);
    } else strlcpy(b, "--", sizeof(b));
    int la = 14 + gfxTextW(b, 3) - 3;
    if (la > l) l = la;
    if (l > leftInk) leftInk = l;
    int t = h.temp; if (t < -99) t = -99; if (t > 199) t = 199; t = wxTempOut(t, tempF);
    snprintf(b, sizeof(b), "%d\xF8", t);
    int r = 226 - gfxTextW(b, 3);
    if (h.precip >= 0) {
      int pv = h.precip; if (pv > 100) pv = 100;
      snprintf(b, sizeof(b), "%d%%", pv);
      int rp = 226 - gfxTextW(b, 3);
      if (rp < r) r = rp;
    }
    if (r < rightInk) rightInk = r;
  }
  const int pageCx = (leftInk + rightInk + 1) / 2;
  for (uint8_t i = 0; i < w.hcCount; i++) {
    const HourFc& h = w.hc[i];
    const int top = top0 + i * rowH;

    // hour: "HH:MM" from the daemon -> "HHh" ("08h": the owner found a bare "08" unclear;
    // the page only ever shows whole hours), centred on the temp's vertical axis
    // (size-2 ink centre == size-3 ink centre). hBuf[4] = 2 digits + 'h' + NUL, exactly.
    char hBuf[4] = {0};
    hBuf[0] = h.time[0]; hBuf[1] = h.time[1]; hBuf[2] = 'h';
    gfx->setTextSize(2);
    gfx->setTextColor(C_WHITE);
    gfx->setCursor(14, top + 16);
    gfx->print(i == 0 ? "Next" : hBuf);   // the first row says "Next" (owner 2026-10-27)

    // temp (size 3), right-aligned at x=226 -- the right edge STAYS at 226
    // including the degree glyph (0xF8, no trailing "C", same glyph as the
    // current-weather page). Worst case "-99\xF8" = 4 chars * 18px = 72px
    // starts at x=154. The temp sits on its own line above the bottom row;
    // the word's right-hand neighbour is the rain %, not the temp (see the
    // cx clamp at the icon/word pair below).
    int tC = h.temp; if (tC < -99) tC = -99; if (tC > 199) tC = 199;
    char tBuf[6]; snprintf(tBuf, sizeof(tBuf), "%d\xF8", tC);
    gfx->setTextSize(3);
    gfx->setTextColor(C_WHITE);
    gfx->setCursor(226 - gfxTextW(tBuf, 3), top + 12);
    gfx->print(tBuf);

    // rain %: the bottom line's right item, size 3, right-aligned at x=226.
    // Computed FIRST: its left edge is the condition word's right-hand
    // neighbour on that line, so it bounds the icon/word centre below.
    char pBuf[6] = {0};
    int rainLeft = 226;          // where the rain text starts (226 = none drawn)
    if (h.precip >= 0) {
      int precipV = h.precip; if (precipV > 100) precipV = 100;
      snprintf(pBuf, sizeof(pBuf), "%d%%", precipV);
      rainLeft = 226 - gfxTextW(pBuf, 3);
    }
    // condition icon (cx,cy are the icon's CENTRE) + its word, both centred
    // on the same cx so the pair stays aligned: x=120 unless the rain %
    // needs room, then shifted left by the minimum that keeps 2px between
    // the word's advance box and the rain text's left edge.
    WxCat cat = wxCategory(h.code, true);
    char wordBuf[10] = {0};
    int wordW = 0;               // 0 when the word is not drawn -> no left clamp
    if (cat != WX_UNKNOWN) {     // an unknown code has no word ("--" would read as a second AQI gap)
      snprintf(wordBuf, sizeof(wordBuf), "%s%s", wxLabel(cat), wxHeavy(h.code, true) ? "+" : "");
      wordW = gfxTextW(wordBuf, 2);
    }
    int cx = pageCx;
    if (wordW) {
      int fit = rainLeft - 2 - wordW / 2;
      if (fit < cx) cx = fit;
    }
    // clear sky after dark = the moon, exactly like the current-conditions page (the API's own
    // per-hour is_day; an absent value keeps the sun)
    drawWeatherIcon(gfx, cx, top + 26, cat, h.hasIsDay && !h.isDay);
    if (wordW) {
      gfx->setTextSize(2);
      gfx->setTextColor(C_DIM);
      gfx->setCursor(cx - wordW / 2, top + 52);
      gfx->print(wordBuf);
    }

    // AQI: the bottom line's left item, size 3, severity colour (the forecast page's scale)
    char aqiBuf[6];
    uint16_t aqiColor;
    int aqiV = 0;
    if (hourAqiShown(h, &aqiV)) {
      snprintf(aqiBuf, sizeof(aqiBuf), "%d", aqiV);
      aqiColor = (aqiV <= 50)  ? C_AQI_GOOD :
                 (aqiV <= 100) ? C_AQI_MODERATE :
                 (aqiV <= 150) ? C_AQI_SENSITIVE :
                 (aqiV <= 200) ? C_AQI_UNHEALTHY :
                 (aqiV <= 300) ? C_AQI_VERY_UNHEALTHY : C_AQI_HAZARDOUS;
    } else {
      strlcpy(aqiBuf, "--", sizeof(aqiBuf));
      aqiColor = C_DIM;
    }
    gfx->setTextSize(3);
    gfx->setTextColor(aqiColor);
    gfx->setCursor(14, top + 45);
    gfx->print(aqiBuf);

    // rain %: draw at the slot computed above (bottom line's right item)
    if (h.precip >= 0) {
      gfx->setTextSize(3);
      gfx->setTextColor(C_SKY);
      gfx->setCursor(rainLeft, top + 45);
      gfx->print(pBuf);
    }
  }
}

// ---- DisplayMode: Forecast -----------------------------------------------
void CalendarForecastMode::begin(const Settings& s) {
  calendarInit(s);
  needRender_ = true;
  wxRenderedOk_ = 0xFFFFFFFF;
}

void CalendarForecastMode::invalidate(const Settings& s) {
  (void)s;
  needRender_ = true;
  wxRenderedOk_ = 0xFFFFFFFF;
}

void CalendarForecastMode::service(const Settings& s) {
  g_fcPreferModel = s.calendar.aqiModel;
  const WeatherData& w = weatherGet();
  // Same flicker fix as the current-weather page: repaint only when this
  // page's drawn content (forecastPageSig()) moves, not on every renderGen
  // bump the daemon's 30 s push cycle produces.
  const uint32_t sig = forecastPageSig(w);
  if (sig != wxSig_) { wxSig_ = sig; wxRenderedOk_ = w.renderGen; needRender_ = true; }
  if (needRender_) {
    Arduino_GFX* gfx = gfxDev();
    if (gfx) drawForecastPage(gfx, w, s.calendar.tempF);
    needRender_ = false;
  }
}
