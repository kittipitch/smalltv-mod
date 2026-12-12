#include "Settings.h"
#include "LuxBrightness.h"
#include "Platform.h"   // platformChipId() for the unique default hostname
#include <LittleFS.h>

static const char* CONFIG_PATH = "/config.json";
static const char* CONFIG_TMP_PATH = "/config.json.tmp";

// ===========================================================================
// Usage slice
// ===========================================================================
// ---- static ip
// A fixed address must make sense before it is ever applied. Values are IPAddress raw (first octet in the low byte).
static bool staticIpValid(uint32_t ip, uint32_t gw, uint32_t mask) {
  if (!ip || !gw || !mask || ip == gw) return false;
  const uint32_t m = __builtin_bswap32(mask), a = __builtin_bswap32(ip), g = __builtin_bswap32(gw);
  const uint32_t host = ~m;
  if (host & (host + 1)) return false;                  // holes in the mask
  if ((a & m) != (g & m)) return false;                 // gateway on another subnet
  return (a & host) != 0 && (a & host) != host;         // not the network or broadcast address
}
// ---- end static ip

void UsageSettings::setDefaults() {
  usageUrl = "";
  pollSec = DEFAULT_POLL_SEC;
  barGrowRight = false;
}

void UsageSettings::toJson(JsonObject o) const {
  o["usageUrl"]     = usageUrl;
  o["pollSec"]      = pollSec;
  o["barGrowRight"] = barGrowRight;
}

void UsageSettings::fromJson(JsonObjectConst o) {
  if (o["usageUrl"].is<const char*>()) usageUrl = o["usageUrl"].as<String>();
  if (o["pollSec"].is<int>())          pollSec = max(10, (int)o["pollSec"]);
  if (o["barGrowRight"].is<bool>())    barGrowRight = o["barGrowRight"].as<bool>();
}

// ===========================================================================
// Clock / night mode slice
// ===========================================================================
static uint16_t hhmmToMin(const char* s, uint16_t fallback) {
  if (!s || !s[0]) return fallback;
  int h = 0, m = 0;
  if (sscanf(s, "%d:%d", &h, &m) != 2) return fallback;
  if (h < 0 || h > 23 || m < 0 || m > 59) return fallback;
  return (uint16_t)(h * 60 + m);
}
static String minToHhmm(uint16_t v) {
  if (v > 1439) v = 0;
  char b[6];
  snprintf(b, sizeof(b), "%02u:%02u", (unsigned)(v / 60), (unsigned)(v % 60));
  return String(b);
}

void ClockSettings::setDefaults() {
  tz            = DEFAULT_TZ_NAME;
  tzPosix       = DEFAULT_TZ_POSIX;
  nightEnabled  = DEFAULT_NIGHT_ENABLED;
  nightStartMin = DEFAULT_NIGHT_START_MIN;
  nightEndMin   = DEFAULT_NIGHT_END_MIN;
  nightLevel    = DEFAULT_NIGHT_LEVEL;
}

void ClockSettings::toJson(JsonObject o) const {
  o["tz"]           = tz;
  o["tzPosix"]      = tzPosix;
  o["nightEnabled"] = nightEnabled;
  o["nightStart"]   = minToHhmm(nightStartMin);
  o["nightEnd"]     = minToHhmm(nightEndMin);
  o["nightLevel"]   = nightLevel;
}

void ClockSettings::fromJson(JsonObjectConst o) {
  if (o["tz"].is<const char*>())          tz = o["tz"].as<String>();
  if (o["tzPosix"].is<const char*>())     tzPosix = o["tzPosix"].as<String>();
  if (o["nightEnabled"].is<bool>())       nightEnabled = o["nightEnabled"];
  if (o["nightStart"].is<const char*>())  nightStartMin = hhmmToMin(o["nightStart"], nightStartMin);
  if (o["nightEnd"].is<const char*>())    nightEndMin   = hhmmToMin(o["nightEnd"], nightEndMin);
  if (o["nightLevel"].is<int>())          nightLevel = constrain((int)o["nightLevel"], 0, 100);
}

