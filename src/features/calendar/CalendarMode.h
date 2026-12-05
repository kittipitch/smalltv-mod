// CalendarMode.h — 3 independent modes: next calendar event (agenda),
// agenda's 2nd page (events 4-6), and combined weather + air quality.
//
// Originally one auto-rotating "calendar" mode with 3 internal timed
// sub-pages (agenda/weather/AQI); split into independent DisplayModes (own
// carousel checkbox each; agenda page 2 has no standalone dropdown entry) per explicit
// request — "dont subpage it make each page independent" — then weather
// and AQI were lumped back into one combined page ("make agenda separate
// page and lump weather and pm together") since they're closely related
// and the split left too many thin single-purpose pages. Minimalist
// stacked-line layout per-page, plus a small vector weather icon (no
// bitmap assets, no image fetch — see CalendarMode.cpp's drawWeatherIcon).
// See CalendarClient.h for the two independent data paths (calendar
// pushed by the daemon, weather/AQI also pushed by the daemon).
//
// In the carousel, agenda's 2nd page (CalendarAgendaMode2) follows the independent-mode
// pattern rather than an internal auto-flip timer within one mode -- tried
// that first (a page_/PAGE_DWELL_MS timer inside CalendarAgendaMode) but it
// needed PAGE_DWELL_MS < the carousel's own per-mode dwell (carouselSec) to
// ever be seen, which isn't guaranteed and wasn't reliable in practice
// ("we only see 3 events now and six.. not six"). A real second carousel
// entry reuses the carousel's own existing dwell/rotation logic for free,
// and gets its own checkbox to show/hide independently -- "we can
// check/uncheck it (to display 3 or 6)". Auto-hidden from the carousel
// when there aren't more than 3 events (carouselHas() in main.cpp), same
// "skip when there's nothing to show" pattern the z.ai and codex modes
// already use.
// Standalone "Next event" alternates both populated agenda pages at carouselSec,
// independently of the carousel's page-2 checkbox (see activeMode in main.cpp).
#pragma once
#include "Mode.h"
#include "config.h"

class CalendarAgendaMode : public DisplayMode {
 public:
  const char* id() const override { return "agenda"; }
  uint8_t     modeConst() const override { return MODE_CAL_AGENDA; }

  void begin(const Settings& s) override;
  void service(const Settings& s) override;
  void invalidate(const Settings& s) override;
  void wake(const Settings& s) override { needRender_ = true; }

 private:
  bool     needRender_ = true;
  uint32_t calRenderedOk_ = 0xFFFFFFFF;   // last CalendarEvent.lastOkMs drawn
  int      soonMinute_ = -1;               // last wall-clock minute the soon-tick looked at
};

class CalendarAgendaMode2 : public DisplayMode {
 public:
  const char* id() const override { return "agenda2"; }
  uint8_t     modeConst() const override { return MODE_CAL_AGENDA2; }

  void begin(const Settings& s) override;
  void service(const Settings& s) override;
  void invalidate(const Settings& s) override;
  void wake(const Settings& s) override { needRender_ = true; }

 private:
  bool     needRender_ = true;
  uint32_t calRenderedOk_ = 0xFFFFFFFF;   // last CalendarEvent.lastOkMs drawn
  int      soonMinute_ = -1;               // last wall-clock minute the soon-tick looked at
};

class CalendarWeatherMode : public DisplayMode {
 public:
  const char* id() const override { return "weather"; }
  uint8_t     modeConst() const override { return MODE_CAL_WEATHER; }

  void begin(const Settings& s) override;
  void service(const Settings& s) override;
  void invalidate(const Settings& s) override;
  void wake(const Settings& s) override { needRender_ = true; }

 private:
  bool     needRender_ = true;
  uint32_t wxRenderedOk_ = 0xFFFFFFFF;   // last renderGen seen (record only; not load-bearing)
  uint32_t wxSig_ = 0;                   // FNV-1a of the fields this page draws -- the
                                         // 30 s daemon push bumps renderGen every time, so
                                         // the page repaints only when DRAWN content moves
                                         // (weatherPageSig, CalendarMode.cpp)
};

class CalendarForecastMode : public DisplayMode {
 public:
  const char* id() const override { return "forecast"; }
  uint8_t     modeConst() const override { return MODE_CAL_FORECAST; }

  void begin(const Settings& s) override;
  void service(const Settings& s) override;
  void invalidate(const Settings& s) override;
  void wake(const Settings& s) override { needRender_ = true; }

 private:
  bool     needRender_ = true;
  uint32_t wxRenderedOk_ = 0xFFFFFFFF;   // last renderGen seen (record only; not load-bearing)
  uint32_t wxSig_ = 0;                   // FNV-1a of the fields this page draws (forecastPageSig)
};

extern CalendarAgendaMode   g_calendarAgendaMode;
extern CalendarAgendaMode2  g_calendarAgendaMode2;
class CalendarHourlyMode : public DisplayMode {
 public:
  const char* id() const override { return "hourly"; }
  uint8_t     modeConst() const override { return MODE_CAL_HOURLY; }

  void begin(const Settings& s) override;
  void service(const Settings& s) override;
  void invalidate(const Settings& s) override;
  void wake(const Settings& s) override { needRender_ = true; }

 private:
  bool     needRender_ = true;
  uint32_t wxRenderedOk_ = 0xFFFFFFFF;   // last renderGen seen (record only; not load-bearing)
  uint32_t wxSig_ = 0;                   // FNV-1a of the fields this page draws (hourlyPageSig)
};

class CalendarIndoorMode : public DisplayMode {
 public:
  const char* id() const override { return "indoor"; }
  uint8_t     modeConst() const override { return MODE_CAL_INDOOR; }

  void begin(const Settings& s) override;
  void service(const Settings& s) override;
  void invalidate(const Settings& s) override;
  void wake(const Settings& s) override { needRender_ = true; }

 private:
  bool     needRender_ = true;
  uint32_t wxRenderedOk_ = 0xFFFFFFFF;   // last renderGen seen (record only; not load-bearing)
  uint32_t wxSig_ = 0;                   // FNV-1a of the fields this page draws (indoorPageSig)
};

extern CalendarWeatherMode  g_calendarWeatherMode;
extern CalendarHourlyMode   g_calendarHourlyMode;
extern CalendarIndoorMode   g_calendarIndoorMode;
extern CalendarForecastMode g_calendarForecastMode;
