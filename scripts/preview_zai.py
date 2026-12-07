#!/usr/bin/env python3
"""Render the z.ai quota page from source with the installed GFX glyphs (kitt43 weekly card: 5h whole card on top, Week | MCP halves).

Run from the firmware checkout with Python + Pillow + a C++14 compiler; prints an artifact
directory. No firmware build, device connection or OTA happens. Source-derived like
preview_agenda.py: pctColor, fmtReset, drawZaiMeter, drawZaiHalf, drawZaiPage, the ZaiData
struct, ZaiIcon.h, the C_* palette and gfxTextW/gfxFitSize are cut verbatim out of src/; only the hardware surface (a 240x240 RGB565 buffer) is a host stub.
Renders the BASELINE (git HEAD's AntigravityMode.cpp) and the CANDIDATE (the working tree) with the
same fixtures, so the change is visible side by side. Assertions run on the print trace and pixels.
"""
from pathlib import Path
import hashlib
import re
import subprocess
import tempfile

from PIL import Image


def function(source, signature):
    start = source.index(signature)
    brace = source.index("{", start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (source[end] == "{") - (source[end] == "}")
        end += 1
    return source[start:end]


root = Path(__file__).resolve().parents[1]
library = root / ".pio/libdeps/smalltv/GFX Library for Arduino/src"
gfx_source = (library / "Arduino_GFX.cpp").read_text()
font = (library / "font/glcdfont.h").read_text()
gfxh = (root / "src/Gfx.h").read_text()
gfx_cpp = (root / "src/Gfx.cpp").read_text()
data_h = (root / "src/features/calendar/CalendarData.h").read_text()
icon_h = (root / "src/features/calendar/ZaiIcon.h").read_text()
cand_src = (root / "src/features/calendar/ZaiMode.cpp").read_text()
base_src = subprocess.run(["git", "show", "HEAD:src/features/calendar/ZaiMode.cpp"],
                          cwd=root, text=True, capture_output=True, check=True).stdout
output = Path(tempfile.mkdtemp(prefix="agy-preview-", dir="/tmp"))

STUB = r'''
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#define pgm_read_byte(p) (*(p))
#define constrain(amt,low,high) ((amt)<(low)?(low):((amt)>(high)?(high):(amt)))
class Arduino_GFX {
public:
  std::vector<uint16_t> pixels = std::vector<uint16_t>(240*240);
  int cursor_x=0, cursor_y=0, textsize_x=1, textsize_y=1, text_pixel_margin=0;
  int _min_text_x=0, _min_text_y=0, _max_text_x=239, _max_text_y=239;
  uint16_t textcolor=0xffff, textbgcolor=0xffff;
  int page=0;
  void startWrite() {} void endWrite() {}
  void writePixelPreclipped(int x,int y,uint16_t color) {
    if (x>=0 && y>=0 && x<240 && y<240) pixels[y*240+x]=color;
  }
  void writePixel(int x,int y,uint16_t color) { writePixelPreclipped(x,y,color); }
  void writeFillRect(int x,int y,int w,int h,uint16_t color) {
    for(int yy=std::max(0,y); yy<std::min(240,y+h); ++yy)
      for(int xx=std::max(0,x); xx<std::min(240,x+w); ++xx) pixels[yy*240+xx]=color;
  }
  void fillRect(int x,int y,int w,int h,uint16_t color) { writeFillRect(x,y,w,h,color); }
  void writeFastHLine(int x,int y,int w,uint16_t c) { writeFillRect(x,y,w,1,c); }
  void writeFastVLine(int x,int y,int h,uint16_t c) { writeFillRect(x,y,1,h,c); }
  void fillScreen(uint16_t color) { std::fill(pixels.begin(),pixels.end(),color); }
  void setTextSize(int s) { textsize_x=textsize_y=s; }
  void setTextColor(uint16_t c) { textcolor=textbgcolor=c; }
  void setTextColor(uint16_t c,uint16_t bg) { textcolor=c; textbgcolor=bg; }
  void setCursor(int x,int y) { cursor_x=x; cursor_y=y; }
  void print(char c) { char text[2]={c,0}; print(text); }
  void print(const char* text) {
    std::cout<<page<<"\t"<<cursor_x<<"\t"<<cursor_y<<"\t"<<textsize_x<<"\t"<<text<<"\n";
    while (*text) {
      unsigned char c=*text++;
      if(c=='\n') { cursor_x=0; cursor_y+=8*textsize_y; continue; }
      if(c=='\r') continue;
      if(cursor_x+textsize_x*6-1>239) { cursor_x=0; cursor_y+=8*textsize_y; }
      drawChar(cursor_x,cursor_y,c,textcolor,textbgcolor);
      cursor_x+=6*textsize_x;
    }
  }
  // Same byte/bit walk as Arduino_GFX::drawBitmap(x,y,bitmap,w,h,color).
  void drawBitmap(int16_t x,int16_t y,const uint8_t* bitmap,int16_t w,int16_t h,uint16_t color) {
    int16_t byteWidth=(w+7)/8; uint8_t byte=0;
    for(int16_t j=0;j<h;j++,y++) for(int16_t i=0;i<w;i++) {
      if(i&7) byte<<=1; else byte=pgm_read_byte(&bitmap[j*byteWidth+i/8]);
      if(byte&0x80) writePixel(x+i,y,color);
    }
  }
'''

MAIN = r'''
void emit(Arduino_GFX& gfx, const std::string& path) {
  std::ofstream image(path, std::ios::binary);
  image << "P6\n240 240\n255\n";
  for (uint16_t p : gfx.pixels) {
    char rgb[3] = {char(((p>>11)&31)*255/31), char(((p>>5)&63)*255/63), char((p&31)*255/31)};
    image.write(rgb, 3);
  }
}
static void set(ZaiData& z, int p5, int r5, int pw, int rw, int pm, int rm) {
  z.clear(); z.valid = true;
  z.hasPct5h = p5 >= 0; z.pct5h = p5; z.hasR5h = r5 >= 0; z.r5h = r5;
  z.hasPctWk = pw >= 0; z.pctWk = pw; z.hasRWk = rw >= 0; z.rWk = rw;
  z.hasPctMcp = pm >= 0; z.pctMcp = pm; z.hasRMcp = rm >= 0; z.rMcp = rm;
}
int main(int, char** argv) {
  std::string dir = argv[1];
  ZaiData a;
  // 0: the live shape 2026-12-08 -- 5h idle 0 % (no reset), weekly capped 100 % (3d 4h), MCP 7 % (27d 4h)
  // 1: an old daemon / a plan with no weekly cap: the original two whole cards
  // 2: no data at all
  const char* names[3] = {"weekly-split", "legacy-two-cards", "no-data"};
  for (int i = 0; i < 3; i++) {
    if (i == 0) set(a, 0, -1, 100, 4595, 7, 39155);
    if (i == 1) set(a, 62, 190, -1, -1, 33, 39155);
    if (i == 2) set(a, -1, -1, -1, -1, -1, -1);
    Arduino_GFX gfx; gfx.page = i;
    drawZaiPage(&gfx, a, true, false);
    emit(gfx, dir + "/" + names[i] + ".ppm");
  }
  return 0;
}
'''



def build(src, tag):
    cpp = STUB
    for name in ("writeFillEllipseHelper", "fillRoundRect", "writeEllipseHelper", "drawRoundRect", "fillCircle"):
        cpp += function(gfx_source, f"void Arduino_GFX::{name}(").replace("Arduino_GFX::", "")
    draw_char = function(gfx_source, "void Arduino_GFX::drawChar(")
    default = draw_char[draw_char.index("  {", draw_char.index("else // glcdfont")):-2]
    cpp += "void drawChar(int16_t x,int16_t y,unsigned char c,uint16_t color,uint16_t bg) {\n"
    cpp += "int16_t block_w,block_h,curX,curY,curH;\n" + default + "\n}\n};\n"
    cpp += "#define min(a,b) ((a)<(b)?(a):(b))\n"
    cpp += function(gfx_cpp, "int gfxTextW(") + "\n" + function(gfx_cpp, "uint8_t gfxFitSize(") + "\n"
    cpp += "\n".join(l for l in gfxh.splitlines() if l.startswith("#define C_")) + "\n"
    for m in re.finditer(r"^#define (C_\w+)\s+(0x[0-9A-Fa-f]+)", src, re.M):  # the page's own palette wins
        cpp += f"#undef {m.group(1)}\n#define {m.group(1)} {m.group(2)}\n"
    cpp += "\n".join(l for l in icon_h.splitlines() if not l.startswith("#include") and not l.startswith("#pragma")) + "\n"
    cpp += function(data_h, "struct ZaiData {") + ";\n"
    for name in ("pctColor", "fmtReset", "drawZaiMeter", "drawZaiHalf", "drawZaiPage"):
        if f"static void {name}(" not in src and f"static uint16_t {name}(" not in src:
            continue  # the baseline (git HEAD) has no half card
        cpp += function(src, re.search(r"static (?:uint16_t|void) " + name + r"\(", src).group()) + "\n"
    cpp += MAIN
    work = output / tag
    work.mkdir()
    (work / "preview.cpp").write_text(font + cpp)
    subprocess.run(["c++", "-std=c++14", "-Wall", "-Wextra", "-Wno-unused-function", "-Wno-unused-const-variable", str(work / "preview.cpp"),
                    "-o", str(work / "preview")], check=True)
    trace = subprocess.run([str(work / "preview"), str(work)], text=True, capture_output=True, check=True).stdout
    (work / "trace.tsv").write_text(trace)
    rows = [l.split("\t", 4) for l in trace.splitlines()]
    names = ["weekly-split", "legacy-two-cards", "no-data"]
    imgs = []
    for n in names:
        im = Image.open(work / f"{n}.ppm")
        im.save(work / f"{n}.png")
        imgs.append(im)
    return rows, imgs


def rgb(p):
    return ((p >> 11) & 31) * 255 // 31, ((p >> 5) & 63) * 255 // 63, (p & 31) * 255 // 31


base_rows, base_imgs = build(base_src, "baseline")
cand_rows, cand_imgs = build(cand_src, "candidate")

# --- trace assertions on the candidate ---------------------------------------------------------
def page_rows(page):
    return [r for r in cand_rows if r[0] == str(page)]

def find(rows, y, text=None, size=None):
    return [r for r in rows if int(r[2]) == y and (text is None or r[4].strip() == text) and (size is None or r[3] == str(size))]

p0 = page_rows(0)
assert find(p0, 16, "Z.AI"), "title"
assert find(p0, 62, "5h"), "5h whole card label"
assert find(p0, 144, "Week") and find(p0, 144, "MCP"), "Week | MCP half labels"
assert [r for r in p0 if int(r[2]) == 60 and r[4].strip() == "0%" and r[3] == "5"], "5h value 0%"
wk = [r for r in p0 if int(r[2]) == 162 and r[3] == "4"]
assert sorted(r[4].strip() for r in wk) == ["7%", "99%"], ("half values (100 prints 99, red)", wk)
assert int([r for r in p0 if r[4].strip() == "3d 4h"][0][1]) > 0, "weekly reset 3d 4h"
assert [r for r in p0 if r[4].strip() == "27d 4h"], "mcp reset 27d 4h"
assert not [r for r in p0 if "Resets in" in r[4] and int(r[2]) >= 130], "no whole-card reset line in the bottom row"

p1 = page_rows(1)
assert find(p1, 148, "MCP") or [r for r in p1 if r[4].strip() == "MCP" and int(r[2]) >= 140], "legacy: MCP whole card"
assert not find(p1, 144, "Week"), "legacy: no Week half"
p2 = page_rows(2)
assert [r for r in p2 if r[4].strip() == "--"], "no data prints --"

# --- pixel assertions ---------------------------------------------------------------------------
BARBG, BLACK, PANEL, RED = rgb(0x2945), (0, 0, 0), rgb(0x18E3), None
im0 = cand_imgs[0]
# the 4 px gap between the two half cards (x 118..121) stays black on the bottom row
assert all(im0.getpixel((x, 180)) == BLACK for x in range(118, 122)), "gap between halves must stay black"
# the whole card above spans the full width, the halves do not
assert im0.getpixel((60, 80)) == PANEL and im0.getpixel((115, 150)) == PANEL, "panel colours"
# weekly capped: the left half's bar is full (no track colour left in it)
bar_row = [im0.getpixel((x, 138 + 56 + 4)) for x in range(22, 22 + 82)]
assert all(c != BARBG for c in bar_row), "100 % weekly bar must be full"
# legacy page: the bottom is one whole card, so the gap column is panel colour, not black
assert cand_imgs[1].getpixel((120, 180)) == PANEL, "legacy bottom is one whole card"

# --- contact sheets: baseline over candidate at native size, candidate enlarged 2x ----------
sheet = Image.new("RGB", (720, 480))
for i in range(3):
    sheet.paste(base_imgs[i], (i * 240, 0))
    sheet.paste(cand_imgs[i], (i * 240, 240))
sheet.save(output / "compare-baseline-over-candidate.png")
cand_sheet = Image.new("RGB", (720, 240))
for i in range(3):
    cand_sheet.paste(cand_imgs[i], (i * 240, 0))
cand_sheet.resize((1440, 480), Image.Resampling.NEAREST).save(output / "candidate-2x.png")

(output / "report.md").write_text(
    "# z.ai weekly card preview\n\n"
    f"Candidate source SHA256: {hashlib.sha256(cand_src.encode()).hexdigest()}\n"
    f"Baseline (git HEAD) SHA256: {hashlib.sha256(base_src.encode()).hexdigest()}\n"
    "PASS: weekly reading -> 5h whole card + Week | MCP halves; no weekly reading -> the original two whole cards.\n")
print(output)