// ===========================================================================
// Radar slice
// ===========================================================================
void RadarSettings::setDefaults() {
  lat = DEFAULT_RADAR_LAT;
  lon = DEFAULT_RADAR_LON;
  source = DEFAULT_RADAR_SRC;
  webhookUrl = "";
  rangeKm = DEFAULT_RADAR_RANGE_KM;
  pollSec = DEFAULT_RADAR_POLL_SEC;
  unitsMi = false;
  showLabels = true;
  showVectors = true;
  showRimDots = true;
  uiScale = 1;            // medium
  minAltFt = 0;           // show all
  airportCount = 0;
  for (uint8_t i = 0; i < MAX_AIRPORTS; i++) {
    airports[i].icao[0] = 0;
    airports[i].lat = airports[i].lon = 0;
  }
}

void RadarSettings::toJson(JsonObject o) const {
  o["lat"]         = lat;
  o["lon"]         = lon;
  o["source"]      = (source == RADAR_SRC_WEBHOOK) ? "webhook" : "direct";
  o["webhookUrl"]  = webhookUrl;
  o["rangeKm"]     = rangeKm;
  o["pollSec"]     = pollSec;
  o["unitsMi"]     = unitsMi;
  o["showLabels"]  = showLabels;
  o["showVectors"] = showVectors;
  o["showRimDots"] = showRimDots;
  o["uiScale"]     = uiScale;
  o["minAltFt"]    = minAltFt;

  JsonArray arr = o["airports"].to<JsonArray>();
  for (uint8_t i = 0; i < airportCount; i++) {
    JsonObject e = arr.add<JsonObject>();
    e["icao"] = airports[i].icao;
    e["lat"]  = airports[i].lat;
    e["lon"]  = airports[i].lon;
  }
}

void RadarSettings::fromJson(JsonObjectConst o) {
  if (o["lat"].is<float>() || o["lat"].is<int>()) lat = o["lat"].as<float>();
  if (o["lon"].is<float>() || o["lon"].is<int>()) lon = o["lon"].as<float>();
  if (o["source"].is<const char*>()) {
    String src = o["source"].as<String>();
    source = src.equalsIgnoreCase("webhook") ? RADAR_SRC_WEBHOOK : RADAR_SRC_DIRECT;
  }
  if (o["webhookUrl"].is<const char*>()) webhookUrl = o["webhookUrl"].as<String>();
  if (o["rangeKm"].is<int>())    rangeKm = constrain((int)o["rangeKm"], 1, 500);
  if (o["pollSec"].is<int>())    pollSec = max(3, (int)o["pollSec"]);
  if (o["unitsMi"].is<bool>())   unitsMi = o["unitsMi"];
  if (o["showLabels"].is<bool>())  showLabels = o["showLabels"];
  if (o["showVectors"].is<bool>()) showVectors = o["showVectors"];
  if (o["showRimDots"].is<bool>()) showRimDots = o["showRimDots"];
  if (o["uiScale"].is<int>())      uiScale = constrain((int)o["uiScale"], 0, 2);
  if (o["minAltFt"].is<int>())     minAltFt = constrain((int)o["minAltFt"], 0, 60000);

  if (o["airports"].is<JsonArrayConst>()) {
    JsonArrayConst arr = o["airports"].as<JsonArrayConst>();
    airportCount = 0;
    for (JsonObjectConst e : arr) {
      if (airportCount >= MAX_AIRPORTS) break;
      const char* ic = e["icao"] | "";
      if (!ic[0]) continue;                  // skip blank rows
      Airport& dst = airports[airportCount];
      strlcpy(dst.icao, ic, MAX_ICAO_LEN);
      dst.lat = e["lat"].as<float>();
      dst.lon = e["lon"].as<float>();
      airportCount++;
    }
  }
}

// ===========================================================================
// Calendar + weather slice
// ===========================================================================
void CalendarSettings::setDefaults() {
  tempF = false;
  aqiModel = false;
  showWeekday = true;
  soonFrame = true;
  lat = DEFAULT_CAL_LAT;
  lon = DEFAULT_CAL_LON;
  place = "";
  weatherPollSec = DEFAULT_WEATHER_POLL_SEC;
  ids = "";
  colorIds = "";
}

