<p align="center">
  <img src="docs/src/assets/logo.svg" alt="smalltv-mod" width="96" />
</p>

<h1 align="center">smalltv-mod</h1>

> **Fork note:** this fork ([`kittipitch/smalltv-mod`](https://github.com/kittipitch/smalltv-mod))
> adds, on top of upstream `giovi321/smalltv-mod`:
> - A **Claude Code usage** mode (5h/7d quota, animated mascot, configurable
>   bar-fill direction)
> - **z.ai, Codex CLI, and Google Antigravity CLI** quota pages (each with its
>   own real logo and a two-card layout: quota % + reset/expiry countdown)
> - An **Agenda + Weather/AQI** mode (Google Calendar events — up to 6, split
>   across two rotating pages, color-coded per source calendar, multi-day
>   events shown as a compact date range ("Aug 10-11") instead of looking
>   like a same-day event — current weather/rain%/condition, 6-band AQI +
>   PM2.5, city name, plus a next-3-hours weather page and a small bell +
>   optional frame on events starting within the hour)
> - **Weather icons know day from night**, and say when it's heavy: a clear sky
>   draws a **crescent moon** after dark instead of the sun (from the icon
>   font's own `wi-night-clear` glyph, sized to sit with its neighbours rather
>   than loom over them), and the condition line gains a **`+`** for the heavy
>   end of each group — `Rain+`, `Storm+` — so a violent downpour no longer
>   renders identically to a light drizzle. Night comes from the weather API's
>   own `is_day` for your coordinates, not from the daemon host's clock, and a
>   daemon that doesn't send it simply keeps the sun
> - **Plane radar**, live (not disabled — see below), and it now falls back to
>   the weather-location setting if its own home lat/lon isn't set, so you
>   don't have to enter your location twice
> - A **Movies** page: one Rotten Tomatoes Certified Fresh movie an hour (poster,
>   Tomatometer, Popcorn score, release year; in theaters and/or at home), fed by
>   the daemon's `--movies`, taking turns hour by hour with well-rated anime from
>   MyAnimeList's current and previous season (star score, members, season)
> - **User-configurable carousel rotation order** — drag modes into whatever
>   order you want in the web UI, not just on/off checkboxes
> - **Optional daemon source-IP filter** — restrict data pushes (usage/
>   calendar/weather/quota pages) to one IP, so a daemon pointed at the
>   wrong device can't overwrite the screen (not a security feature — this
>   is plaintext HTTP, LAN-only)
> - **Display color correction** — per-channel R/G/B gain + saturation sliders
> - All fed by a companion daemon ([`clawdmeter-daemon`](https://github.com/kittipitch/clawdmeter-daemon))
>   that pushes usage/calendar/weather/z.ai/Codex/Copilot/Antigravity data over WiFi —
>   the device itself never calls any of those APIs directly.
>
> Start with **[CLAUDE-USAGE-GUIDE.md](CLAUDE-USAGE-GUIDE.md)** for the full
> setup walkthrough (flashing, WiFi setup, daemon install, optional
> calendar/weather/daemon-IP setup).

<p align="center">
  <a href="https://github.com/kittipitch/smalltv-mod/actions/workflows/build.yml"><img src="https://github.com/kittipitch/smalltv-mod/actions/workflows/build.yml/badge.svg" alt="Build"></a>
  <a href="https://github.com/kittipitch/smalltv-mod/actions/workflows/docs.yml"><img src="https://github.com/kittipitch/smalltv-mod/actions/workflows/docs.yml/badge.svg" alt="Docs"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-WTFPL-blue.svg" alt="License: WTFPL"></a>
  <img src="https://img.shields.io/badge/platform-ESP8266%20%7C%20ESP32--C2%20%7C%20ESP32-informational" alt="ESP8266, ESP32-C2, and ESP32">
</p>

<p align="center">
  <a href="https://kittipitch.github.io/smalltv-mod/"><img src="https://img.shields.io/badge/Read_the_docs-2563eb?style=for-the-badge&logo=readthedocs&logoColor=white" alt="Read the documentation"></a>
</p>

> Not affiliated with GeekMagic or Anthropic. This firmware replaces the stock firmware entirely.

The GeekMagic SmallTV is a cheap desk gadget: a little cube with a 1.54" colour screen, an ESP inside, and a USB-C port. This firmware throws away the stock apps and turns it into things you actually watch: a **Claude usage meter** with an animated mascot and your 5-hour and 7-day usage bars, plus matching quota pages for **z.ai, Codex CLI, and Google Antigravity CLI**; a **live plane radar** centred on your location, pulled from a free public feed; and an **agenda + weather/AQI** view fed from Google Calendar and a weather API. See [What it does](#what-it-does) for the full list. One image carries everything you enable; you switch between them (or rotate a carousel) in a built-in web UI, and you update over WiFi.

This firmware builds for five boards from one codebase. The original SmallTV runs an **ESP8266**; the **SmallTV-ultra** is the same ESP-12F hardware and screen, but its stock "Ultra" firmware and flash partitions block a normal OTA of this image, so it takes a two-step loader install (see [Flashing](#flashing)); a second version sold under the same "smart weather clock" look uses an **ESP32-C2 (ESP8684)** instead. A third build targets the **NMMiner NM-TV-154** (PCB marked "NM-TV-Miner"), a classic-ESP32 BTC lottery miner in the same cube with the same screen, confirmed working by a community tester in [issue #1](https://github.com/giovi321/smalltv-mod/issues/1). Pick yours below.

<p align="center">
  <img src="docs/public/assets/screen.svg" alt="The SmallTV running its modes: Claude usage, agenda and weather, and plane radar" width="900" />
</p>

## Which one do I have

Check the board before you build, because the variants flash differently.

| | SmallTV (ESP8266) | SmallTV-ultra | SmallTV (ESP32-C2) | NM-TV-154 (ESP32) |
|---|---|---|---|---|
| Photo | <img src="docs/public/assets/product-8266.png" alt="The SmallTV (ESP8266)" width="240"> | <img src="docs/public/assets/product-ultra.png" alt="The SmallTV-ultra" width="240"> | <img src="docs/public/assets/product-c2.png" alt="The SmallTV (ESP32-C2)" width="240"> | <img src="docs/public/assets/product-esp32.png" alt="The NM-TV-154 (ESP32)" width="240"> |
| MCU | ESP-12F (ESP8266), 4 MB flash | same ESP-12F (ESP8266), 4 MB flash | ESP32-C2 / ESP8684, 4 MB flash | ESP32-WROOM-32E, 4 MB flash |
| Build env | `smalltv` | `smalltv` | `smalltv_c2` | `smalltv_esp32` |
| Display | 1.54" 240×240 IPS ST7789 | same panel | same panel, RGB order | same panel |
| Flashing | OTA from the stock web UI, or UART header | two-step [loader](#flashing) then OTA, or UART | USB-C via the onboard CH340C (esptool) | USB via esptool |
| Tell-tale | ESP8266 module, no USB-serial chip | stock firmware branded "Ultra", OTA of this image fails with "Not Enough Space" | CH340C chip next to the USB-C port | PCB reads "NM-TV-Miner" |

The screens in the photos above are each unit's **stock firmware**, not this one, and they differ by model and firmware version (the ultra ships as a weather clock, the original as a ticker, and so on). Use the on-screen look as a first clue to which model you are holding, then confirm with the tell-tale row, because the binary and the install method differ per model. If your board has a **CH340C** chip beside the USB-C port and the main chip reads **ESP8684**, you have the ESP32-C2 model. Full teardown photos and pin maps are in [Hardware and variants](https://kittipitch.github.io/smalltv-mod/getting-started/hardware/).

### ⚠ "Pro" means two different devices

Two unrelated products are sold as "Pro", and they do not share a chip. Picking the wrong one means flashing an ESP32 image onto an ESP8266 or vice versa.

| | GeekMagic **SmallTV Pro** | vendor **SD PRO** (JUZIPi-tech) |
|---|---|---|
| Chip | classic **ESP32**, 8 MB flash | **ESP8266**, 4 MB |
| Build env | `smalltv_esp32_8mb` | **`smalltv_sdpro`** |
| Tell-tale | touch button on top | stock reports `SD EN V1.x` at `/version` |
| Stock OTA route | `/update` | `/update_ota`, field `update` |

Confirm the chip from the vendor's own image rather than from the word on the box — see below. A GeekMagic SmallTV Pro image carries an ESP32 header; an SD PRO one contains the literal string `Firmware ONLY supports ESP8266!!!`.

Note this fork builds five physical targets (ESP8266, SmallTV-ultra, ESP32-C2, NM-TV-154, and SD PRO) and does not yet include the `smalltv_esp32_8mb` (GeekMagic SmallTV Pro) env that upstream added. If you have that device, build from upstream.

### Vendor rebrands of the same cube

The four above are the models this firmware is known to run on. The same cube is also resold under other vendors' own firmware, and those units are **not** covered by the table — they differ in which OTA route their stock web UI exposes, not usually in the hardware. If your unit's stock UI is titled "Smart Weather Clock" but none of the tell-tales above fit, identify it before flashing anything:

- **Read the version endpoint.** `curl http://<device-ip>/version`. A string like `SD EN V1.1.7` means the vendor "SD PRO" firmware (JUZIPi-tech), not GeekMagic.
- **Find the real OTA route.** `/update` may 404 while an OTA panel still exists in the UI. Read the page's JavaScript for the actual endpoint and form field name — SD PRO uses `POST /update_ota` with the field named `update`, where the original SmallTV uses `POST /update`.
- **Confirm the MCU from the vendor's own image, not from the case.** Vendors usually publish their firmware; the first 32 bytes settle it. An entry point of `0x4010****` with `0x3fff****` segments is an ESP8266, so the `smalltv` env applies. An ESP32 or ESP32-C2 image looks different.
- **Keep the vendor image.** Most vendors do not publish every version they ship, and there is no way to dump the running image over HTTP, so your restore path may be a downgrade. Get it before you overwrite anything.

> **Now tested, and there is one way to destroy the device — read this first.**
> SD PRO is a supported target: build `smalltv_sdpro` (4M2M layout,
> `-D SDPRO_CS_GND` so GPIO15 is left alone; radar compiled out on
> every target, TLS kept in so self-update actually works). What is *not*
> safe is its stock updater. **It performs no free-space check: hand it an
> image bigger than the room it has and it replies `HTTP 200 OK`, writes
> past the end, and the unit never boots again** — dark screen, no WiFi, no
> AP, unaffected by a power cycle. Two units were lost that way. The `OK`
> only means the upload arrived; it never means it fit. Because this board
> has **no USB-serial chip** (USB-C is power only), there is no recovery
> over the network afterwards — only the internal UART pads.
>
> So install in two hops, never straight through the stock updater:
> `smalltv-mod-loader.bin` (315,920 B) to `POST /update_ota` field `update`,
> then `smalltv-mod-firmware-sdpro.bin` (708,224 B, fits the loader's own
> ~2.8 MB OTA slot) to the loader's `POST /update` field `firmware`. Between
> the two the screen is dark and the device leaves the network — that is
> the loader working, not a brick; it answers `200` on `/update` and `404`
> on `/`. Full walkthrough in
> [Flashing](https://kittipitch.github.io/smalltv-mod/getting-started/flashing/).

## What it does

> **The stock/crypto ticker upstream ships has been removed from this fork
> entirely** — the `features/ticker/` module, its Yahoo/cash.ch/GitHub/webhook
> sources, the web UI tab, and the scheduled workflow that published quotes are
> all deleted, not just compiled out. This fork's deployment is a dedicated
> Claude-usage meter, not a general-purpose gadget. If you want a ticker, use
> [upstream giovi321/smalltv-mod](https://github.com/giovi321/smalltv-mod),
> which still carries it.
>
> The plane radar below still exists in the code but is compiled OUT of every
> prebuilt image and every `pio run` env here (`-D WITH_RADAR=0`, plus
> `features/radar/` excluded from the build). Re-enable it by editing
> `platformio.ini` if you want a build that carries it.
- **Claude usage meter.** An animated pixel mascot plus your 5-hour and 7-day usage as big percentages with fill bars and reset countdowns. It is fed over WiFi by the [clawdmeter-daemon](https://github.com/kittipitch/clawdmeter-daemon) on your PC. The mascot animates while the device is waiting for its first data after a boot; once data has arrived and then goes stale, the page says **DAEMON OFFLINE** with the age of the last reading instead, so a dead feed can't be mistaken for a live one. Running several devices, the daemon discovers them over mDNS and pushes to all of them.
- **Plane radar.** A scope centred on your location with nearby aircraft as heading triangles, speed vectors, and callsign or altitude labels, from the free [adsb.fi](https://adsb.fi) API or a LAN webhook. Marker size, an altitude filter, and label decluttering are configurable.
- **z.ai, Codex CLI, and Google Antigravity CLI quota pages.** Each its own logo, a quota-% fill bar per window, and a reset/expiry countdown — the same two-card layout as the Claude usage page, fed by the same daemon. The reset countdown is right-aligned on every quota card. On the Antigravity page the lower card splits in two halves (`7d ... Fl` for Gemini, `7d ... Ar` for the separate Gemini 4 Argon limit) when your account has an Argon quota, and the header shows the Antigravity logo.
- **GitHub Copilot quota page.** The Premium allowance as the whole card on top, with Chat and Code percentages as halves below it, fed by the daemon through the GitHub CLI.
- **Agenda + Weather/AQI.** Your next few Google Calendar events (up to 6, split across two rotating pages if you have that many), color-coded by source calendar, multi-day events shown as a compact date range instead of looking like a same-day event. A separate page shows current temperature, rain %, condition, city name, and a 6-band color-coded AQI + PM2.5 reading, plus a 3-day forecast page. The small "now" AQI after the main AQI comes from the source picked in the web UI under **Outdoor AQI source**: **WAQI (measured)**, the nearest air-quality station (the default), or **Open-Meteo (estimated)**, the model value. The daemon pushes both (`aqiWaqi`, `aqiOpenMeteo`); the device falls back to the other source, then to the older `aqiNow` field, so an old daemon still works. Calendar comes only from the daemon. Weather and AQI are pushed by the daemon too, but the device also has its own direct Open-Meteo fallback: if the daemon goes quiet it fetches the forecast and air quality itself over plain HTTP, so a device with no daemon still shows weather. That fallback doubles as the device's reachability probe (see the offline notices below). A **next-3-hours page** follows: one thin line per upcoming hour with the hour ("08h"), icon + condition word, temperature with a degree sign, AQI on the left and rain % on the right, and a moon icon for clear hours after dark. Events that start within the hour get a **small bell** by their time and an optional light-grey frame (web-UI checkbox "Frame events starting within the hour", on by default). The weather pages repaint only when their data changes, so the daemon's periodic pushes no longer make them flicker, and temperatures on the 3-day and hourly pages carry a degree sign.
- **Movies.** One Rotten Tomatoes Certified Fresh movie an hour, from this year or last: the title in bold yellow capitals across the top on a see-through banner ("Season 2" prints as "S2"), the poster on the left, and on the right one card with the Tomatometer, the Popcorn score and the release year, with a clapperboard (in theaters) or a TV (at home). Tick In theaters, At home, or both; every movie in the list is shown once before any repeats, in a random order (a fresh shuffle each round). The [clawdmeter-daemon](https://github.com/kittipitch/clawdmeter-daemon) (`--movies`) reads the lists and sends the posters; the device keeps at most two on flash. **Anime** (MyAnimeList) takes turns with the movies hour by hour: shows of this season and the last with at least the star threshold (menu 5.0 to 9.5, default 7.5) and 50,000 members, no long-running, adult or kids titles; the card shows a star with the score, the member count and the season (`Fall 26`). Tick Anime movies and/or Anime series (TV, ONA, OVA), and English anime titles for the English name instead of the romaji one.
- **It tells you when it is offline, and which side broke.** The device
  classifies its own link and takes over the screen after 30 s rather than
  quietly showing stale numbers. **DEVICE OFFLINE** (red) means this device
  cannot reach the network — `no wifi` when the association is gone, or
  `no internet` when it is associated but two independent hosts both failed to
  answer, in which case it also prints the IP it is associated at so you know
  where to look. **DAEMON OFFLINE** (yellow) means the opposite: the device is
  fine and every other page still has its data, only the feed stopped. Both
  notices show how long it has been that way. An HTTP error from a server —
  a 429, a 500, an unparseable body — counts as proof the link is UP, so a
  flaky API never fakes an outage.
- **Web UI for everything.** Join WiFi (up to 4 saved networks, each with an optional fixed IP), pick the mode or a carousel that rotates through them, manage the symbol list, set brightness, orientation, and colours, set an NTP timezone and a nightly dimming schedule (night brightness, 0 = screen off), and back up or restore the whole configuration as a file. First boot creates a `SmallTV-Setup` hotspot with a captive portal.
- **Updates over WiFi.** Every board pulls the newest release from GitHub itself from the web UI's Update tab, or takes a manual firmware upload from the browser. On the ESP8266 the download runs at boot (the device reboots twice). **Warning: ESP8266 devices on firmware 2.6.1 or older cannot self-update** (the updater itself was broken; it fails with "connection failed"). Update those once manually: upload `smalltv-mod-firmware.bin` from the [Releases page](https://github.com/kittipitch/smalltv-mod/releases) in the Update tab. From 2.7.0 on, self-update works everywhere.

## Get the firmware

You do not need a toolchain. GitHub Actions builds the images for all five boards.

- Every push: the **Actions** tab, latest `build` run, download the firmware artifact.
- Tagged releases (`vX.Y.Z`): attached to the [Releases](releases) page.

Or [build it yourself](#building-from-source).

## Flashing

The right method depends on your board. The steps below are the short version; the [Flashing guide](https://kittipitch.github.io/smalltv-mod/getting-started/flashing/) covers recovery, backups, and troubleshooting.

**SmallTV (ESP8266).** The stock firmware exposes an OTA updater, so you can install this without opening the device. Find its IP, browse to `http://<device-ip>/update`, and upload `smalltv-mod-firmware.bin`. Back up the stock image first if you might want it back.

**SmallTV-ultra.** Same ESP8266 hardware, but the stock "Ultra" firmware reserves most of the flash for image storage, so its OTA slot is too small for the vendor's own updater. Install in two steps, no soldering: flash `smalltv-mod-loader.bin` at `http://<device-ip>/update` (it fits the small slot), join the open `SmallTV-Loader` AP it opens at `192.168.4.1`, then upload **`smalltv-mod-firmware.bin`** at `http://192.168.4.1/update`. There is just the one build now (radar out, TLS in) — 714,752 B in the current release (main-branch builds run a little larger and fit the same way), which fits the loader's own ~2.8 MB OTA slot with room to spare. UART is the fallback for both hops: `esptool write_flash 0x0 smalltv-mod-firmware.bin`.

**SmallTV (ESP32-C2).** Flash over the USB-C cable with esptool, which talks to the onboard CH340C. Auto-reset works, so no button is needed. Back up the stock image first, then write `smalltv-mod-firmware-c2.factory.bin` from the [Releases](releases) page:

```bash
# back up the original 4 MB image first
python -m esptool --chip esp32c2 --port COM3 read_flash 0x0 0x400000 stock-backup.bin

# write this firmware (merged image at 0x0)
python -m esptool --chip esp32c2 --port COM3 --baud 921600 write_flash 0x0 smalltv-mod-firmware-c2.factory.bin
```

**NM-TV-154 (ESP32).** Flash over USB with esptool the same way as the C2, with `--chip esp32` and `smalltv-mod-firmware-esp32.factory.bin` from the [Releases](releases) page (or a local `pio run -e smalltv_esp32` build). Back up the stock image first (`read_flash 0x0 0x400000 stock-backup.bin`).

**SD PRO (vendor JUZIPi-tech clone, ESP8266).** See ["Pro" means two different devices](#pro-means-two-different-devices) above to confirm this is actually what you have — and read the warning there before uploading anything, since this board's stock updater can brick itself with no network recovery path. Two-step install like the Ultra, no soldering:

```bash
IP=<device-ip>
# confirm it's still stock first
curl -s -o /dev/null -w '%{http_code}\n' http://$IP/api/status   # want 404

# 1) loader, into the VENDOR's own updater -- field name is "update"
curl -m 180 -H 'Expect:' -F "update=@smalltv-mod-loader.bin" http://$IP/update_ota
# screen goes dark, device leaves your LAN -- expected, this is the loader
# booting (it has no display code and no saved WiFi). Join the open
# SmallTV-Loader access point it now opens, then confirm it's alive there:
curl -o /dev/null -w '%{http_code}\n' http://192.168.4.1/update   # want 200
curl -o /dev/null -w '%{http_code}\n' http://192.168.4.1/         # want 404

# 2) real firmware, into the LOADER's updater -- field name is "firmware"
curl -m 300 -H 'Expect:' -F "firmware=@smalltv-mod-firmware-sdpro.bin" http://192.168.4.1/update
# "Update Success! Rebooting..." means it's verified and written
```

It then boots into the usual `SmallTV-Setup` portal — continue at [First-time setup](#first-time-setup) below. **Never upload the generic `smalltv-mod-firmware.bin` to this board, at any hop** — only `smalltv-mod-firmware-sdpro.bin` fits, even through the loader.

After the first flash, every board updates from the browser under the web UI's Update tab.

## First-time setup

1. On first boot the device shows **SETUP MODE** and creates an open `SmallTV-Setup` hotspot.
2. Join it. A captive portal should open; if not, browse to `http://192.168.4.1`.
3. Open **WiFi**, scan, pick your 2.4 GHz network, enter the password, and save. The device reboots and joins.
   If the page stays on **Loading...** and the tabs won't respond, try a phone, or save the network from a terminal while still on `SmallTV-Setup` (details and caveats in the [setup guide](https://kittipitch.github.io/smalltv-mod/getting-started/setup/#if-the-setup-page-wont-finish-loading)):
   `curl -s -m 20 -H 'Content-Type: application/json' -d '{"wifi":[{"ssid":"YOUR_SSID","pass":"YOUR_PASSWORD"}]}' http://192.168.4.1/api/config`
4. It shows the network, its IP, and its `http://<hostname>.local` address on screen. Browse to either one.
5. Open **Usage** and point the device at the [clawdmeter-daemon](https://github.com/kittipitch/clawdmeter-daemon) on your PC — set its URL here (pull), or leave it blank and run the daemon with `--push-to <hostname>.local` (push).

The [First-time setup guide](https://kittipitch.github.io/smalltv-mod/getting-started/setup/) walks through the web UI tab by tab.

## Keep your own notes in a third, private repo

You end up with three repos: these two public ones, which you clone and pull
updates from, and one of your own that you create and keep **private**.

| Repo | Yours? | What it holds |
|---|---|---|
| [smalltv-mod](https://github.com/kittipitch/smalltv-mod) | public, clone it | The firmware. Flash it, pull updates, re-flash |
| [clawdmeter-daemon](https://github.com/kittipitch/clawdmeter-daemon) | public, clone it | The service that feeds the device. Run it, pull updates, restart |
| *your own setup repo* | **you create it, private** | Everything specific to *you* |

Make the third one yourself (`gh repo create my-smalltv-setup --private`, or
the **New repository** button with **Private** ticked). Put in it the things
that are true only of your setup, and that must never land in a public repo:

- Which boards you own, their hostnames, MAC addresses, and where each one sits
- Your WiFi details, and which radio/SSID the 2.4 GHz-only ESP8266 actually joins
- The exact daemon command line you run, your calendar IDs, your service-account
  filename, your weather coordinates, your timezone
- What broke, what fixed it, and which firmware version each unit is on

Keep real secrets (service-account JSON, API tokens, `.env`) out of git entirely
— even a private repo — and note in that repo only *where* on your machine they
live. This split is the same one this project uses: the code is public, the
setup notes are not.

Pulling updates afterwards is just:

```sh
cd smalltv-mod          && git pull   # then re-flash, see "Flashing" above
cd ../clawdmeter-daemon && git pull   # then restart the service
```

Watch the [releases page](https://github.com/kittipitch/smalltv-mod/releases)
(**Watch → Custom → Releases**) to be told when there is something to pull.

## Documentation

Full docs live at **[kittipitch.github.io/smalltv-mod](https://kittipitch.github.io/smalltv-mod/)**:

- [Hardware and variants](https://kittipitch.github.io/smalltv-mod/getting-started/hardware/) with pin maps for every board
- [Flashing](https://kittipitch.github.io/smalltv-mod/getting-started/flashing/) and [first-time setup](https://kittipitch.github.io/smalltv-mod/getting-started/setup/)
- The modes: [Claude usage](https://kittipitch.github.io/smalltv-mod/features/usage/), [plane radar](https://kittipitch.github.io/smalltv-mod/features/radar/)
- **Setup guides for the parts people get stuck on:**
  [Google Calendar (service account)](https://kittipitch.github.io/smalltv-mod/getting-started/google-calendar/) — click by
  click, with the calendar-share step everyone misses;
  [what the daemon needs installed](https://kittipitch.github.io/smalltv-mod/getting-started/daemon-requirements/) — per
  feature, including `translate-shell` for non-English event titles;
  [sharing your laptop's WiFi](https://kittipitch.github.io/smalltv-mod/getting-started/sharing-wifi/) — when you need a
  2.4 GHz hotspot and how to make one on macOS, Ubuntu or Windows
- [Keep the daemon running](https://kittipitch.github.io/smalltv-mod/getting-started/keep-it-running/) — autostart on Windows/macOS/Linux, and a systemd user service for a headless Pi
- [Letting an agent drive a browser](https://kittipitch.github.io/smalltv-mod/reference/agent-browsers/) — hand the clicking
  to Claude Code or Codex (BrowserOS neo, ego lite on macOS or Windows, or an MCP server driving Chrome on any desktop OS). No Docker
- [Building from source](https://kittipitch.github.io/smalltv-mod/reference/building/), and [recovery](https://kittipitch.github.io/smalltv-mod/reference/recovery/)

## Building from source

Requires [PlatformIO](https://platformio.org/). Pick the env for your board:

```bash
pio run -e smalltv                 # ESP8266 (original SmallTV or Ultra, USB or OTA)
pio run -e smalltv_loader          # tiny OTA trampoline, any ESP8266 target
pio run -e smalltv_sdpro           # SD PRO clone -- always use this, not smalltv
pio run -e smalltv_c2              # ESP32-C2
pio run -e smalltv_esp32           # NM-TV-154 (classic ESP32)
pio run -e smalltv_c2 -t upload    # build + flash the C2 over USB-C
pio device monitor -e smalltv_c2   # serial logs @ 115200
```

All targets share one codebase. Chip and board differences live in `src/Platform.h` and the per-board pin headers (`src/board_esp8266.h`, `src/board_esp32c2.h`, `src/board_esp32.h`); the feature modes and the web UI are identical across all of them. The stock ticker is gone from this fork's code entirely, and every env compiles out the plane radar (`-D WITH_RADAR=0`, plus `features/radar/` excluded from the build) — this fork's own deployment is a dedicated Claude-usage meter, one build per device, not a general-purpose gadget; edit `platformio.ini` if you want the radar back. TLS stays in (it's what makes the GitHub self-updater work); pass `-D WITH_TLS=0` on top for a build that drops it too. See [Building from source](https://kittipitch.github.io/smalltv-mod/reference/building/) for the project layout and the ESP32 toolchain notes.

The PC-side usage daemon lives in its own repo: [clawdmeter-daemon](https://github.com/kittipitch/clawdmeter-daemon).

## Credits and references

- GeekMagic SmallTV and SmallTV-Pro, the original product and stock firmware ([GeekMagicClock/smalltv-pro](https://github.com/GeekMagicClock/smalltv-pro)).
- Pin maps and hardware notes from the ESPHome and Tasmota communities:
  - [ViToni/esphome-geekmagic-smalltv](https://github.com/ViToni/esphome-geekmagic-smalltv)
  - [Installing ESPHome on a new smart weather clock (HA community)](https://community.home-assistant.io/t/installing-esphome-on-new-smart-weather-clock-wifi-weather-station-display/1006172), which documented the ESP32-C2 pin map
  - [Puddle of Code, My Own GeekMagic SmallTV](https://puddleofcode.com/story/my-own-geekmagic-smalltv/)
  - [NMMiner's NM-TV-154 custom firmware guide](https://www.nmminer.com/2026/03/02/how-to-develop-nm-tv-custom-firmware/), which documents the NM-TV-154 pin map
- The plane radar's look reimplements [MatixYo/ESP32-Plane-Radar](https://github.com/MatixYo/ESP32-Plane-Radar), a sonar-style ADS-B radar for a 1.28" round display: heading triangles, speed vectors, callsign and altitude tags, and rim dots for out-of-range traffic all come from that design.
- Claude usage mode reimplements [clawdmeter](https://github.com/HermannBjorgvin/Clawdmeter) for this hardware; the mascot frames come from [claudepix](https://claudepix.vercel.app).
- Movies page icons (tomato, popcorn, clapperboard, television, star, busts in silhouette) are [Twemoji](https://github.com/jdecked/twemoji) graphics, licensed [CC-BY 4.0](https://creativecommons.org/licenses/by/4.0/); `scripts/gen_movie_icons.py` scales them to 28 px.
- Libraries: [Arduino_GFX](https://github.com/moononournation/Arduino_GFX), [ArduinoJson](https://arduinojson.org/).

## License

[WTFPL](LICENSE). Do What The F*ck You Want To Public License.
