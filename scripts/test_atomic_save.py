#!/usr/bin/env python3
"""saveSettings() must never truncate config.json in place: a power cut mid-write would leave an empty config and
lose Wi-Fi. It writes a temp file, checks the byte count, then renames over the real one (the same pattern Movies
and Album use). Static check of src/Settings.cpp. Run from the repo root."""
import re
from pathlib import Path

src = (Path(__file__).resolve().parents[1] / "src/Settings.cpp").read_text()
fn = src[src.index("bool saveSettings("):]
fn = fn[:fn.index("\n}\n")]
assert not re.search(r'LittleFS\.open\(\s*CONFIG_PATH\s*,\s*"w"', fn), "still truncates CONFIG_PATH in place"
assert re.search(r'LittleFS\.open\(\s*CONFIG_TMP_PATH\s*,\s*"w"', fn), "must write the temp file"
assert "LittleFS.rename(CONFIG_TMP_PATH, CONFIG_PATH)" in fn, "must rename the temp file over the config"
assert "LittleFS.remove(CONFIG_TMP_PATH)" in fn, "a failed write must not leave the temp file behind"
assert re.search(r"\.size\(\)", fn), "must check the written size before the rename"
assert "CONFIG_TMP_PATH" in src.split("bool saveSettings(")[0] or "CONFIG_TMP_PATH" in (Path(__file__).resolve().parents[1] / "src/config.h").read_text(), "CONFIG_TMP_PATH undefined"
print("ok")