void CalendarSettings::toJson(JsonObject o) const {
  o["tempF"] = tempF;
  o["aqiModel"] = aqiModel;
  o["showWeekday"] = showWeekday;
  o["soonFrame"] = soonFrame;
  o["lat"] = lat;
  o["lon"] = lon;
  o["place"] = place;
  o["weatherPollSec"] = weatherPollSec;
  o["ids"] = ids;
  o["colorIds"] = colorIds;
}

void CalendarSettings::fromJson(JsonObjectConst o) {
  if (o["tempF"].is<bool>()) tempF = o["tempF"].as<bool>();
  if (o["aqiModel"].is<bool>()) aqiModel = o["aqiModel"].as<bool>();
  if (o["showWeekday"].is<bool>()) showWeekday = o["showWeekday"].as<bool>();
  if (o["soonFrame"].is<bool>()) soonFrame = o["soonFrame"].as<bool>();
  if (o["lat"].is<float>() || o["lat"].is<int>()) lat = o["lat"].as<float>();
  if (o["lon"].is<float>() || o["lon"].is<int>()) lon = o["lon"].as<float>();
  if (o["place"].is<const char*>()) {
    // The browser enforces maxlength, but /api/config is a public endpoint on
    // the LAN and nothing else bounded this. The renderer truncates to 18
    // glyphs; 48 bytes is generous for that and keeps a stray payload from
    // parking an arbitrary String in a ~27 KB heap.
    place = o["place"].as<String>();
    if (place.length() > 48) place.remove(48);
  }
  // Bound BOTH ends. Only a lower clamp existed, so 65536 truncated to 0 in the
  // uint16_t and the fetch fell to its 60 s emergency floor while the web UI
  // still displayed the value the user thought they had set.
  if (o["weatherPollSec"].is<int>()) {
    long v = (long)o["weatherPollSec"];
    if (v < 60) v = 60;
    if (v > 65535) v = 65535;
    weatherPollSec = (uint16_t)v;
  }
  if (o["ids"].is<const char*>()) ids = o["ids"].as<String>();
  if (o["colorIds"].is<const char*>()) colorIds = o["colorIds"].as<String>();
}

// ===========================================================================
// Top-level settings
// ===========================================================================
void Settings::setDefaults() {
  wifiCount = 0;
  for (uint8_t i = 0; i < MAX_WIFI_NETS; i++) {
    wifi[i].ssid = "";
    wifi[i].pass = "";
    wifi[i].ip = wifi[i].gw = wifi[i].mask = wifi[i].dns = 0;
  }
  apSsid  = DEFAULT_AP_SSID;
  apPass  = DEFAULT_AP_PASS;
  daemonIp = "";
  // Unique per device so several SmallTVs on one network don't collide on
  // mDNS out of the box. A hostname saved in config.json overrides this.
  hostname = String(DEFAULT_HOSTNAME) + "-" + String(platformChipId() & 0xFFFF, HEX);

  mode = DEFAULT_MODE;
  carouselSec = DEFAULT_CAROUSEL_SEC;
  carouselDelaySec = 0;
  carouselUsage = carouselRadar = carouselAgenda = carouselAgenda2 = carouselWeather = carouselHourly = carouselForecast = carouselIndoor = carouselZai = carouselCodex = carouselCopilot = carouselAntigravity = carouselStatus = true;
  statusOfflineOnly = false;
  // Off by default: an empty album page is a black screen in the rotation, and
  // nothing shows until the owner points the daemon at a folder.
  carouselAlbum = false;
  // Off by default for the same reason; both sources on once it is ticked.
  carouselMovies = false;
  moviesTheaters = moviesHome = true;
  animeMovies = animeSeries = true;
  animeEnglish = false;
  animeMinScore = 75;
  moviesDouble = false;
  carouselOrder = "";
  httpTimeout = DEFAULT_HTTP_TIMEOUT;

  brightness = DEFAULT_BRIGHTNESS;
  autoBrightness = false;
  luxBrightness = false;
  luxRef = LUX_BR_REF_DEFAULT;
  backlightInverted = TFT_BL_DEFAULT_INVERTED;
  rotation = 0;

  toneR = toneG = 100;
  // Per-board defaults -- see board_esp8266.h/board_esp32.h/board_esp32c2.h's
  // BOARD_TONE_B/BOARD_TONE_SAT for the panel-specific reasoning (SD PRO's
  // washed-out-saturation panel needs the opposite correction from the
  // Ultra's blue cast).
  toneB = BOARD_TONE_B;
  toneSat = BOARD_TONE_SAT;

  usage.setDefaults();
  radar.setDefaults();
  clock.setDefaults();
  calendar.setDefaults();
}

