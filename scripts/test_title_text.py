#!/usr/bin/env python3
"""Movie/anime title text: compile the title helpers from MoviesMode.cpp on the host and check what
they do. The title prints in bold yellow ALL CAPS on a see-through banner fitted to each line (owner
2026-11-01). Run from the repo root."""
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
cpp = (root / "src/features/movies/MoviesMode.cpp").read_text()
code = cpp[cpp.index("// ---- title text"):cpp.index("// ---- end title text")]
src = r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>
''' + code + r'''
static void check(const char* got, const char* want) {
  if (strcmp(got, want)) { printf("got '%s' want '%s'\n", got, want); assert(0); }
}
int main() {
  assert(kTitleY == 8 && kTitlePitch == 18);   // keep the harness using every helper (kTitleY 4 -> 8: owner 2026-12-09)
  char up[64];
  strcpy(up, "Sousou no Frieren");
  upperAscii(up);
  check(up, "SOUSOU NO FRIEREN");
  strcpy(up, "The Apothecary Diaries 3");
  upperAscii(up);
  check(up, "THE APOTHECARY DIARIES 3");     // digits and spaces untouched

  // "SEASON 2" and "2ND SEASON" both shorten to "S2" (owner 2026-11-01).
  const char* cases[][2] = {
    {"AO ASHI SEASON 2", "AO ASHI S2"},
    {"KOORI NO JOUHEKI 2ND SEASON", "KOORI NO JOUHEKI S2"},
    {"KUSURIYA NO HITORIGOTO 3RD SEASON", "KUSURIYA NO HITORIGOTO S3"},
    {"SHOW 1ST SEASON PART 2", "SHOW S1 PART 2"},
    {"SHOW SEASON 12 PART 2", "SHOW S12 PART 2"},
    {"SEASON 3", "S3"},
    {"THE LAST SEASON", "THE LAST SEASON"},       // no number: keep
    {"SEASONS 2", "SEASONS 2"},                   // another word
    {"OFFSEASON 2", "OFFSEASON 2"},               // inside a word
    {"SEASON", "SEASON"},
    {"FRIEREN", "FRIEREN"},
    {"", ""},
  };
  for (auto& c : cases) { strcpy(up, c[0]); shortSeason(up); check(up, c[1]); }

  char lines[2][kTitleCols + 1], w[64];
  strcpy(w, "kusuriya no hitorigoto"); upperAscii(w);
  assert(wrapTitle(w, lines) == 2);
  check(lines[0], "KUSURIYA NO");
  check(lines[1], "HITORIGOTO");
  strcpy(w, "frieren"); upperAscii(w);
  assert(wrapTitle(w, lines) == 1);
  check(lines[0], "FRIEREN");
  strcpy(w, "a very long movie title that will not fit on one"); upperAscii(w);
  assert(wrapTitle(w, lines) == 2);
  check(lines[1] + strlen(lines[1]) - 3, "...");                       // ends in "..."

  // Banner: only as tall as the lines in use, only as wide as each line's letters, inside the poster.
  assert(titleBandRow(0, 6) && titleBandRow(0, 23) && !titleBandRow(0, 5) && !titleBandRow(0, 24));   // kTitleY 8: rows top-2 .. top+15
  assert(titleBandRow(1, 24) && titleBandRow(1, 41) && !titleBandRow(1, 23) && !titleBandRow(1, 42));
  int x0, x1;
  titleBandX("TUNER", 160, &x0, &x1);
  assert(x0 == 88 && x1 == 152);
  titleBandX("KOORI NO JOUHEKI 2ND", 160, &x0, &x1);
  assert(x0 == 0 && x1 == 160);
  // See-through: each channel kept at kBannerPct percent, so the poster still shows.
  assert(kBannerPct == 45);
  uint16_t row[4] = {0xFFFF, 0x0000, 0xFFFF, 0xF800};
  dimPixels(row, 1, 4);
  assert(row[0] == 0xFFFF && row[1] == 0x0000);        // outside the range: untouched
  assert(row[2] == ((13 << 11) | (28 << 5) | 13));     // white
  assert(row[3] == (13 << 11));                        // red
  printf("ok\n");
}
'''
# Look (owner 2026-11-01): bold plain yellow, no outline, on a see-through banner fitted to each line.
draw = cpp[cpp.index("static void drawTitle"):cpp.index("static void drawColumn")]
assert "g->setTextColor(C_YELLOW);" in draw and "C_BLACK" not in draw, "plain yellow, no outline"
assert "x + 1" in draw and draw.count("g->print(") == 2, "bold: printed twice, 1 px apart"
current = cpp[cpp.index("static void drawCurrent"):cpp.index("bool moviesPromote")]
assert current.index("dimPixels(") < current.index("gfxToneRow("), "the poster is dimmed as it is drawn, before the tone step"

with tempfile.TemporaryDirectory() as d:
    (Path(d) / "t.cpp").write_text(src)
    r = subprocess.run(["c++", "-std=c++14", "-Wall", "-Wextra", "-Werror", "-o", f"{d}/t", f"{d}/t.cpp"], capture_output=True, text=True)
    assert r.returncode == 0, r.stderr
    subprocess.run([f"{d}/t"], check=True)
print("test_title_text: OK")