// ---------------------------------------------------------------------------
bool settingsBegin() {
  if (LittleFS.begin()) return true;
  // First boot on a fresh chip: format then mount.
  if (LittleFS.format() && LittleFS.begin()) return true;
  return false;
}

bool loadSettings(Settings& s) {
  s.setDefaults();
  File f = LittleFS.open(CONFIG_PATH, "r");
  if (!f) return false;

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) return false;

  settingsApplyJson(s, doc.as<JsonObjectConst>());
  return true;
}

bool saveSettings(const Settings& s) {
  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();
  settingsToJson(s, root, /*includeSecrets=*/true);

  // Never truncate config.json in place: a power cut mid-write would leave it empty and lose Wi-Fi. Write a temp
  // file, check the byte count, then rename over the real one (same pattern as Movies/Album; rename-over-existing
  // is already in daily use there).
  File f = LittleFS.open(CONFIG_TMP_PATH, "w");
  if (!f) return false;
  size_t want = measureJson(doc);
  size_t wrote = serializeJson(doc, f);
  f.close();
  File chk = LittleFS.open(CONFIG_TMP_PATH, "r");
  bool whole = chk && wrote == want && chk.size() == want && want > 0;
  if (chk) chk.close();
  if (!whole || !LittleFS.rename(CONFIG_TMP_PATH, CONFIG_PATH)) {
    LittleFS.remove(CONFIG_TMP_PATH);
    return false;
  }
  return true;
}

void factoryReset(Settings& s) {
  LittleFS.remove(CONFIG_PATH);
  s.setDefaults();
}

// ---------------------------------------------------------------------------
void settingsToJson(const Settings& s, JsonObject root, bool includeSecrets) {
  root["hostname"]   = s.hostname;

  // WiFi networks. Passwords only reach the config file, never the web API.
  JsonArray wf = root["wifi"].to<JsonArray>();
  for (uint8_t i = 0; i < s.wifiCount; i++) {
    JsonObject e = wf.add<JsonObject>();
    e["ssid"]    = s.wifi[i].ssid;
    e["passSet"] = s.wifi[i].pass.length() > 0;
    if (includeSecrets) e["pass"] = s.wifi[i].pass;
    if (s.wifi[i].ip) {
      e["ip"]   = IPAddress(s.wifi[i].ip).toString();
      e["gw"]   = IPAddress(s.wifi[i].gw).toString();
      e["mask"] = IPAddress(s.wifi[i].mask).toString();
      if (s.wifi[i].dns) e["dns"] = IPAddress(s.wifi[i].dns).toString();
    }
  }
  // Legacy mirror of the primary network, kept for one release so a firmware
  // downgrade still finds its WiFi in config.json.
  root["staSsid"]    = s.wifiCount ? s.wifi[0].ssid : "";
  root["staPassSet"] = s.wifiCount && s.wifi[0].pass.length() > 0;
  root["apSsid"]     = s.apSsid;
  root["apPassSet"]  = s.apPass.length() > 0;
  root["daemonIp"] = s.daemonIp;
  if (includeSecrets) {
    root["staPass"]  = s.wifiCount ? s.wifi[0].pass : "";
    root["apPass"]   = s.apPass;
  }

  // Mode + shared HTTP/display
  root["mode"]              = (s.mode == MODE_RADAR)    ? "radar"
                            : (s.mode == MODE_USAGE)    ? "usage"
                            : (s.mode == MODE_CAL_AGENDA)  ? "agenda"
                            : (s.mode == MODE_CAL_AGENDA2) ? "agenda"
                            : (s.mode == MODE_CAL_WEATHER) ? "weather"
                            : (s.mode == MODE_CAL_HOURLY) ? "hourly"
                            : (s.mode == MODE_CAL_FORECAST) ? "forecast"
                            : (s.mode == MODE_CAL_INDOOR) ? "indoor"
                            : (s.mode == MODE_ZAI)      ? "zai"
                            : (s.mode == MODE_CODEX)    ? "codex"
                            : (s.mode == MODE_COPILOT)  ? "copilot"
                            : (s.mode == MODE_ANTIGRAVITY) ? "antigravity"
                            : (s.mode == MODE_STATUS)     ? "status"
                            : (s.mode == MODE_ALBUM)       ? "album"
                            : (s.mode == MODE_MOVIES)      ? "movies"
                            : "carousel";
  root["carouselSec"]       = s.carouselSec;
  root["carouselDelaySec"]  = s.carouselDelaySec;
  root["carouselUsage"]     = s.carouselUsage;
  root["carouselRadar"]     = s.carouselRadar;
  root["carouselAgenda"]    = s.carouselAgenda;
  root["carouselAgenda2"]   = s.carouselAgenda2;
  root["carouselWeather"]   = s.carouselWeather;
  root["carouselHourly"]    = s.carouselHourly;
  root["carouselForecast"]  = s.carouselForecast;
  root["carouselIndoor"]    = s.carouselIndoor;
  root["carouselZai"]       = s.carouselZai;
  root["carouselAlbum"]     = s.carouselAlbum;
  root["carouselMovies"]    = s.carouselMovies;
  root["moviesTheaters"]    = s.moviesTheaters;
  root["moviesHome"]        = s.moviesHome;
  root["animeMovies"]       = s.animeMovies;
  root["animeSeries"]       = s.animeSeries;
  root["animeEnglish"]      = s.animeEnglish;
  root["animeMinScore"]     = s.animeMinScore;
  root["moviesDouble"]      = s.moviesDouble;
  root["carouselCodex"]     = s.carouselCodex;
  root["carouselCopilot"]   = s.carouselCopilot;
  root["carouselAntigravity"] = s.carouselAntigravity;
  root["carouselStatus"]    = s.carouselStatus;
  root["statusOfflineOnly"] = s.statusOfflineOnly;
  root["carouselOrder"]     = s.carouselOrder;
  root["httpTimeout"]       = s.httpTimeout;
  root["brightness"]        = s.brightness;
  root["autoBrightness"]    = s.autoBrightness;
  root["luxBrightness"]     = s.luxBrightness;
  root["luxRef"]            = s.luxRef;
  root["backlightInverted"] = s.backlightInverted;
  root["rotation"]          = s.rotation;
  root["toneR"]             = s.toneR;
  root["toneG"]             = s.toneG;
  root["toneB"]             = s.toneB;
  root["toneSat"]           = s.toneSat;

  // Feature slices
  s.usage.toJson(root["usage"].to<JsonObject>());
  s.radar.toJson(root["radar"].to<JsonObject>());
  s.clock.toJson(root["clock"].to<JsonObject>());
  s.calendar.toJson(root["calendar"].to<JsonObject>());
}

// Apply only the keys that are present (partial update friendly). Accepts both
// the nested layout and the legacy flat layout (feature keys at the top level).
void settingsApplyJson(Settings& s, JsonObjectConst root) {
  if (root["hostname"].is<const char*>()) s.hostname = root["hostname"].as<String>();

  if (root["wifi"].is<JsonArrayConst>()) {
    // The list is authoritative when present (order = try priority, missing
    // row = deletion). A blank password keeps the stored one, matched by SSID
    // so rows survive reordering.
    WifiCred old[MAX_WIFI_NETS];
    uint8_t oldCount = s.wifiCount;
    for (uint8_t i = 0; i < oldCount; i++) old[i] = s.wifi[i];

    s.wifiCount = 0;
    for (JsonObjectConst e : root["wifi"].as<JsonArrayConst>()) {
      if (s.wifiCount >= MAX_WIFI_NETS) break;
      const char* ssid = e["ssid"] | "";
      if (!ssid[0]) continue;                // skip blank rows
      WifiCred& dst = s.wifi[s.wifiCount];
      dst.ssid = ssid;
      const char* pass = e["pass"] | "";
      dst.pass = pass;
      if (!pass[0])
        for (uint8_t i = 0; i < oldCount; i++)
          if (old[i].ssid == dst.ssid) { dst.pass = old[i].pass; break; }
      // Empty or invalid ip: DHCP. No "ip" key at all (an old cached page): keep what was stored.
      dst.ip = dst.gw = dst.mask = dst.dns = 0;
      if (e["ip"].is<const char*>()) {
        IPAddress a, g, m, d;
        if (a.fromString(e["ip"] | "") && g.fromString(e["gw"] | "") && m.fromString(e["mask"] | "") &&
            staticIpValid(a, g, m)) {
          dst.ip = a; dst.gw = g; dst.mask = m;
          if (d.fromString(e["dns"] | "")) dst.dns = d;
        }
      } else {
        for (uint8_t i = 0; i < oldCount; i++)
          if (old[i].ssid == dst.ssid) {
            dst.ip = old[i].ip; dst.gw = old[i].gw; dst.mask = old[i].mask; dst.dns = old[i].dns;
            break;
          }
      }
      s.wifiCount++;
    }
  } else if (root["staSsid"].is<const char*>()) {
    // Legacy single-network layout (pre-2.4 config.json or an old cached web
    // page): it becomes/updates the primary network, extras stay untouched.
    String ssid = root["staSsid"].as<String>();
    if (ssid.length()) {
      if (s.wifi[0].ssid != ssid) s.wifi[0].ip = 0;   // a fixed address belongs to its network
      s.wifi[0].ssid = ssid;
      if (root["staPass"].is<const char*>()) {
        String p = root["staPass"].as<String>();
        if (p.length() > 0) s.wifi[0].pass = p;   // blank = keep
      }
      if (s.wifiCount < 1) s.wifiCount = 1;
    }
  }
  if (root["apSsid"].is<const char*>()) s.apSsid = root["apSsid"].as<String>();
  // AP password: apply as-is when present (empty allowed => open AP).
  if (root["apPass"].is<const char*>()) s.apPass = root["apPass"].as<String>();

  // Daemon IP filter: apply as-is when present (empty allowed => accept a
  // push from anywhere, the default).
  if (root["daemonIp"].is<const char*>()) s.daemonIp = root["daemonIp"].as<String>();

  if (root["mode"].is<const char*>()) {
    String m = root["mode"].as<String>();
    s.mode = m.equalsIgnoreCase("radar")    ? MODE_RADAR
           : m.equalsIgnoreCase("usage")    ? MODE_USAGE
           : m.equalsIgnoreCase("agenda")   ? MODE_CAL_AGENDA
           : m.equalsIgnoreCase("agenda2")  ? MODE_CAL_AGENDA  // Legacy standalone page 2 becomes rotating agenda.
           : m.equalsIgnoreCase("weather")  ? MODE_CAL_WEATHER
           : m.equalsIgnoreCase("hourly") ? MODE_CAL_HOURLY
           : m.equalsIgnoreCase("forecast") ? MODE_CAL_FORECAST
           : m.equalsIgnoreCase("indoor") ? MODE_CAL_INDOOR
           : m.equalsIgnoreCase("zai")      ? MODE_ZAI
           : m.equalsIgnoreCase("codex")    ? MODE_CODEX
           : m.equalsIgnoreCase("copilot")  ? MODE_COPILOT
           : m.equalsIgnoreCase("antigravity") ? MODE_ANTIGRAVITY
           // "openrouter" (page removed 2026-10-31) falls through to the carousel
           : m.equalsIgnoreCase("status")     ? MODE_STATUS
           : m.equalsIgnoreCase("album")      ? MODE_ALBUM
           : m.equalsIgnoreCase("movies")     ? MODE_MOVIES
           : MODE_CAROUSEL;
  }
  if (root["carouselSec"].is<int>())      s.carouselSec = constrain((int)root["carouselSec"], 5, 3600);
  if (root["carouselDelaySec"].is<int>()) s.carouselDelaySec = constrain((int)root["carouselDelaySec"], 0, 900);
  if (root["carouselUsage"].is<bool>())   s.carouselUsage = root["carouselUsage"];
  if (root["carouselRadar"].is<bool>())   s.carouselRadar = root["carouselRadar"];
  if (root["carouselAgenda"].is<bool>())  s.carouselAgenda = root["carouselAgenda"];
  if (root["carouselAgenda2"].is<bool>()) s.carouselAgenda2 = root["carouselAgenda2"];
  if (root["carouselWeather"].is<bool>()) s.carouselWeather = root["carouselWeather"];
  if (root["carouselHourly"].is<bool>()) s.carouselHourly = root["carouselHourly"];
  if (root["carouselForecast"].is<bool>()) s.carouselForecast = root["carouselForecast"];
  if (root["carouselIndoor"].is<bool>()) s.carouselIndoor = root["carouselIndoor"];
  if (root["carouselZai"].is<bool>())     s.carouselZai = root["carouselZai"];
  if (root["carouselAlbum"].is<bool>())   s.carouselAlbum = root["carouselAlbum"];
  if (root["carouselMovies"].is<bool>())  s.carouselMovies = root["carouselMovies"];
  if (root["moviesTheaters"].is<bool>())  s.moviesTheaters = root["moviesTheaters"];
  if (root["moviesHome"].is<bool>())      s.moviesHome = root["moviesHome"];
  if (root["animeMovies"].is<bool>())     s.animeMovies = root["animeMovies"];
  if (root["animeSeries"].is<bool>())     s.animeSeries = root["animeSeries"];
  if (root["animeEnglish"].is<bool>())    s.animeEnglish = root["animeEnglish"];
  if (root["animeMinScore"].is<int>()) s.animeMinScore = constrain((int)root["animeMinScore"], 50, 95);
  if (root["moviesDouble"].is<bool>())    s.moviesDouble = root["moviesDouble"];
  if (root["carouselCodex"].is<bool>())   s.carouselCodex = root["carouselCodex"];
  if (root["carouselCopilot"].is<bool>()) s.carouselCopilot = root["carouselCopilot"];
  if (root["carouselAntigravity"].is<bool>()) s.carouselAntigravity = root["carouselAntigravity"];
  if (root["carouselStatus"].is<bool>()) s.carouselStatus = root["carouselStatus"];
  if (root["statusOfflineOnly"].is<bool>()) s.statusOfflineOnly = root["statusOfflineOnly"];
  if (root["carouselOrder"].is<const char*>()) s.carouselOrder = root["carouselOrder"].as<String>();

  if (root["httpTimeout"].is<int>())        s.httpTimeout = constrain((int)root["httpTimeout"], 1000, 20000);
  if (root["brightness"].is<int>())         s.brightness = constrain((int)root["brightness"], 0, 100);
  if (root["autoBrightness"].is<bool>())    s.autoBrightness = root["autoBrightness"];
  if (root["luxBrightness"].is<bool>())     s.luxBrightness = root["luxBrightness"];
  if (root["luxRef"].is<int>())             s.luxRef = constrain((int)root["luxRef"], 5, 200);
  if (root["backlightInverted"].is<bool>()) s.backlightInverted = root["backlightInverted"];
  if (root["rotation"].is<int>())           s.rotation = (uint8_t)(((int)root["rotation"]) & 3);
  if (root["toneR"].is<int>())   s.toneR   = constrain((int)root["toneR"], 0, 100);
  if (root["toneG"].is<int>())   s.toneG   = constrain((int)root["toneG"], 0, 100);
  if (root["toneB"].is<int>())   s.toneB   = constrain((int)root["toneB"], 0, 100);
  if (root["toneSat"].is<int>()) s.toneSat = constrain((int)root["toneSat"], 0, 200);

  // Feature slices: prefer the nested object; fall back to the top level so a
  // legacy flat config.json (or a legacy POST) still applies -- the old shared
  // "pollSec" seeds the usage cadence on first upgrade.
  JsonObjectConst u = root["usage"].is<JsonObjectConst>() ? root["usage"].as<JsonObjectConst>() : root;
  s.usage.fromJson(u);
  // Radar has no legacy flat layout; only apply when its nested object is present.
  if (root["radar"].is<JsonObjectConst>()) s.radar.fromJson(root["radar"].as<JsonObjectConst>());
  if (root["clock"].is<JsonObjectConst>()) s.clock.fromJson(root["clock"].as<JsonObjectConst>());
  if (root["calendar"].is<JsonObjectConst>()) s.calendar.fromJson(root["calendar"].as<JsonObjectConst>());
}
